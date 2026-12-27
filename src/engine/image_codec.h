// Lesen und Schreiben von Bild- und Klangdateien.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ddd {

struct DecodedImage {
    int width = 0, height = 0;
    bool alpha = false;
    std::vector<std::uint8_t> pixels;
};
// Beide erwarten den Inhalt der Datei.
bool decode_png(const std::string& content, DecodedImage& out);
bool encode_png(const std::string& path, const std::uint8_t* rgba, int width, int height);
// Stereo-Kommazahlen
bool decode_ogg(const std::string& content, std::vector<float>& frames, double& rate);

} // namespace ddd
