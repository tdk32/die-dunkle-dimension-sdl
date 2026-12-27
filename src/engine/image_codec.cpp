#include "engine/image_codec.h"

#include <SDL3/SDL.h>

#include <cstring>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace ddd {

bool decode_png(const std::string& content, DecodedImage& out) {
    SDL_Surface* loaded = SDL_LoadPNG_IO(SDL_IOFromConstMem(content.data(), content.size()), true);
    if (!loaded)
        return false;
    // Auch eine Palette mit durchsichtigem Eintrag traegt Deckkraft.
    out.alpha = SDL_ISPIXELFORMAT_ALPHA(loaded->format) || SDL_SurfaceHasColorKey(loaded);
    if (const SDL_Palette* palette = SDL_GetSurfacePalette(loaded))
        for (int i = 0; i < palette->ncolors; ++i)
            out.alpha |= palette->colors[i].a != 255;
    SDL_Surface* surface = SDL_ConvertSurface(loaded, out.alpha ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24);
    SDL_DestroySurface(loaded);
    if (!surface)
        return false;
    out.width = surface->w;
    out.height = surface->h;
    const std::size_t row = std::size_t(surface->w) * (out.alpha ? 4 : 3);
    out.pixels.resize(row * std::size_t(surface->h));
    for (int y = 0; y < surface->h; ++y)
        std::memcpy(out.pixels.data() + std::size_t(y) * row, static_cast<const std::uint8_t*>(surface->pixels) + y * surface->pitch, row);
    SDL_DestroySurface(surface);
    return true;
}

bool encode_png(const std::string& path, const std::uint8_t* rgba, int width, int height) {
    SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, const_cast<std::uint8_t*>(rgba), width * 4);
    const bool saved = surface && SDL_SavePNG(surface, path.c_str());
    SDL_DestroySurface(surface);
    return saved;
}

bool decode_ogg(const std::string& content, std::vector<float>& frames, double& rate) {
    int channels = 0, sample_rate = 0;
    short* samples = nullptr;
    const int count = stb_vorbis_decode_memory(reinterpret_cast<const unsigned char*>(content.data()), int(content.size()), &channels, &sample_rate, &samples);
    if (count <= 0)
        return false;
    rate = sample_rate;
    frames.reserve(std::size_t(count) * 2);
    for (int i = 0; i < count; ++i) {
        frames.push_back(float(samples[i * channels]) / 32768.0f);
        frames.push_back(float(samples[i * channels + (channels > 1)]) / 32768.0f);
    }
    std::free(samples);
    return true;
}

} // namespace ddd
