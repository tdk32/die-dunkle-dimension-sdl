#include "engine/resources.h"

#include <algorithm>
#include <cstring>

#include "engine/files.h"
#include "engine/image_codec.h"
#include "engine/scene.h"

namespace ddd {

Ref<Resource> Resource::duplicate(bool) const {
    script_error("Diese Ressource laesst sich nicht verdoppeln: " + get_class_info()->name);
}

Ref<Script> Script::of(ClassInfo* info) {
    static std::map<ClassInfo*, Ref<Script>> scripts;
    Ref<Script>& script = scripts[info];
    if (!script) {
        script = make<Script>();
        script->info = info;
        script->resource_path = String(info->path);
        if (FileAccess::file_exists(script->resource_path))
            script->source_code = FileAccess::get_file_as_string(script->resource_path);
    }
    return script;
}
TypedArray<Dictionary> Script::get_script_method_list() const {
    TypedArray<Dictionary> out;
    for (const ClassInfo* at = info; at && !at->path.empty(); at = at->base) {
        for (const auto& [name, test] : at->tests)
            out.append(dict({{"name"_s, String(name)}}));
        for (const auto& [name, method] : at->methods)
            out.append(dict({{"name"_s, String(name)}}));
    }
    return out;
}
Dictionary Script::get_script_constant_map() const {
    Dictionary out;
    for (const auto& [name, value] : info->constants)
        out.set(String(name), value());
    return out;
}

// -- Bilder -----------------------------------------------------------------------------------------------------------------------

Ref<Image> Image::create(Int width, Int height, bool, Int format) {
    Ref<Image> image = make<Image>();
    image->width_ = width;
    image->height_ = height;
    image->format_ = format;
    image->data_.resize(width * height * image->bytes_per_pixel());
    return image;
}
Ref<Image> Image::create_from_data(Int width, Int height, bool, Int format, const PackedByteArray& data) {
    Ref<Image> image = create(width, height, false, format);
    if (data.size() != image->data_.size())
        script_error("Bilddaten passen nicht zur Bildgroesse");
    image->data_ = data.duplicate();
    return image;
}
Ref<Image> Image::load_from_file(const String& path) {
    Ref<Image> image = make<Image>();
    return image->load(path) == OK ? image : Ref<Image>();
}
Int Image::load(const String& path) {
    DecodedImage decoded;
    const std::optional<std::string> content = files::read(path);
    if (!content || !decode_png(*content, decoded))
        return ERR_FILE_CANT_OPEN;
    width_ = decoded.width;
    height_ = decoded.height;
    format_ = decoded.alpha ? FORMAT_RGBA8 : FORMAT_RGB8;
    data_.items() = std::move(decoded.pixels);
    ++version;
    return OK;
}
Int Image::save_png(const String& path) const {
    Ref<Image> copy = create_from_data(width_, height_, false, format_, data_);
    copy->convert(FORMAT_RGBA8);
    return encode_png(ProjectSettings::globalize_path(path).utf8(), copy->pixels(), int(width_), int(height_)) ? OK : FAILED;
}
void Image::convert(Int format) {
    if (format == format_)
        return;
    const Ref<Image> old = create_from_data(width_, height_, false, format_, data_);
    format_ = format;
    data_ = PackedByteArray();
    data_.resize(width_ * height_ * bytes_per_pixel());
    for (Int y = 0; y < height_; ++y)
        for (Int x = 0; x < width_; ++x)
            set_pixel(x, y, old->get_pixel(x, y));
}
void Image::fill_rect(const Rect2i& rect, const Color& color) {
    const Int x1 = mini(width_, rect.position.x + rect.size.x), y1 = mini(height_, rect.position.y + rect.size.y);
    for (Int y = maxi(0, rect.position.y); y < y1; ++y)
        for (Int x = maxi(0, rect.position.x); x < x1; ++x)
            set_pixel(x, y, color);
}
Color Image::get_pixel(Int x, Int y) const {
    if (x < 0 || y < 0 || x >= width_ || y >= height_)
        script_error("Bildpunkt ausserhalb des Bildes");
    const std::uint8_t* p = data_.data() + (y * width_ + x) * bytes_per_pixel();
    if (format_ == FORMAT_RF) {
        float value;
        std::memcpy(&value, p, sizeof value);
        return {value, 0, 0, 1};
    }
    return Color8(p[0], p[1], p[2], format_ == FORMAT_RGBA8 ? p[3] : 255);
}
void Image::set_pixel(Int x, Int y, const Color& color) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_)
        script_error("Bildpunkt ausserhalb des Bildes");
    std::uint8_t* p = data_.data() + (y * width_ + x) * bytes_per_pixel();
    ++version;
    if (format_ == FORMAT_RF) {
        std::memcpy(p, &color.r, sizeof color.r);
        return;
    }
    // wie Godot: abschneiden, nicht runden
    p[0] = std::uint8_t(clampf(color.r * 255.0f, 0, 255));
    p[1] = std::uint8_t(clampf(color.g * 255.0f, 0, 255));
    p[2] = std::uint8_t(clampf(color.b * 255.0f, 0, 255));
    if (format_ == FORMAT_RGBA8)
        p[3] = std::uint8_t(clampf(color.a * 255.0f, 0, 255));
}
Ref<Image> Image::get_region(const Rect2i& rect) const {
    Ref<Image> out = create(rect.size.x, rect.size.y, false, format_);
    const std::size_t row = std::size_t(rect.size.x * bytes_per_pixel());
    for (Int y = 0; y < rect.size.y; ++y) {
        const Int from = y + rect.position.y;
        if (from < 0 || from >= height_ || rect.position.x < 0 || rect.position.x + rect.size.x > width_)
            continue;
        std::memcpy(out->pixels() + std::size_t(y) * row, pixels() + (from * width_ + rect.position.x) * bytes_per_pixel(), row);
    }
    return out;
}
void Image::blit_rect(const Ref<Image>& source, const Rect2i& from, Vector2i to) {
    for (Int y = 0; y < from.size.y; ++y)
        for (Int x = 0; x < from.size.x; ++x)
            if (Rect2i(0, 0, width_, height_).has_point({to.x + x, to.y + y}))
                set_pixel(to.x + x, to.y + y, source->get_pixel(from.position.x + x, from.position.y + y));
}

