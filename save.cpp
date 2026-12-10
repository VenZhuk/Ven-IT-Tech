#include "save.h"
#include "binio.h"
#include "menu_utils.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <cstring>
#include <algorithm>
#include <ctime>

bool saveMazeBinary(const std::string& path, const MazeModel& m) {
    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;

    std::vector<unsigned char> payload;
    auto pushU32 = [&](std::uint32_t v) {
        for (int s = 0; s < 32; s += 8) payload.push_back(static_cast<unsigned char>((v >> s) & 0xFF));
    };
    pushU32(static_cast<std::uint32_t>(m.rows()));
    pushU32(static_cast<std::uint32_t>(m.cols()));
    pushU32(static_cast<std::uint32_t>(m.playerPos().r));
    pushU32(static_cast<std::uint32_t>(m.playerPos().c));
    pushU32(static_cast<std::uint32_t>(m.steps()));
    pushU32(m.seed());
    for (const auto& row : m.exportLines()) {
        payload.insert(payload.end(), row.begin(), row.end());
    }

    std::uint32_t crc = crc32(payload.data(), payload.size());
    out.write("GSAV", 4);
    writeU32(out, 1);
    out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    writeU32(out, crc);
    return true;
}

bool loadMazeBinary(const std::string& path, MazeModel& m) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;

    char magic[4] = {0};
    in.read(magic, 4);
    if (!in || std::memcmp(magic, "GSAV", 4) != 0) return false;
    std::uint32_t ver = readU32(in);
    if (!in || ver != 1) return false;

    std::vector<unsigned char> rest((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (rest.size() < 28) return false;

    std::size_t payloadLen = rest.size() - 4;
    std::uint32_t storedCrc = static_cast<std::uint32_t>(rest[payloadLen]) |
                              (static_cast<std::uint32_t>(rest[payloadLen + 1]) << 8) |
                              (static_cast<std::uint32_t>(rest[payloadLen + 2]) << 16) |
                              (static_cast<std::uint32_t>(rest[payloadLen + 3]) << 24);
    if (crc32(rest.data(), payloadLen) != storedCrc) return false;

    auto getU32 = [&](std::size_t off) -> std::uint32_t {
        return static_cast<std::uint32_t>(rest[off]) |
               (static_cast<std::uint32_t>(rest[off + 1]) << 8) |
               (static_cast<std::uint32_t>(rest[off + 2]) << 16) |
               (static_cast<std::uint32_t>(rest[off + 3]) << 24);
    };

    int rows = static_cast<int>(getU32(0));
    int cols = static_cast<int>(getU32(4));
    int pr = static_cast<int>(getU32(8));
    int pc = static_cast<int>(getU32(12));
    int steps = static_cast<int>(getU32(16));
    if (payloadLen != 24 + static_cast<std::size_t>(rows * cols)) return false;

    std::vector<std::string> lines;
    for (int r = 0; r < rows; ++r) {
        lines.emplace_back(reinterpret_cast<const char*>(&rest[24 + r * cols]), cols);
    }
    m.loadFromLines(lines);
    m.setPlayerPos({pr, pc});
    m.setSteps(steps);
    return true;
}

bool saveMazeText(const std::string& path, const MazeModel& m) {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    for (const auto& row : m.exportLines()) out << row << "\n";
    return true;
}

void loadMazeText(const std::string& path, MazeModel& m) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("Не вдалося відкрити текстовий файл лабіринту");
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    m.loadFromLines(lines);
}

void appendHighScore(const std::string& path, const std::string& player, int steps, int rows, int cols) {
    std::ofstream out(path, std::ios::app);
    if (!out.is_open()) return;
    std::time_t now = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", std::localtime(&now));
    out << player << ";" << steps << ";" << rows << "x" << cols << ";" << buf << "\n";
}

void showHighScores(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) { std::cout << "Таблиця рекордів ще порожня.\n"; return; }
    struct Rec { std::string name; int steps; std::string sz; std::string date; };
    std::vector<Rec> list;
    std::string line;
    while (std::getline(in, line)) {
        auto p = split(line, ';');
        if (p.size() == 4) {
            try { list.push_back({p[0], std::stoi(p[1]), p[2], p[3]}); } catch (...) {}
        }
    }
    std::sort(list.begin(), list.end(), [](const Rec& a, const Rec& b) { return a.steps < b.steps; });
    std::cout << "\n--- Таблиця рекордів (найменше кроків) ---\n";
    for (const auto& r : list) {
        std::cout << r.name << " | кроків: " << r.steps << " | поле: " << r.sz << " | " << r.date << "\n";
    }
}

bool saveReplayLog(const std::string& path, std::uint32_t seed, int rows, int cols, const std::vector<std::string>& moves) {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    out << seed << " " << rows << " " << cols << "\n";
    for (const auto& mv : moves) out << mv << "\n";
    return true;
}
