// Haengt einen Ordner mit Spieldaten an ein Programm an: `ddd_pack <Ordner> <Programm>`. Frueher angehaengte Daten werden ersetzt.
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "engine/pack_format.h"

namespace fs = std::filesystem;
using namespace ddd;

namespace {

std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    if (!in)
        throw std::runtime_error("nicht lesbar: " + path.string());
    return std::move(text).str();
}

void drop_old_pack(const fs::path& program) {
    const std::uint64_t length = fs::file_size(program);
    PackTrailer trailer;
    if (length < sizeof trailer)
        return;
    std::ifstream in(program, std::ios::binary);
    in.seekg(std::streamoff(length - sizeof trailer));
    in.read(reinterpret_cast<char*>(&trailer), sizeof trailer);
    in.close();
    if (std::memcmp(trailer.magic, PACK_MAGIC, sizeof trailer.magic) == 0)
        fs::resize_file(program, length - sizeof trailer - trailer.size);
}

void append(const fs::path& folder, const fs::path& program) {
    std::vector<fs::path> paths;
    for (const auto& entry : fs::recursive_directory_iterator(folder))
        if (entry.is_regular_file())
            paths.push_back(entry.path());
    std::sort(paths.begin(), paths.end());
    std::ofstream out(program, std::ios::binary | std::ios::app);
    std::ostringstream index;
    PackTrailer trailer;
    for (const fs::path& path : paths) {
        const std::string content = read_file(path);
        out.write(content.data(), std::streamsize(content.size()));
        const std::u8string name = path.lexically_relative(folder).generic_u8string();
        index << trailer.index_at << ' ' << content.size() << ' ' << std::string(name.begin(), name.end()) << '\n';
        trailer.index_at += content.size();
        ++trailer.count;
    }
    const std::string lines = index.str();
    trailer.size = trailer.index_at + lines.size();
    std::memcpy(trailer.magic, PACK_MAGIC, sizeof trailer.magic);
    out.write(lines.data(), std::streamsize(lines.size()));
    out.write(reinterpret_cast<const char*>(&trailer), sizeof trailer);
    if (!out.flush())
        throw std::runtime_error("nicht schreibbar: " + program.string());
    std::cout << trailer.count << " Dateien, " << trailer.size / 1024 << " KB angehaengt\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Aufruf: ddd_pack <Ordner> <Programm>\n";
        return 2;
    }
    try {
        drop_old_pack(argv[2]);
        append(argv[1], argv[2]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
