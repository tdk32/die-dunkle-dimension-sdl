#include "engine/services.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <regex>
#include <sstream>

#include "engine/files.h"
#include "engine/hashing.h"
#include "engine/scene.h"

namespace fs = std::filesystem;

namespace ddd {

namespace {

using files::from_path;
using files::to_path;

fs::path system_path(const String& path) {
    return to_path(ProjectSettings::globalize_path(path));
}
std::string environment(const char* name) {
#ifdef _WIN32
    // Die einfache Fassung liefert Umlaute (Benutzernamen!) nicht in UTF-8
    std::size_t size = 0;
    wchar_t buffer[4096];
    const std::wstring wide(name, name + std::strlen(name));
    return _wgetenv_s(&size, buffer, std::size(buffer), wide.c_str()) == 0 && size > 0 ? from_path(fs::path(buffer)).utf8() : "";
#else
    const char* value = std::getenv(name);
    return value ? value : "";
#endif
}

} // namespace

// -- Uhr --------------------------------------------------------------------------------------------------------------------------

Int Time::get_ticks_usec() {
    if (fixed_usec >= 0)
        return fixed_usec;
    static const auto start = std::chrono::steady_clock::now();
    return Int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count());
}
Int Time::get_ticks_msec() {
    return get_ticks_usec() / 1000;
}
String Time::get_datetime_string_from_system(bool utc, bool use_space) {
    const std::time_t now = fixed_usec >= 0 ? 946684800 : std::time(nullptr);  // wiederholbare Ablaeufe: 1.1.2000
    std::tm parts{};
#ifdef _WIN32
    utc ? gmtime_s(&parts, &now) : localtime_s(&parts, &now);
#else
    utc ? gmtime_r(&now, &parts) : localtime_r(&now, &parts);
#endif
    char buffer[40];
    std::strftime(buffer, sizeof buffer, use_space ? "%Y-%m-%d %H:%M:%S" : "%Y-%m-%dT%H:%M:%S", &parts);
    return String(buffer);
}

// -- System -----------------------------------------------------------------------------------------------------------------------

String OS::get_environment(const String& name) {
    return String(environment(name.utf8().c_str()));
}

String OS::get_user_data_dir() {
    static const String directory = [] {
        std::error_code ignored;
        const String chosen = choose_user_dir();
        fs::create_directories(to_path(chosen), ignored);
        return chosen;
    }();
    return directory;
}
String OS::choose_user_dir() {
        if (const std::string given = environment("DDD_USER_DIR"); !given.empty())
            return from_path(to_path(String(given)));
        const String name = "Die Dunkle Dimension"_s;
#if defined(_WIN32)
        return String(environment("APPDATA")).replace("\\"_s, "/"_s).path_join(name);
#elif defined(__APPLE__)
        return String(environment("HOME")).path_join("Library/Application Support"_s).path_join(name);
#else
        const std::string data = environment("XDG_DATA_HOME");
        return (data.empty() ? String(environment("HOME")).path_join(".local/share"_s) : String(data)).path_join(name);
#endif
}

String OS::get_keycode_string(Int code) {
    String text;
    code &= (Int(1) << 23) - 1;
    for (const KeyName& key : KEY_NAMES)
        if (key.code == code)
            return String(key.name);
    return code >= 32 && code < 0x400000 ? String::chr(code) : text;
}

Int OS::find_keycode_from_string(const String& name) {
    const std::string wanted = name.to_lower().utf8();
    for (const KeyName& key : KEY_NAMES)
        if (String(key.name).to_lower().utf8() == wanted)
            return key.code;
    return KEY_NONE;
}