Ref<Image> Texture2D::get_image() const {
    return image ? Image::create_from_data(image->get_width(), image->get_height(), false, image->get_format(), image->get_data()) : nullptr;
}
Ref<Image> Texture2D::source(Rect2&) const {
    return image;
}
Ref<ImageTexture> ImageTexture::create_from_image(const Ref<Image>& image) {
    Ref<ImageTexture> texture = make<ImageTexture>();
    texture->update(image);
    return texture;
}
void ImageTexture::update(const Ref<Image>& new_image) {
    image = Image::create_from_data(new_image->get_width(), new_image->get_height(), false, new_image->get_format(), new_image->get_data());
}
Ref<Image> AtlasTexture::get_image() const {
    return atlas ? atlas->get_image()->get_region(Rect2i(region)) : nullptr;
}
Ref<Image> AtlasTexture::source(Rect2& wanted) const {
    wanted.position += region.position;
    return atlas ? atlas->source(wanted) : nullptr;
}

// -- Kacheln ----------------------------------------------------------------------------------------------------------------------

void TileSetAtlasSource::create_tile(Vector2i coords, Vector2i) {
    tiles_.try_emplace(coords);
}
TileSetAtlasSource::Tile& TileSetAtlasSource::tile(Vector2i coords) const {
    const auto it = tiles_.find(coords);
    if (it == tiles_.end())
        script_error("Kachel " + Variant(coords).stringify().utf8() + " fehlt im Kachelsatz");
    return it->second;
}
const TileSetAtlasSource::Tile* TileSetAtlasSource::find_tile(Vector2i coords) const {
    const auto it = tiles_.find(coords);
    return it == tiles_.end() ? nullptr : &it->second;
}
Ref<TileData> TileSetAtlasSource::get_tile_data(Vector2i coords, Int) const {
    return tiles_.contains(coords) ? tile(coords).data : Ref<TileData>();
}
Rect2 TileSetAtlasSource::region_at(Vector2i coords, double seconds) const {
    const Tile& t = tile(coords);
    double whole = 0.0;
    for (double duration : t.durations)
        whole += duration;
    Int frame = 0;
    if (t.durations.size() > 1 && whole > 0.0) {
        double rest = std::fmod(seconds, whole);
        while (frame + 1 < Int(t.durations.size()) && rest >= t.durations[std::size_t(frame)])
            rest -= t.durations[std::size_t(frame++)];
    }
    const Vector2i step = t.columns > 0 ? Vector2i(frame % t.columns, frame / t.columns) : Vector2i(frame, 0);
    return {Vector2((coords + step) * texture_region_size), Vector2(texture_region_size)};
}

