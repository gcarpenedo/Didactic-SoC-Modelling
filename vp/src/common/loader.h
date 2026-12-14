#pragma once

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

// Reads a program image made by sw/Makefile (build/sw/<test>.hex).
//
// Format: one 32-bit word per line, written as a hex number, e.g. "0200006f".
// Word i (counting from 0) belongs at address IMEM base + 4*i: the testbench
// (tb_didactic.sv, $readmemh + load_L2) writes them there in this order.
//
// Each line is read as a number, like $readmemh does. This matters for the
// last line, which can be shorter than 8 digits when the program size is not
// a multiple of 4 bytes ("0a00" becomes 0x00000a00): same value as in the RTL.
//
// On success fills `words` and returns true. On error prints the reason and
// returns false.
inline bool read_hex(const std::string& path, std::vector<uint32_t>& words) {
    words.clear();

    std::ifstream file(path);
    if (!file) {
        std::fprintf(stderr, "loader: cannot open '%s'\n", path.c_str());
        return false;
    }

    // operator>> skips spaces, newlines and the '\r' of Windows line ends
    std::string token;
    while (file >> token) {
        bool valid = token.size() >= 1 && token.size() <= 8;
        for (char c : token) {
            if (!std::isxdigit(static_cast<unsigned char>(c))) valid = false;
        }
        if (!valid) {
            std::fprintf(stderr, "loader: '%s' line %zu: '%s' is not a 32-bit hex word\n",
                         path.c_str(), words.size() + 1, token.c_str());
            words.clear();
            return false;
        }
        words.push_back(static_cast<uint32_t>(std::stoul(token, nullptr, 16)));
    }

    if (words.empty()) {
        std::fprintf(stderr, "loader: '%s' is empty\n", path.c_str());
        return false;
    }
    return true;
}