void OS::delay_msec(Int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

Int OS::execute(const String& program, const PackedStringArray& arguments, const Array& output, bool read_stderr, bool) {
    // Nur Pruefwerkzeuge rufen fremde Programme auf; das Spiel selbst nie.
    const auto quote = [](const String& text) {
        return "\"" + text.replace("\\\""_s, "\""_s).replace("\""_s, "\\\""_s).utf8() + "\"";
    };
    // Fehlt ein Werkzeug des Projekts, steht es danach unter den vermissten Dateien
    if (!arguments.is_empty() && arguments[0].begins_with("tools/"_s))
        files::is_file(arguments[0]);
    std::string command = quote(program);
    for (const String& argument : arguments.items())
        command += " " + quote(argument);
    if (read_stderr)
        command += " 2>&1";
#ifdef _WIN32
    command = "\"" + command + "\"";
    std::FILE* pipe = _popen(command.c_str(), "rt");
#else
    std::FILE* pipe = popen(command.c_str(), "r");
#endif
    if (!pipe)
        return -1;
    std::string text;
    char buffer[4096];
    while (const std::size_t n = std::fread(buffer, 1, sizeof buffer, pipe))
        text.append(buffer, n);
    output.append(String(text));
#ifdef _WIN32
    return _pclose(pipe);
#else
    return pclose(pipe) >> 8;
#endif
}

// -- Einstellungen ----------------------------------------------------------------------------------------------------------------

namespace {
Dictionary& settings() {
    static Dictionary value = dict({
        {"application/config/name"_s, "Die Dunkle Dimension"_s},
        {"application/config/version"_s, "1.0.0"_s},
        {"application/run/main_scene"_s, "res://scenes/boot/boot.tscn"_s},
        {"display/window/size/viewport_width"_s, 320},
        {"display/window/size/viewport_height"_s, 200},
        {"display/window/size/window_width_override"_s, 960},
        {"display/window/size/window_height_override"_s, 600},
        {"display/window/stretch/mode"_s, "viewport"_s},
        {"display/window/stretch/aspect"_s, "keep"_s},
        {"display/window/stretch/scale_mode"_s, "integer"_s},
        {"rendering/textures/canvas_textures/default_texture_filter"_s, 0},
        {"autoload/GameState"_s, "*res://scripts/core/game_state.gd"_s},
        {"autoload/OriginalAudio"_s, "*res://scripts/audio/original_audio_controller.gd"_s},
        {"autoload/DeathFlow"_s, "*res://scripts/death/death_flow_controller.gd"_s},
        {"autoload/DisplayMode"_s, "*res://scripts/core/display_mode_toggle.gd"_s},
        {"ddd/text_output/speed_factor"_s, 2.0},
        {"ddd/text_output/enabled"_s, true},
    });
    return value;
}
} // namespace

Variant ProjectSettings::get_setting(const String& name, const Variant& otherwise) {
    return settings().get(name, otherwise);
}
void ProjectSettings::set_setting(const String& name, const Variant& value) {
    if (value.is_nil())
        settings().erase(name);
    else
        settings().set(name, value);
}
bool ProjectSettings::has_setting(const String& name) {
    return settings().has(name);
}
void ProjectSettings::clear(const String& name) {
    settings().erase(name);
}
String ProjectSettings::globalize_path(const String& path) {
    if (path.begins_with("res://"_s))
        return files::resource_path(path);
    if (path.begins_with("user://"_s))
        return OS::get_user_data_dir().path_join(path.substr(7)).trim_suffix("/"_s);
    return path;
}

void DisplayServer::window_set_mode(Int wanted) {
    mode = wanted;
    if (on_mode)
        on_mode(wanted);
}

// -- Dateien ----------------------------------------------------------------------------------------------------------------------

Ref<FileAccess> FileAccess::open(const String& path, Int mode) {
    Ref<FileAccess> file = make<FileAccess>();
    if (mode == READ) {
        std::optional<std::string> content = files::read(path);
        if (!content) {
            open_error = ERR_FILE_NOT_FOUND;
            return nullptr;
        }
        file->content_ = std::move(*content);
    } else {
        std::ofstream out(system_path(path), std::ios::binary | std::ios::trunc);
        if (!out) {
            open_error = ERR_FILE_CANT_OPEN;
            return nullptr;
        }
        file->writing_ = true;
        file->path_ = ProjectSettings::globalize_path(path).utf8();
    }
    open_error = OK;
    return file;
}
bool FileAccess::file_exists(const String& path) {
    return files::is_file(path);
}
String FileAccess::get_file_as_string(const String& path) {
    const Ref<FileAccess> file = open(path, READ);
    return file ? file->get_as_text() : String();
}
PackedByteArray FileAccess::get_file_as_bytes(const String& path) {
    const Ref<FileAccess> file = open(path, READ);
    return file ? file->get_buffer(file->get_length()) : PackedByteArray();
}
Int FileAccess::get_modified_time(const String& path) {
    std::error_code error;
    const auto time = fs::last_write_time(system_path(path), error);
    return error ? 0 : Int(std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count());
}
String FileAccess::get_sha256(const String& path) {
    const Ref<FileAccess> file = open(path, READ);
    return file ? sha256_hex(file->content_.data(), file->content_.size()) : String();
}
String FileAccess::get_as_text() const {
    std::string_view text = content_;
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    if (text.find('\r') == std::string_view::npos)
        return String(text);
    std::string clean(text);
    std::erase(clean, '\r');
    return String(clean);
}
PackedByteArray FileAccess::get_buffer(Int length) {
    PackedByteArray out;
    const Int count = clampi(length, 0, get_length() - position_);
    const auto begin = content_.begin() + position_;
    out.items().assign(begin, begin + count);
    position_ += count;
    return out;
}
void FileAccess::store_string(const String& text) {
    content_ += text.utf8();
}
void FileAccess::flush() {
    if (!writing_)
        return;
    std::ofstream out(to_path(String(path_)), std::ios::binary | std::ios::trunc);
    out.write(content_.data(), std::streamsize(content_.size()));
}
void FileAccess::close() {
    flush();
    writing_ = false;
}

Ref<DirAccess> DirAccess::open(const String& path) {
    if (!files::is_directory(path))
        return nullptr;
    Ref<DirAccess> dir = make<DirAccess>();
    dir->entries_ = files::list(path);
    return dir;
}
bool DirAccess::dir_exists_absolute(const String& path) {
    return files::is_directory(path);
}
Int DirAccess::make_dir_recursive_absolute(const String& path) {
    std::error_code error;
    fs::create_directories(system_path(path), error);
    return error ? ERR_CANT_CREATE : OK;
}
Int DirAccess::remove_absolute(const String& path) {
    std::error_code error;
    return fs::remove(system_path(path), error) && !error ? OK : FAILED;
}
Int DirAccess::rename_absolute(const String& from, const String& to) {
    std::error_code error;
    fs::rename(system_path(from), system_path(to), error);
    return error ? FAILED : OK;
}
PackedStringArray DirAccess::get_files() const {
    PackedStringArray out;
    for (const auto& [name, directory] : entries_)
        if (!directory)
            out.append(name);
    return out;
}
PackedStringArray DirAccess::get_directories() const {
    PackedStringArray out;
    for (const auto& [name, directory] : entries_)
        if (directory)
            out.append(name);
    return out;
}
PackedStringArray DirAccess::get_files_at(const String& path) {
    const Ref<DirAccess> dir = open(path);
    return dir ? dir->get_files() : PackedStringArray();
}
PackedStringArray DirAccess::get_directories_at(const String& path) {
    const Ref<DirAccess> dir = open(path);
    return dir ? dir->get_directories() : PackedStringArray();
}
void DirAccess::list_dir_begin() {
    next_ = 0;
}
String DirAccess::get_next() {
    if (next_ >= entries_.size())
        return String();
    current_is_directory_ = entries_[next_].second;
    return entries_[next_++].first;
}
void DirAccess::list_dir_end() {
    next_ = entries_.size();
}

Int ConfigFile::load(const String& path) {
    const Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (!file)
        return ERR_FILE_NOT_FOUND;
    String section;
    const PackedStringArray lines = file->get_as_text().split("\n"_s);
    for (const String& raw : lines.items()) {
        const String line = raw.strip_edges();
        const Int at = line.find("="_s);
        if (line.is_empty() || line.begins_with(";"_s))
            continue;
        if (line.begins_with("["_s))
            section = line.substr(1, line.length() - 2);
        else if (at > 0)
            values_.set(section + "/"_s + line.left(at), parse_value(line.substr(at + 1), {}));
    }
    return OK;
}
Variant ConfigFile::get_value(const String& section, const String& key, const Variant& otherwise) const {
    return values_.get(section + "/"_s + key, otherwise);
}

// -- JSON -------------------------------------------------------------------------------------------------------------------------

namespace {

class JsonReader {
public:
    explicit JsonReader(std::u32string_view text) : text_(text) {}

    Variant read() {
        Variant value = read_value();
        skip();
        if (at_ < text_.size())
            fail("Expected 'EOF'");
        return value;
    }
    Int line = 0;

    struct Error {
        std::string text;
    };

private:
    [[noreturn]] void fail(const char* text) { throw Error{text}; }

    void skip() {
        while (at_ < text_.size() && text_[at_] <= 32) {
            if (text_[at_] == '\n')
                ++line;
            ++at_;
        }
    }
    bool take(const char* word) {
        std::size_t i = at_;
        for (const char* p = word; *p; ++p, ++i)
            if (i >= text_.size() || text_[i] != char32_t(*p))
                return false;
        at_ = i;
        return true;
    }
    Variant read_value() {
        skip();
        if (at_ >= text_.size())
            fail("Unexpected end of text");
        const char32_t c = text_[at_];
        if (c == '{')
            return read_object();
        if (c == '[')
            return read_array();
        if (c == '"')
            return read_string();
        if (c == '-' || (c >= '0' && c <= '9'))
            return read_number();
        if (take("true"))
            return true;
        if (take("false"))
            return false;
        if (take("null"))
            return Variant();
        fail("Unexpected character");
    }
    Variant read_number() {
        std::string digits;
        while (at_ < text_.size() && text_[at_] < 128 && (std::isdigit(int(text_[at_])) || std::string_view("+-.eE").find(char(text_[at_])) != std::string_view::npos))
            digits += char(text_[at_++]);
        return String(digits).to_float();
    }
    String read_string() {
        std::u32string out;
        for (++at_;; ++at_) {
            if (at_ >= text_.size())
                fail("Unterminated String");
            const char32_t c = text_[at_];
            if (c == '"')
                break;
            if (c == '\n')
                ++line;
            if (c != '\\') {
                out += c;
                continue;
            }
            switch (++at_ < text_.size() ? text_[at_] : 0) {
                case 'b':
                    out += '\b';
                    break;
                case 't':
                    out += '\t';
                    break;
                case 'n':
                    out += '\n';
                    break;
                case 'f':
                    out += '\f';
                    break;
                case 'r':
                    out += '\r';
                    break;
                case 'u': {
                    char32_t code = read_hex();
                    if (code >= 0xD800 && code < 0xDC00 && at_ + 2 < text_.size() && text_[at_ + 1] == '\\' && text_[at_ + 2] == 'u') {
                        at_ += 2;
                        code = 0x10000 + ((code - 0xD800) << 10) + (read_hex() - 0xDC00);
                    }
                    out += code;
                    break;
                }
                case '"':
                case '\\':
                case '/':
                    out += text_[at_];
                    break;
                default:
                    fail("Invalid escape sequence");
            }
        }
        ++at_;
        return String(std::u32string_view(out));
    }
    char32_t read_hex() {
        if (at_ + 4 >= text_.size())
            fail("Unterminated String");
        const char32_t code = char32_t(String(text_.substr(at_ + 1, 4)).hex_to_int());
        at_ += 4;
        return code;
    }
    Variant read_array() {
        Array out;
        ++at_;
        for (skip(); !take("]"); skip()) {
            if (!out.is_empty() && !take(","))
                fail("Expected ','");
            skip();
            if (take("]"))
                break;
            out.append(read_value());
        }
        return out;
    }
    Variant read_object() {
        Dictionary out;
        ++at_;
        for (skip(); !take("}"); skip()) {
            if (!out.is_empty() && !take(","))
                fail("Expected '}' or ','");
            skip();
            if (take("}"))
                break;
            if (at_ >= text_.size() || text_[at_] != '"')
                fail("Expected key");
            const String key = read_string();
            skip();
            if (!take(":"))
                fail("Expected ':'");
            out.set(key, read_value());
        }
        return out;
    }

    std::u32string_view text_;
    std::size_t at_ = 0;
};

void escape_json(std::u32string& out, const String& text) {
    static const String HEX = "0123456789abcdef"_s;
    out += '"';
    for (char32_t c : text.view()) {
        switch (c) {
            case '\b':
                out += U"\\b";
                break;
            case '\f':
                out += U"\\f";
                break;
            case '\n':
                out += U"\\n";
                break;
            case '\r':
                out += U"\\r";
                break;
            case '\t':
                out += U"\\t";
                break;
            case '\v':
                out += U"\\v";
                break;
            case '\\':
                out += U"\\\\";
                break;
            case '"':
                out += U"\\\"";
                break;
            default:
                out += c;
        }
    }
    out += '"';
}

struct JsonWriter {
    String indent;
    bool sort_keys, full_precision;
    std::u32string out;

    void newline(int depth) {
        if (indent.is_empty())
            return;
        out += '\n';
        for (int i = 0; i < depth; ++i)
            out.append(indent.view());
    }
    void number(double value) {
        if (value == std::floor(value)) {
            out.append(Variant(value).stringify().view());
            return;
        }
        const int digits = full_precision ? 17 : 14;
        out.append(String::num(value, std::clamp(digits - int(std::floor(std::log10(std::abs(value)))), 0, 32)).view());
    }
    void write(const Variant& value, int depth) {
        switch (value.type()) {
            case TYPE_NIL:
                out += U"null";
                return;
            case TYPE_BOOL:
            case TYPE_INT:
                out.append(value.stringify().view());
                return;
            case TYPE_FLOAT:
                number(*value.peek<double>());
                return;
            case TYPE_DICTIONARY:
                write_object(*value.peek<Dictionary>(), depth);
                return;
            case TYPE_STRING:
                escape_json(out, *value.peek<String>());
                return;
            case TYPE_ARRAY:
            case TYPE_PACKED_BYTE_ARRAY:
            case TYPE_PACKED_INT32_ARRAY:
            case TYPE_PACKED_FLOAT32_ARRAY:
            case TYPE_PACKED_STRING_ARRAY:
                write_array(iterable(value), depth);
                return;
            default:
                escape_json(out, value.stringify());
        }
    }
    void write_array(const Array& values, int depth) {
        if (values.is_empty()) {
            out += U"[]";
            return;
        }
        out += '[';
        bool first = true;
        for (const Variant& value : values.items()) {
            if (!first)
                out += ',';
            first = false;
            newline(depth + 1);
            write(value, depth + 1);
        }
        newline(depth);
        out += ']';
    }
    void write_object(const Dictionary& values, int depth) {
        if (values.is_empty()) {
            out += U"{}";
            return;
        }
        Array keys = values.keys();
        if (sort_keys)
            keys.sort();
        out += '{';
        bool first = true;
        for (const Variant& key : keys.items()) {
            if (!first)
                out += ',';
            first = false;
            newline(depth + 1);
            escape_json(out, key.stringify());
            out += ':';
            if (!indent.is_empty())
                out += ' ';
            write(values[key], depth + 1);
        }
        newline(depth);
        out += '}';
    }
};

} // namespace

Int JSON::parse(const String& text) {
    JsonReader reader(text.view());
    try {
        data_ = reader.read();
        line_ = 0;
        message_ = String();
        return OK;
    } catch (const JsonReader::Error& error) {
        data_ = Variant();
        line_ = reader.line;
        message_ = String(error.text);
        return ERR_PARSE_ERROR;
    }
}
Variant JSON::parse_string(const String& text) {
    const Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK)
        push_error("JSON Zeile "_s, json->line_, ": "_s, json->message_);
    return json->data_;
}
String JSON::stringify(const Variant& value, const String& indent, bool sort_keys, bool full_precision) {
    JsonWriter writer{indent, sort_keys, full_precision, {}};
    writer.write(value, 0);
    return String(std::u32string_view(writer.out));
}