Int TileSet::add_source(const Ref<TileSetSource>& source, Int id) {
    if (id < 0)
        id = sources_.empty() ? 0 : sources_.rbegin()->first + 1;
    sources_[id] = source;
    return id;
}
Ref<TileSetSource> TileSet::get_source(Int id) const {
    const auto it = sources_.find(id);
    return it == sources_.end() ? Ref<TileSetSource>() : it->second;
}
Int TileSet::get_source_id(Int index) const {
    auto it = sources_.begin();
    std::advance(it, index);
    return it == sources_.end() ? -1 : it->first;
}

Ref<ArrayMesh> SurfaceTool::commit() {
    Ref<ArrayMesh> mesh = make<ArrayMesh>();
    if (!vertices_.empty())
        mesh->surfaces.push_back({vertices_, nullptr, Int(unique_.size())});
    return mesh;
}

// -- Laden ------------------------------------------------------------------------------------------------------------------------

namespace {
std::map<String, Ref<Resource>> cache;

Ref<Resource> load_new(const String& path) {
    const String kind = path.get_extension();
    if (kind == "gd"_s) {
        ClassInfo* info = find_class_by_path(path.utf8());
        return info ? Ref<Resource>(Script::of(info)) : nullptr;
    }
    if (!FileAccess::file_exists(path))
        return nullptr;
    if (kind == "png"_s) {
        Ref<Texture2D> texture = make<Texture2D>();
        texture->image = Image::load_from_file(path);
        return texture->image ? texture : Ref<Texture2D>();
    }
    if (kind == "tscn"_s)
        return PackedScene::parse(path);
    if (kind == "ogg"_s)
        return AudioStreamOggVorbis::load_from_file(path);
    if (kind == "gdshader"_s)
        return make<Shader>();
    return make<Resource>();
}
} // namespace

bool ResourceLoader::exists(const String& path, const String&) {
    return path.ends_with(".gd"_s) ? find_class_by_path(path.utf8()) != nullptr : FileAccess::file_exists(path);
}
Ref<Resource> ResourceLoader::load(const String& path, const String&, Int) {
    // Szenen sind unveraenderlich, ein zweites Einlesen braechte dasselbe.
    if (const auto it = cache.find(path); it != cache.end())
        return it->second;
    Ref<Resource> resource = load_new(path);
    if (!resource) {
        push_error("Ressource nicht ladbar: "_s, path);
        return nullptr;
    }
    resource->resource_path = path;
    cache[path] = resource;
    return resource;
}

// -- Werte und Szenendateien ------------------------------------------------------------------------------------------------------

namespace {

class ValueReader {
public:
    using Resolver = std::function<Variant(const String&, const String&)>;
    ValueReader(std::u32string_view text, const Resolver& resources) : text_(text), resources_(resources) {}

