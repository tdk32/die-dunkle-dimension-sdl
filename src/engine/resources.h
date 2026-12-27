// Ressourcen: Bilder, Texturen, Kachelsaetze, Klaenge, Szenen.
#pragma once

#include <array>
#include <set>

#include <map>

#include "engine/services.h"

namespace ddd {

class Resource : public RefCounted {
    DDD_CLASS(Resource, RefCounted)
public:
    String resource_path;
    virtual Ref<Resource> duplicate(bool deep = false) const;
};

// Eine Klasse des Spiels als Wert, wie `load("res://x.gd")` sie liefert.
class Script : public Resource {
    DDD_CLASS(Script, Resource)
public:
    ClassInfo* info = nullptr;
    String source_code;

    static Ref<Script> of(ClassInfo* info);
    Variant new_() const { return info->create(); }
    TypedArray<Dictionary> get_script_method_list() const;
    Dictionary get_script_constant_map() const;
};
template <class T>
Ref<Script> class_script() {
    return Script::of(&info_of<T>());
}

// Bild im Arbeitsspeicher.
class Image : public Resource {
    DDD_CLASS(Image, Resource)
public:
    enum : Int { FORMAT_RGB8 = 4, FORMAT_RGBA8 = 5, FORMAT_RF = 8 };

    static Ref<Image> create(Int width, Int height, bool mipmaps, Int format);
    static Ref<Image> create_empty(Int width, Int height, bool mipmaps, Int format) { return create(width, height, mipmaps, format); }
    static Ref<Image> create_from_data(Int width, Int height, bool mipmaps, Int format, const PackedByteArray& data);
    static Ref<Image> load_from_file(const String& path);

    Int load(const String& path);
    Int save_png(const String& path) const;
    Int get_width() const { return width_; }
    Int get_height() const { return height_; }
    Vector2i get_size() const { return {width_, height_}; }
    Int get_format() const { return format_; }
    PackedByteArray get_data() const { return data_.duplicate(); }
    bool is_empty() const { return width_ == 0; }
    void convert(Int format);
    void fill(const Color& color) { fill_rect(Rect2i(0, 0, width_, height_), color); }
    void fill_rect(const Rect2i& rect, const Color& color);
    Color get_pixel(Int x, Int y) const;
    Color get_pixelv(Vector2i at) const { return get_pixel(at.x, at.y); }
    void set_pixel(Int x, Int y, const Color& color);
    void set_pixelv(Vector2i at, const Color& color) { set_pixel(at.x, at.y, color); }
    Ref<Image> get_region(const Rect2i& rect) const;
    void blit_rect(const Ref<Image>& source, const Rect2i& from, Vector2i to);

    // Unmittelbarer Zugriff fuer das Zeichnen.
    std::uint8_t* pixels() const { return data_.data(); }
    Int bytes_per_pixel() const { return format_ == FORMAT_RGB8 ? 3 : 4; }
    // Erhoeht sich mit jeder Aenderung.
    Int version = 0;

private:
    Int width_ = 0, height_ = 0, format_ = FORMAT_RGBA8;
    PackedByteArray data_;
};

class Texture2D : public Resource {
    DDD_CLASS(Texture2D, Resource)
public:
    Ref<Image> image;

    virtual Int get_width() const { return image ? image->get_width() : 0; }
    virtual Int get_height() const { return image ? image->get_height() : 0; }
    Vector2 get_size() const { return {double(get_width()), double(get_height())}; }
    virtual Ref<Image> get_image() const;
    // Bild und Ausschnitt, aus dem gezeichnet wird.
    virtual Ref<Image> source(Rect2& region) const;
};
class ImageTexture : public Texture2D {
    DDD_CLASS(ImageTexture, Texture2D)
public:
    static Ref<ImageTexture> create_from_image(const Ref<Image>& image);
    void update(const Ref<Image>& new_image);
};
class AtlasTexture : public Texture2D {
    DDD_CLASS(AtlasTexture, Texture2D)
public:
    Ref<Texture2D> atlas;
    Rect2 region;