// -- Pruefsummen und Suchmuster --------------------------------------------------------------------------------------------------

HashingContext::HashingContext() = default;
HashingContext::~HashingContext() = default;
Int HashingContext::start(Int) {
    hash_ = std::make_unique<Sha256>();
    return OK;
}
Int HashingContext::update(const PackedByteArray& bytes) {
    hash_->update(bytes.data(), std::size_t(bytes.size()));
    return OK;
}
PackedByteArray HashingContext::finish() {
    PackedByteArray out;
    const auto digest = hash_->finish();
    out.items().assign(digest.begin(), digest.end());
    return out;
}

Ref<RegEx> RegEx::create_from_string(const String& pattern) {
    Ref<RegEx> regex = make<RegEx>();
    regex->compile(pattern);
    return regex;
}
Int RegEx::compile(const String& pattern) {
    pattern_ = pattern.utf8();
    return OK;
}
TypedArray<Ref<RegExMatch>> RegEx::search_all(const String& text) const {
    TypedArray<Ref<RegExMatch>> out;
    const std::string subject = text.utf8();
    const std::regex regex(pattern_);
    for (std::sregex_iterator it(subject.begin(), subject.end(), regex), end; it != end; ++it) {
        Ref<RegExMatch> match = make<RegExMatch>();
        for (const auto& group : *it)
            match->groups.append(String(group.str()));
        out.append(match);
    }
    return out;
}
String RegEx::sub(const String& text, const String& replacement, bool all) const {
    return String(std::regex_replace(text.utf8(), std::regex(pattern_), replacement.utf8(), all ? std::regex_constants::format_default : std::regex_constants::format_first_only));
}