    Variant read() {
        skip();
        const char32_t c = peek();
        if (c == '"' || c == '&' || c == '^') {
            if (c != '"')
                ++at_;
            return read_string();
        }
        if (c == '[')
            return ++at_, read_list(']');
        if (c == '{')
            return read_dictionary();
        if (c == '-' || c == '+' || c == '.' || (c >= '0' && c <= '9'))
            return read_number();
        std::string word;
        while (at_ < text_.size() && (std::isalnum(int(peek() < 128 ? peek() : 0)) || peek() == '_'))
            word += char(text_[at_++]);
        if (word == "true" || word == "false")
            return word == "true";
        if (word == "null" || word.empty())
            return Variant();
        skip();
        if (peek() == '[')  // Array[Typ]([...])
            while (at_ < text_.size() && peek() != '(')
                ++at_;
        if (peek() != '(')
            script_error("Szenendatei: unbekannter Wert " + word);
        ++at_;
        return build(word, read_list(')'));
    }

private:
    char32_t peek() const { return at_ < text_.size() ? text_[at_] : 0; }
    void skip() {
        while (at_ < text_.size() && text_[at_] <= 32)
            ++at_;
    }
    // Schliessendes Zeichen; fehlt es, ist der Wert abgeschnitten.
    void close() {
        if (at_ >= text_.size())
            script_error("Szenendatei: abgeschnittener Wert " + String(text_).utf8());
        ++at_;
    }
    String read_string() {
        std::u32string out;
        for (++at_; at_ < text_.size() && text_[at_] != '"'; ++at_) {
            char32_t c = text_[at_];
            if (c == '\\') {
                c = text_[++at_];
                c = c == 'n' ? '\n' : c == 't' ? '\t' : c;
            }
            out += c;
        }
        close();
        return String(std::u32string_view(out));
    }
    Variant read_number() {
        std::string digits;
        while (at_ < text_.size() && peek() < 128 && (std::isalnum(int(peek())) || std::string_view("+-.").find(char(peek())) != std::string_view::npos))
            digits += char(text_[at_++]);
        const String number(digits);
        return number.is_valid_int() ? Variant(number.to_int()) : Variant(number.to_float());
    }
    Array read_list(char32_t end) {
        Array out;
        for (skip(); at_ < text_.size() && peek() != end; skip()) {
            if (peek() == ',') {
                ++at_;
                continue;
            }
            out.append(read());
        }
        close();
        return out;
    }
    Variant read_dictionary() {
        Dictionary out;
        ++at_;
        for (skip(); at_ < text_.size() && peek() != '}'; skip()) {
            if (peek() == ',') {
                ++at_;
                continue;
            }
            const Variant key = read();
            skip();
            ++at_;
            out.set(key, read());
        }
        close();
        return out;
    }
    Variant build(const std::string& kind, const Array& a) {
        const auto f = [&](Int i) { return convert<double>(a[i]); };
        const auto n = [&](Int i) { return convert<Int>(a[i]); };
        if (kind == "ExtResource" || kind == "SubResource")
            return resources_ ? resources_(String(kind), convert<String>(a[0])) : Variant();
        if (kind == "Vector2")
            return Vector2(f(0), f(1));
        if (kind == "Vector2i")
            return Vector2i(n(0), n(1));
        if (kind == "Vector3")
            return Vector3(f(0), f(1), f(2));
        if (kind == "Rect2")
            return Rect2(f(0), f(1), f(2), f(3));
        if (kind == "Color")
            return Color(f(0), f(1), f(2), a.size() > 3 ? f(3) : 1.0);
        if (kind == "NodePath" || kind == "StringName")
            return a[0];
        if (kind == "Array")
            return a[0];
        if (kind == "PackedStringArray")
            return PackedStringArray(a);
        if (kind == "PackedInt32Array")
            return PackedInt32Array(a);
        if (kind == "PackedVector2Array") {
            PackedVector2Array points;
            for (Int i = 0; i + 1 < a.size(); i += 2)
                points.append(Vector2(f(i), f(i + 1)));
            return points;
        }
        script_error("Szenendatei: unbekannter Werttyp " + kind);
    }