    Int get_width() const override { return Int(region.size.x); }
    Int get_height() const override { return Int(region.size.y); }
    Ref<Image> get_image() const override;
    Ref<Image> source(Rect2& region) const override;
};

class Material : public Resource {
    DDD_CLASS(Material, Resource)
};
class Shader : public Resource {
    DDD_CLASS(Shader, Resource)
};
class ShaderMaterial : public Material {
    DDD_CLASS(ShaderMaterial, Material)
public:
    Ref<Shader> shader;
    Variant get_shader_parameter(const String& name) const { return parameters_.get(name); }
    void set_shader_parameter(const String& name, const Variant& value) { parameters_.set(name, value); }

private:
    Dictionary parameters_;
};

// -- Kacheln ----------------------------------------------------------------------------------------------------------------------

class TileData : public RefCounted {
    DDD_CLASS(TileData, RefCounted)
public:
    Color modulate = Color::WHITE;
};
class TileSetSource : public Resource {
    DDD_CLASS(TileSetSource, Resource)
public:
    virtual Int get_tiles_count() const { return 0; }
    virtual bool has_tile(Vector2i) const { return false; }
};
class TileSetAtlasSource : public TileSetSource {
    DDD_CLASS(TileSetAtlasSource, TileSetSource)
public:
    struct Tile {
        Ref<TileData> data = make<TileData>();
        Int columns = 0;
        std::vector<double> durations{1.0};
    };
    Ref<Texture2D> texture;
    Vector2i texture_region_size{16, 16};

    void create_tile(Vector2i coords, Vector2i size = Vector2i::ONE);
    Int get_tiles_count() const override { return Int(tiles_.size()); }
    bool has_tile(Vector2i coords) const override { return tiles_.contains(coords); }
    Ref<TileData> get_tile_data(Vector2i coords, Int alternative) const;
    Int get_tile_animation_columns(Vector2i coords) const { return tile(coords).columns; }
    void set_tile_animation_columns(Vector2i coords, Int columns) { tile(coords).columns = columns; }
    Int get_tile_animation_frames_count(Vector2i coords) const { return Int(tile(coords).durations.size()); }
    void set_tile_animation_frames_count(Vector2i coords, Int count) { tile(coords).durations.resize(std::size_t(count), 1.0); }
    double get_tile_animation_frame_duration(Vector2i coords, Int frame) const { return tile(coords).durations.at(std::size_t(frame)); }
    void set_tile_animation_frame_duration(Vector2i coords, Int frame, double seconds) { tile(coords).durations.at(std::size_t(frame)) = seconds; }
    // Bildausschnitt der Kachel zum Zeitpunkt `seconds`.
    Rect2 region_at(Vector2i coords, double seconds) const;
    const Tile* find_tile(Vector2i coords) const;

private:
    Tile& tile(Vector2i coords) const;
    mutable std::map<Vector2i, Tile> tiles_;
};
class TileSet : public Resource {
    DDD_CLASS(TileSet, Resource)
public:
    Vector2i tile_size{16, 16};
    Int add_source(const Ref<TileSetSource>& source, Int id = -1);
    Ref<TileSetSource> get_source(Int id) const;
    bool has_source(Int id) const { return sources_.contains(id); }
    Int get_source_count() const { return Int(sources_.size()); }
    Int get_source_id(Int index) const;

private:
    std::map<Int, Ref<TileSetSource>> sources_;
};

// -- Klang ------------------------------------------------------------------------------------------------------------------------

// Klangdaten als Folge von Stereo-Abtastwerten.
class AudioStream : public Resource {
    DDD_CLASS(AudioStream, Resource)
public:
    struct Samples {
        double rate = 44100;
        std::vector<float> frames;  // links, rechts, links, ...
        std::size_t loop_from = SIZE_MAX;
    };
    virtual double get_length() const { return 0.0; }
    virtual std::shared_ptr<const Samples> samples() const { return nullptr; }
};
class AudioStreamWAV : public AudioStream {
    DDD_CLASS(AudioStreamWAV, AudioStream)
public:
    enum : Int { FORMAT_8_BITS = 0, FORMAT_16_BITS = 1 };
    enum : Int { LOOP_DISABLED = 0 };
    PackedByteArray data;
    Int format = FORMAT_8_BITS;
    Int mix_rate = 44100;
    bool stereo = false;