// -- Zufall -----------------------------------------------------------------------------------------------------------------------

std::uint32_t RandomNumberGenerator::next() {
    const std::uint64_t old = state_;
    state_ = old * 6364136223846793005ull + (increment_ | 1);
    const auto shifted = std::uint32_t(((old >> 18) ^ old) >> 27);
    return std::rotr(shifted, int(old >> 59));
}
void RandomNumberGenerator::set_seed(Int seed) {
    seed_ = std::uint64_t(seed);
    state_ = 0;
    increment_ = 1442695040888963407ull << 1 | 1;
    next();
    state_ += seed_;
    next();
}
void RandomNumberGenerator::randomize() {
    if (fixed_seed >= 0)
        return set_seed(++fixed_seed);
    static std::atomic<std::uint64_t> salt{std::random_device{}()};
    set_seed(Int(std::uint64_t(Time::get_ticks_usec()) * 2654435761u ^ salt.fetch_add(0x9E3779B97F4A7C15ull) * 0xBF58476D1CE4E5B9ull));
}
double RandomNumberGenerator::randf() {
    const std::uint32_t exponent = next();
    if (exponent == 0)
        return 0.0;
    return std::ldexp(float(next() | 0x80000001u), -32 - std::countl_zero(exponent));
}
Int RandomNumberGenerator::randi_range(Int from, Int to) {
    if (from == to)
        return from;
    const Int low = mini(from, to);
    const std::uint32_t bound = std::uint32_t(maxi(from, to) - low) + 1u;
    if (bound == 0)
        return low + next();
    const std::uint32_t threshold = (0u - bound) % bound;
    while (true)
        if (const std::uint32_t r = next(); r >= threshold)
            return low + r % bound;
}
RandomNumberGenerator& global_random() {
    static const Ref<RandomNumberGenerator> random = make<RandomNumberGenerator>();
    return *random;
}