    std::u32string_view text_;
    const Resolver& resources_;
    std::size_t at_ = 0;
};

// Kopfzeile `[art schluessel=wert ...]`
struct Heading {
    String kind;
    std::map<String, String> fields;
};
Heading read_heading(const String& line) {
    Heading out;
    const std::u32string_view text = line.view();
    std::size_t i = 1;
    const auto word = [&](std::u32string_view stops) {
        const std::size_t from = i;
        int depth = 0;
        bool quoted = false;
        for (; i < text.size(); ++i) {
            const char32_t c = text[i];
            if (c == '"' && text[i - 1] != '\\')
                quoted = !quoted;
            if (quoted)
                continue;
            if (depth == 0 && stops.find(c) != std::u32string_view::npos)
                break;
            depth += (c == '(' || c == '[') - (c == ')' || c == ']');
        }
        return String(text.substr(from, i - from));
    };
    out.kind = word(U" ]");
    while (i < text.size() && text[i] != ']') {
        ++i;
        const String key = word(U"=]");
        if (i >= text.size() || text[i] != '=')
            break;
        ++i;
        out.fields[key] = word(U" ]");
    }
    return out;
}

// Zerlegt eine Szenendatei in Kopfzeilen und Zuweisungen; Texte und Listen duerfen ueber mehrere Zeilen gehen.
std::vector<String> read_statements(const String& text) {
    std::vector<String> out;
    std::u32string current;
    bool quoted = false, escaped = false;
    int depth = 0;
    const auto finish = [&] {
        if (const String line = String(std::u32string_view(current)).strip_edges(); !line.is_empty())
            out.push_back(line);
        current.clear();
    };
    for (const char32_t c : text.view()) {
        if (c == '\n' && !quoted && depth == 0) {
            finish();
            continue;
        }
        current += c;
        if (escaped)
            escaped = false;
        else if (quoted && c == '\\')
            escaped = true;
        else if (c == '"')
            quoted = !quoted;
        else if (!quoted && (c == '(' || c == '[' || c == '{'))
            ++depth;
        else if (!quoted && (c == ')' || c == ']' || c == '}'))
            --depth;
    }
    finish();
    return out;
}

} // namespace

Variant parse_value(const String& text, const std::function<Variant(const String&, const String&)>& resources) {
    return ValueReader(text.view(), resources).read();
}

Ref<PackedScene> PackedScene::parse(const String& path) {
    Ref<PackedScene> scene = make<PackedScene>();
    std::map<String, Ref<Resource>> external, internal;
    const std::function<Variant(const String&, const String&)> resolve = [&](const String& kind, const String& id) -> Variant {
        auto& table = kind == "ExtResource"_s ? external : internal;
        const auto it = table.find(id);
        return it == table.end() ? Variant() : Variant(it->second);
    };
    NodeEntry* node = nullptr;
    Ref<Resource> resource;
    for (const String& line : read_statements(FileAccess::get_file_as_string(path))) {
        if (line.begins_with("["_s)) {
            const Heading heading = read_heading(line);
            const auto field = [&](const char* key) {
                const auto it = heading.fields.find(String(key));
                return it == heading.fields.end() ? Variant() : parse_value(it->second, resolve);
            };
            node = nullptr;
            resource = nullptr;
            if (heading.kind == "ext_resource"_s) {
                external[convert<String>(field("id"))] = ResourceLoader::load(convert<String>(field("path")));
            } else if (heading.kind == "sub_resource"_s) {
                const ClassInfo* info = find_class(convert<String>(field("type")).utf8());
                if (!info || !info->create)
                    script_error("Szenendatei " + path.utf8() + ": unbekannte Ressource");
                resource = cast<Resource>(info->create());
                internal[convert<String>(field("id"))] = resource;
            } else if (heading.kind == "node"_s) {
                NodeEntry entry;
                entry.name = convert<String>(field("name"));
                entry.type = field("type").is_nil() ? String() : convert<String>(field("type"));
                entry.parent = field("parent").is_nil() ? String() : convert<String>(field("parent"));
                entry.instance = cast<PackedScene>(field("instance"));
                scene->nodes.push_back(std::move(entry));
                node = &scene->nodes.back();
            }
            continue;
        }
        const Int at = line.find(" = "_s);
        if (at < 0)
            continue;
        const String key = line.left(at);
        const Variant value = parse_value(line.substr(at + 3), resolve);
        if (node)
            node->properties.emplace_back(key, value);
        else if (resource)
            resource->set(key, value);
    }
    return scene;
}

