#include "engine/files.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

#include "engine/pack_format.h"
#include "engine/services.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

namespace ddd::files {

fs::path to_path(const String& text) {
    const std::string utf8 = text.utf8();
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
}
String from_path(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return String(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()));
}

namespace {

constexpr const char* MARKER = "scenes/boot/boot.tscn";

fs::path program_path() {
#ifdef _WIN32
    wchar_t buffer[32768];
    return fs::path(std::wstring(buffer, GetModuleFileNameW(nullptr, buffer, DWORD(std::size(buffer)))));
#elif defined(__APPLE__)
    char buffer[4096];
    uint32_t size = sizeof buffer;
    std::error_code error;
    return _NSGetExecutablePath(buffer, &size) == 0 ? fs::canonical(buffer, error) : fs::path();
#else
    std::error_code error;
    return fs::read_symlink("/proc/self/exe", error);
#endif
}

// Die an das Programm angehaengten Daten.
class Pack {
public:
    struct Entry {
        std::uint64_t at = 0, size = 0;
    };

    Pack() : program_(program_path()) {
        std::ifstream in(program_, std::ios::binary | std::ios::ate);
        const auto length = std::uint64_t(std::max<std::streamoff>(in.tellg(), 0));
        PackTrailer trailer;
        if (!in || length < sizeof trailer)
            return;
        in.seekg(std::streamoff(length - sizeof trailer));
        in.read(reinterpret_cast<char*>(&trailer), sizeof trailer);
        if (!in || std::memcmp(trailer.magic, PACK_MAGIC, sizeof trailer.magic) != 0)
            return;
        const std::uint64_t end = length - sizeof trailer, start = end - trailer.size;
        in.seekg(std::streamoff(start + trailer.index_at));
        std::string line;
        for (std::uint64_t i = 0; i < trailer.count && std::getline(in, line); ++i) {
            std::istringstream words(line);
            Entry entry;
            std::string name;
            words >> entry.at >> entry.size;
            std::getline(words.ignore(1), name);
            entry.at += start;
            files_[name] = entry;
        }
    }

    bool empty() const { return files_.empty(); }
    bool is_file(const std::string& name) const { return files_.contains(name); }
    std::optional<std::string> read(const std::string& name) const {
        const auto it = files_.find(name);
        if (it == files_.end())
            return std::nullopt;
        std::ifstream in(program_, std::ios::binary);
        in.seekg(std::streamoff(it->second.at));
        std::string content(it->second.size, '\0');
        in.read(content.data(), std::streamsize(content.size()));
        return in ? std::optional(std::move(content)) : std::nullopt;
    }
    std::map<std::string, bool> list(const std::string& directory) const {
        const std::string prefix = directory.empty() ? "" : directory + "/";
        std::map<std::string, bool> found;
        for (auto it = files_.lower_bound(prefix); it != files_.end() && it->first.starts_with(prefix); ++it) {
            const std::string rest = it->first.substr(prefix.size());
            const std::size_t slash = rest.find('/');
            found[rest.substr(0, slash)] = slash != std::string::npos;
        }
        return found;
    }

private:
    fs::path program_;
    std::map<std::string, Entry> files_;
};

const Pack& pack() {
    static const Pack value;
    return value;
}

bool uses_pack() {
    static const bool value = OS::get_environment("DDD_RES"_s).is_empty() && !pack().empty();
    return value;
}

fs::path find_folder() {
    if (const String given = OS::get_environment("DDD_RES"_s); !given.is_empty())
        return to_path(given);
    const fs::path program = program_path().parent_path();
    // macOS legt die Daten im Programmpaket unter Resources ab
    for (const fs::path& start : {fs::current_path(), program, program.parent_path() / "Resources"}) {
        for (fs::path at = start; !at.empty(); at = at.parent_path()) {
            for (const fs::path& folder : {at, at / "res"})
                if (fs::exists(folder / MARKER))
                    return folder;
            if (at == at.parent_path())
                break;
        }
    }
    return fs::current_path();
}

std::vector<fs::path>& roots() {
    static std::vector<fs::path> value{find_folder()};
    return value;
}

bool is_resource(const String& path) {
    return path.begins_with("res://"_s);
}
std::string inner_path(const String& path) {
    return path.substr(6).trim_suffix("/"_s).utf8();
}
// Pfade ohne Anfang meinen wie in Godot die Spieldaten, ausser sie liegen im aktuellen Verzeichnis.
String named(const String& path) {
    std::error_code error;
    if (path.contains("://"_s) || to_path(path).is_absolute() || fs::exists(to_path(path), error))
        return path;
    return "res://"_s + path;
}
fs::path real_path(const String& path) {
    return to_path(is_resource(path) ? resource_path(path) : ProjectSettings::globalize_path(path));
}

void note(std::set<std::string>& where, const String& path) {
    static std::mutex guard;
    const std::lock_guard lock(guard);
    if (is_resource(path))
        where.insert(path.utf8());
}
void note_missing(const String& path) {
    note(missing(), path);
}

} // namespace

void add_root(const String& directory) {
    roots().push_back(to_path(directory));
}

std::set<std::string>& missing() {
    static std::set<std::string> value;
    return value;
}

std::set<std::string>& listed() {
    static std::set<std::string> value;
    return value;
}

String resource_path(const String& path) {
    const fs::path inner = to_path(path.substr(6).trim_suffix("/"_s));
    std::error_code error;
    for (const fs::path& root : roots())
        if (fs::exists(root / inner, error))
            return from_path(root / inner).trim_suffix("/"_s);
    return from_path(roots().front() / inner).trim_suffix("/"_s);
}

std::optional<std::string> read(const String& given) {
    const String path = named(given);
    if (is_resource(path) && uses_pack())
        if (auto content = pack().read(inner_path(path)))
            return content;
    const fs::path target = real_path(path);
    std::error_code error;
    std::ifstream in(target, std::ios::binary);
    if (!in || fs::is_directory(target, error)) {
        note_missing(path);
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return std::move(text).str();
}

bool is_file(const String& given) {
    const String path = named(given);
    if (is_resource(path) && uses_pack() && pack().is_file(inner_path(path)))
        return true;
    std::error_code error;
    const bool found = fs::is_regular_file(real_path(path), error);
    if (!found)
        note_missing(path);
    return found;
}

bool is_directory(const String& given) {
    const String path = named(given);
    if (is_resource(path) && uses_pack() && !pack().list(inner_path(path)).empty())
        return true;
    std::error_code error;
    const bool found = fs::is_directory(real_path(path), error);
    if (!found)
        note_missing(path);
    return found;
}

Entries list(const String& given) {
    const String path = named(given);
    note(listed(), path);
    std::map<std::string, bool> found;
    std::error_code error;
    if (is_resource(path) && uses_pack())
        found = pack().list(inner_path(path));
    const auto collect = [&](const fs::path& directory) {
        for (const fs::directory_entry& entry : fs::directory_iterator(directory, error))
            found.emplace(from_path(entry.path().filename()).utf8(), entry.is_directory());
    };
    if (!is_resource(path))
        collect(real_path(path));
    else
        for (const fs::path& root : roots())
            collect(root / to_path(path.substr(6)));
    Entries out;
    for (const auto& [name, directory] : found)
        out.emplace_back(String(name), directory);
    return out;
}

} // namespace ddd::files