// -- Nebenlaeufigkeit -------------------------------------------------------------------------------------------------------------

namespace {
Variant run_guarded(const Callable& work) {
    try {
        return work.call();
    } catch (const ScriptError& error) {
        report_script_error(error.what());
        return Variant();
    }
}
std::map<Int, std::thread> tasks;
Int next_task = 0;
} // namespace

Thread::~Thread() {
    if (thread_.joinable())
        thread_.join();
}
Int Thread::start(const Callable& work, Int) {
    thread_ = std::thread([this, work] { result_ = run_guarded(work); });
    return OK;
}
Variant Thread::wait_to_finish() {
    thread_.join();
    return result_;
}
void Semaphore::wait() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return count_ > 0; });
    --count_;
}
void Semaphore::post(Int count) {
    {
        const std::lock_guard lock(mutex_);
        count_ += count;
    }
    changed_.notify_all();
}
Int WorkerThreadPool::add_task(const Callable& work, bool, const String&) {
    tasks[++next_task] = std::thread([work] { run_guarded(work); });
    return next_task;
}
Int WorkerThreadPool::wait_for_task_completion(Int task) {
    const auto it = tasks.find(task);
    if (it == tasks.end())
        return FAILED;
    it->second.join();
    tasks.erase(it);
    return OK;
}

} // namespace ddd