Ref<Node> PackedScene::instantiate() const {
    Ref<Node> root;
    for (const NodeEntry& entry : nodes) {
        Ref<Node> node;
        const Ref<Node> parent = !root ? nullptr : entry.parent == "."_s ? root : root->get_node_or_null(entry.parent);
        if (root && !parent)
            script_error("Szene " + resource_path.utf8() + ": " + entry.parent.utf8() + " fehlt");
        if (entry.instance) {
            node = entry.instance->instantiate();
        } else if (entry.type.is_empty()) {
            node = parent->get_node_or_null(entry.name);  // Aenderung an einem Knoten einer eingebetteten Szene
        } else {
            const ClassInfo* info = find_class(entry.type.utf8());
            for (const auto& [key, value] : entry.properties)
                if (key == "script"_s && cast<Script>(value))
                    info = cast<Script>(value)->info;
            if (!info || !info->create)
                script_error("Szene " + resource_path.utf8() + ": Knotenart " + entry.type.utf8() + " unbekannt");
            node = cast<Node>(info->create());
        }
        if (!node)
            script_error("Szene " + resource_path.utf8() + ": Knoten " + entry.name.utf8() + " nicht anlegbar");
        node->name = entry.name;
        for (const auto& [key, value] : entry.properties)
            node->set(key, value);
        if (!root) {
            root = node;
            root->scene_file_path = resource_path;
        } else if (!node->get_parent()) {
            parent->add_child(node);
        }
    }
    return root;
}

// -- Klang ------------------------------------------------------------------------------------------------------------------------

double AudioStreamWAV::get_length() const {
    const double frames = double(data.size()) / ((format == FORMAT_16_BITS ? 2.0 : 1.0) * (stereo ? 2.0 : 1.0));
    return mix_rate > 0 ? frames / double(mix_rate) : 0.0;
}
std::shared_ptr<const AudioStream::Samples> AudioStreamWAV::samples() const {
    auto out = std::make_shared<Samples>();
    out->rate = double(mix_rate);
    const Int count = data.size() / 2;
    const std::uint8_t* bytes = data.data();
    out->frames.reserve(std::size_t(count * (stereo ? 1 : 2)));
    for (Int i = 0; i < count; ++i) {
        const float value = float(std::int16_t(std::uint16_t(bytes[i * 2] | bytes[i * 2 + 1] << 8))) / 32768.0f;
        out->frames.push_back(value);
        if (!stereo)
            out->frames.push_back(value);
    }
    return out;
}
Ref<AudioStreamOggVorbis> AudioStreamOggVorbis::load_from_file(const String& path) {
    auto decoded = std::make_shared<Samples>();
    const std::optional<std::string> content = files::read(path);
    if (!content || !decode_ogg(*content, decoded->frames, decoded->rate))
        return nullptr;
    Ref<AudioStreamOggVorbis> stream = make<AudioStreamOggVorbis>();
    stream->decoded_ = std::move(decoded);
    // Schleifenangaben stehen wie im Godot-Projekt in der Begleitdatei.
    const PackedStringArray settings = FileAccess::get_file_as_string(path + ".import"_s).split("\n"_s);
    for (const String& line : settings.items()) {
        if (line == "loop=true"_s)
            stream->loop = true;
        else if (line.begins_with("loop_offset="_s))
            stream->loop_offset = line.substr(12).to_float();
    }
    return stream;
}
double AudioStreamOggVorbis::get_length() const {
    return double(decoded_->frames.size() / 2) / decoded_->rate;
}
std::shared_ptr<const AudioStream::Samples> AudioStreamOggVorbis::samples() const {
    const std::size_t from = loop ? std::size_t(std::llround(loop_offset * decoded_->rate)) : SIZE_MAX;
    if (decoded_->loop_from != from) {
        decoded_ = std::make_shared<Samples>(*decoded_);
        decoded_->loop_from = from;
    }
    return decoded_;
}

} // namespace ddd
