// SHA-256 fuer Spielstaende und Dateipruefungen.
#pragma once

#include <array>

#include "engine/string.h"

namespace ddd {

class Sha256 {
public:
    void update(const void* data, std::size_t size);
    std::array<std::uint8_t, 32> finish();

private:
    void block(const std::uint8_t* data);
    std::uint32_t state_[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::uint8_t buffer_[64] = {};
    std::size_t used_ = 0;
    std::uint64_t total_ = 0;
};

String sha256_hex(const void* data, std::size_t size);

} // namespace ddd
