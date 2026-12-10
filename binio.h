#pragma once
#include <cstdint>
#include <cstddef>
#include <ostream>
#include <istream>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>

inline std::uint32_t crc32(const unsigned char* data, std::size_t n, std::uint32_t crc = 0) {
    crc = ~crc;
    for (std::size_t i = 0; i < n; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

inline void writeU32(std::ostream& os, std::uint32_t v) {
    char b[4] = {
        static_cast<char>(v),
        static_cast<char>(v >> 8),
        static_cast<char>(v >> 16),
        static_cast<char>(v >> 24)
    };
    os.write(b, 4);
}

inline std::uint32_t readU32(std::istream& is) {
    unsigned char b[4] = {0, 0, 0, 0};
    is.read(reinterpret_cast<char*>(b), 4);
    return static_cast<std::uint32_t>(b[0]) |
           (static_cast<std::uint32_t>(b[1]) << 8) |
           (static_cast<std::uint32_t>(b[2]) << 16) |
           (static_cast<std::uint32_t>(b[3]) << 24);
}

inline void writeU64(std::ostream& os, std::uint64_t v) {
    writeU32(os, static_cast<std::uint32_t>(v & 0xFFFFFFFFull));
    writeU32(os, static_cast<std::uint32_t>((v >> 32) & 0xFFFFFFFFull));
}

inline std::uint64_t readU64(std::istream& is) {
    std::uint64_t lo = readU32(is);
    std::uint64_t hi = readU32(is);
    return lo | (hi << 32);
}

inline void printHexDump(const std::string& path, std::size_t maxBytes = 128) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        std::cout << "Не вдалося відкрити файл для hexdump: " << path << "\n";
        return;
    }
    unsigned char buf[16];
    std::size_t offset = 0;
    while (offset < maxBytes && in) {
        std::size_t toRead = std::min<std::size_t>(16, maxBytes - offset);
        in.read(reinterpret_cast<char*>(buf), static_cast<std::streamsize>(toRead));
        std::size_t got = static_cast<std::size_t>(in.gcount());
        if (got == 0) break;

        std::cout << std::hex << std::setw(8) << std::setfill('0') << offset << "  ";
        for (std::size_t i = 0; i < 16; ++i) {
            if (i < got) std::cout << std::setw(2) << static_cast<int>(buf[i]) << " ";
            else std::cout << "   ";
            if (i == 7) std::cout << " ";
        }
        std::cout << " |";
        for (std::size_t i = 0; i < got; ++i) {
            char c = (buf[i] >= 32 && buf[i] < 127) ? static_cast<char>(buf[i]) : '.';
            std::cout << c;
        }
        std::cout << "|\n" << std::dec << std::setfill(' ');
        offset += got;
    }
}
