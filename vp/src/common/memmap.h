#pragma once

#include <cstdint>
#include <cstddef>

namespace memmap {
    // SRAM: 128 KiB starting from 0x01000000 (IMEM + DMEM windows)
    inline constexpr uint64_t SRAM_BASE = 0x01000000ULL;
    inline constexpr uint64_t SRAM_SIZE = 128ULL * 1024ULL;

    // EndOfTest: 0x01020380 (32-bit word = 4 bytes)
    inline constexpr uint64_t EOT_BASE  = 0x01020380ULL;
    inline constexpr uint64_t EOT_SIZE  = 4ULL;
}