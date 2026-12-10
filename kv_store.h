#pragma once
#include <string>
#include <unordered_map>
#include <optional>
#include <fstream>
#include <cstdint>
#include <vector>

struct KvStats {
    std::size_t activeKeys = 0;
    std::uint64_t fileSize = 0;
    std::uint64_t liveBytes = 0;
    double usefulRatio = 0.0;
};

/// Append-only Key-Value сховище (Bitcask-стиль) з RAII та CRC-32
class KvStore {
public:
    explicit KvStore(std::string path);
    ~KvStore();

    KvStore(const KvStore&) = delete;
    KvStore& operator=(const KvStore&) = delete;

    void put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    bool remove(const std::string& key);
    void compact();
    KvStats stats() const;
    std::vector<std::string> keys() const;
    const std::string& path() const noexcept { return path_; }

private:
    std::string path_;
    mutable std::fstream file_;
    std::unordered_map<std::string, std::uint64_t> index_; // ключ -> зміщення запису у файлі
    std::uint64_t liveBytes_ = 0;

    void openAndRebuildIndex();
    void appendRecord(const std::string& key, const std::string& value, bool isTombstone);
};
