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

    // GPIO
    inline constexpr uint64_t GPIO_BASE  = 0x01030000ULL;
    inline constexpr uint64_t GPIO_SIZE  = 256ULL;

    // controller at 0x01040000 (64 KiB)
    inline constexpr uint64_t CTRL_BASE = 0x01040000; 
    inline constexpr uint64_t CTRL_SIZE = 64ULL * 1024ULL; 

    // UART at 0x01030100 (0x100 bytes)
    inline constexpr uint64_t UART_BASE = 0x01030100; 
    inline constexpr uint64_t UART_SIZE = 256ULL; 

    // SPI at 0x01030200 (0x100 bytes)
    inline constexpr uint64_t SPI_BASE = 0x01030200ULL;
    inline constexpr uint64_t SPI_SIZE = 256ULL;

    inline constexpr uint64_t STUDENT_BASE = 0x01050000ULL;
    inline constexpr uint64_t STUDENT_SIZE = 64ULL * 1024ULL;
}