    double get_length() const override;
    std::shared_ptr<const Samples> samples() const override;
};
class AudioStreamOggVorbis : public AudioStream {
    DDD_CLASS(AudioStreamOggVorbis, AudioStream)
public:
    bool loop = false;
    double loop_offset = 0.0;

    static Ref<AudioStreamOggVorbis> load_from_file(const String& path);
    double get_length() const override;
    std::shared_ptr<const Samples> samples() const override;

private:
    mutable std::shared_ptr<Samples> decoded_;
};

// -- Koerper der (unsichtbaren) Kerkergeometrie ------------------------------------------------------------------------------------

class BaseMaterial3D : public Material {
    DDD_CLASS(BaseMaterial3D, Material)
public:
    enum : Int { TEXTURE_FILTER_NEAREST = 0, SHADING_MODE_UNSHADED = 0, CULL_DISABLED = 2 };
    Ref<Texture2D> albedo_texture;
    Int texture_filter = 3, shading_mode = 1, cull_mode = 0;
};
class StandardMaterial3D : public BaseMaterial3D {
    DDD_CLASS(StandardMaterial3D, BaseMaterial3D)
};
class Mesh : public Resource {
    DDD_CLASS(Mesh, Resource)
public:
    enum : Int { PRIMITIVE_TRIANGLES = 3 };
    struct Surface {
        std::vector<Vector3> vertices;
        Ref<Material> material;
        Int unique_vertices = 0;
    };
    std::vector<Surface> surfaces;
    Int get_surface_count() const { return Int(surfaces.size()); }
    // Eckpunkte ohne Doppelte (`SurfaceTool.index`).
    Int surface_get_array_len_by_value(Int index) { return surfaces.at(std::size_t(index)).unique_vertices; }
    void surface_set_material(Int index, const Ref<Material>& material) { surfaces.at(std::size_t(index)).material = material; }
    Ref<Material> surface_get_material(Int index) const { return surfaces.at(std::size_t(index)).material; }
};
class ArrayMesh : public Mesh {
    DDD_CLASS(ArrayMesh, Mesh)
};
class SurfaceTool : public RefCounted {
    DDD_CLASS(SurfaceTool, RefCounted)
public:
    void begin(Int) {
        vertices_.clear();
        unique_.clear();
    }
    void set_normal(Vector3 normal) { normal_ = normal; }
    void set_uv(Vector2 uv) { uv_ = uv; }
    void add_vertex(Vector3 vertex) {
        vertices_.push_back(vertex);
        unique_.insert({vertex.x, vertex.y, vertex.z, normal_.x, normal_.y, normal_.z, uv_.x, uv_.y});
    }
    void index() {}
    Ref<ArrayMesh> commit();

private:
    std::vector<Vector3> vertices_;
    std::set<std::array<float, 8>> unique_;
    Vector3 normal_;
    Vector2 uv_;
};
class Environment : public Resource {
    DDD_CLASS(Environment, Resource)
public:
    Color background_color = Color::BLACK;
};

// -- Szenen -----------------------------------------------------------------------------------------------------------------------

class PackedScene : public Resource {
    DDD_CLASS(PackedScene, Resource)
public:
    struct NodeEntry {
        String name, type, parent;
        Ref<PackedScene> instance;
        std::vector<std::pair<String, Variant>> properties;
    };
    std::vector<NodeEntry> nodes;

    static Ref<PackedScene> parse(const String& path);
    Ref<Node> instantiate() const;
};

// Liest einen Wert in der Schreibweise von Szenendateien; `resources` loest ExtResource/SubResource auf.
Variant parse_value(const String& text, const std::function<Variant(const String& kind, const String& id)>& resources);

struct ResourceLoader {
    enum : Int { CACHE_MODE_IGNORE = 0, CACHE_MODE_REUSE = 1, CACHE_MODE_REPLACE = 2, CACHE_MODE_IGNORE_DEEP = 3, CACHE_MODE_REPLACE_DEEP = 4 };
    static bool exists(const String& path, const String& type = String());
    static Ref<Resource> load(const String& path, const String& type = String(), Int cache_mode = CACHE_MODE_REUSE);
};
inline Ref<Resource> load(const String& path) { return ResourceLoader::load(path); }
template <class T>
Ref<T> preload(const String& path) {
    return cast<T>(ResourceLoader::load(path));
}

} // namespace ddd
