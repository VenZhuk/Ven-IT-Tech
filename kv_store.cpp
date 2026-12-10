#include "kv_store.h"
#include "binio.h"
#include <filesystem>
#include <stdexcept>
#include <vector>
#include <cstring>

namespace {
constexpr char MAGIC[4] = {'B', 'C', 'K', 'V'};
constexpr std::uint32_t FORMAT_VERSION = 1;
constexpr std::uint32_t TOMBSTONE_LEN = 0xFFFFFFFFu;
constexpr std::uint64_t HEADER_SIZE = 12; // 4 magic + 4 version + 4 reserved
} // namespace

KvStore::KvStore(std::string path) : path_(std::move(path)) {
    std::filesystem::path p(path_);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    openAndRebuildIndex();
}

KvStore::~KvStore() {
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

void KvStore::openAndRebuildIndex() {
    index_.clear();
    liveBytes_ = HEADER_SIZE;

    bool exists = std::filesystem::exists(path_) && std::filesystem::file_size(path_) > 0;
    if (!exists) {
        std::ofstream init(path_, std::ios::binary);
        if (!init.is_open()) throw std::runtime_error("Не вдалося створити файл сховища");
        init.write(MAGIC, 4);
        writeU32(init, FORMAT_VERSION);
        writeU32(init, 0);
    }

    file_.open(path_, std::ios::in | std::ios::out | std::ios::binary);
    if (!file_.is_open()) throw std::runtime_error("Не вдалося відкрити файл сховища");

    char magic[4] = {0};
    file_.read(magic, 4);
    if (!file_ || std::memcmp(magic, MAGIC, 4) != 0) {
        throw std::runtime_error("Невірна сигнатура файлу (очікувалось BCKV)");
    }
    std::uint32_t ver = readU32(file_);
    if (!file_ || ver != FORMAT_VERSION) {
        throw std::runtime_error("Непідтримувана версія формату");
    }
    (void)readU32(file_); // reserved

    std::unordered_map<std::string, std::uint64_t> recSizes;
    while (true) {
        std::streampos pos = file_.tellg();
        if (pos == std::streampos(-1)) break;
        std::uint64_t offset = static_cast<std::uint64_t>(pos);

        std::uint32_t storedCrc = readU32(file_);
        if (file_.eof()) { file_.clear(); break; }
        std::uint32_t kLen = readU32(file_);
        std::uint32_t vLen = readU32(file_);
        if (!file_) throw std::runtime_error("Обірваний заголовок запису у файлі");

        bool tomb = (vLen == TOMBSTONE_LEN);
        std::uint32_t actualVLen = tomb ? 0 : vLen;

        std::string key(kLen, '\0');
        file_.read(key.data(), kLen);
        std::string val(actualVLen, '\0');
        if (actualVLen > 0) file_.read(val.data(), actualVLen);
        if (!file_) throw std::runtime_error("Обірвані дані запису у файлі");

        // Перевірка CRC-32 на етапі індексації
        std::vector<unsigned char> buf;
        buf.reserve(8 + kLen + actualVLen);
        for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((kLen >> s) & 0xFF));
        for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((vLen >> s) & 0xFF));
        buf.insert(buf.end(), key.begin(), key.end());
        buf.insert(buf.end(), val.begin(), val.end());
        if (crc32(buf.data(), buf.size()) != storedCrc) {
            throw std::runtime_error("Помилка CRC-32 при відкритті сховища на зміщенні " + std::to_string(offset));
        }

        std::uint64_t totalRec = 12ull + kLen + actualVLen;
        if (tomb) {
            if (index_.count(key)) {
                liveBytes_ -= recSizes[key];
                index_.erase(key);
                recSizes.erase(key);
            }
        } else {
            if (index_.count(key)) liveBytes_ -= recSizes[key];
            index_[key] = offset;
            recSizes[key] = totalRec;
            liveBytes_ += totalRec;
        }
    }
}

void KvStore::appendRecord(const std::string& key, const std::string& value, bool isTombstone) {
    std::uint32_t kLen = static_cast<std::uint32_t>(key.size());
    std::uint32_t vLen = isTombstone ? TOMBSTONE_LEN : static_cast<std::uint32_t>(value.size());

    std::vector<unsigned char> buf;
    buf.reserve(8 + key.size() + (isTombstone ? 0 : value.size()));
    for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((kLen >> s) & 0xFF));
    for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((vLen >> s) & 0xFF));
    buf.insert(buf.end(), key.begin(), key.end());
    if (!isTombstone) buf.insert(buf.end(), value.begin(), value.end());
    std::uint32_t crc = crc32(buf.data(), buf.size());

    file_.clear();
    file_.seekp(0, std::ios::end);
    std::uint64_t offset = static_cast<std::uint64_t>(file_.tellp());

    writeU32(file_, crc);
    writeU32(file_, kLen);
    writeU32(file_, vLen);
    file_.write(key.data(), static_cast<std::streamsize>(kLen));
    if (!isTombstone && !value.empty()) {
        file_.write(value.data(), static_cast<std::streamsize>(value.size()));
    }
    file_.flush();

    if (isTombstone) {
        index_.erase(key);
    } else {
        index_[key] = offset;
        liveBytes_ += 12ull + kLen + value.size();
    }
}

void KvStore::put(const std::string& key, const std::string& value) {
    appendRecord(key, value, false);
}

std::optional<std::string> KvStore::get(const std::string& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;

    file_.clear();
    file_.seekg(static_cast<std::streamoff>(it->second));
    std::uint32_t storedCrc = readU32(file_);
    std::uint32_t kLen = readU32(file_);
    std::uint32_t vLen = readU32(file_);
    if (!file_ || vLen == TOMBSTONE_LEN) throw std::runtime_error("Пошкоджений запис в індексі");

    std::string rKey(kLen, '\0');
    file_.read(rKey.data(), kLen);
    std::string rVal(vLen, '\0');
    if (vLen > 0) file_.read(rVal.data(), vLen);

    std::vector<unsigned char> buf;
    buf.reserve(8 + kLen + vLen);
    for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((kLen >> s) & 0xFF));
    for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((vLen >> s) & 0xFF));
    buf.insert(buf.end(), rKey.begin(), rKey.end());
    buf.insert(buf.end(), rVal.begin(), rVal.end());

    if (crc32(buf.data(), buf.size()) != storedCrc) {
        throw std::runtime_error("Помилка CRC-32 при читанні ключа '" + key + "'!");
    }
    return rVal;
}

bool KvStore::remove(const std::string& key) {
    if (!index_.count(key)) return false;
    appendRecord(key, "", true);
    return true;
}

void KvStore::compact() {
    std::string tmpPath = path_ + ".tmp";
    {
        std::ofstream tmp(tmpPath, std::ios::binary | std::ios::trunc);
        if (!tmp.is_open()) throw std::runtime_error("Не вдалося створити тимчасовий файл компактації");
        tmp.write(MAGIC, 4);
        writeU32(tmp, FORMAT_VERSION);
        writeU32(tmp, 0);

        for (const auto& [k, off] : index_) {
            auto valOpt = get(k);
            if (!valOpt) continue;
            const std::string& v = *valOpt;
            std::uint32_t kLen = static_cast<std::uint32_t>(k.size());
            std::uint32_t vLen = static_cast<std::uint32_t>(v.size());

            std::vector<unsigned char> buf;
            for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((kLen >> s) & 0xFF));
            for (int s = 0; s < 32; s += 8) buf.push_back(static_cast<unsigned char>((vLen >> s) & 0xFF));
            buf.insert(buf.end(), k.begin(), k.end());
            buf.insert(buf.end(), v.begin(), v.end());
            std::uint32_t crc = crc32(buf.data(), buf.size());

            writeU32(tmp, crc);
            writeU32(tmp, kLen);
            writeU32(tmp, vLen);
            tmp.write(k.data(), static_cast<std::streamsize>(kLen));
            tmp.write(v.data(), static_cast<std::streamsize>(vLen));
        }
    }
    file_.close();
    std::filesystem::rename(tmpPath, path_);
    openAndRebuildIndex();
}

KvStats KvStore::stats() const {
    KvStats st;
    st.activeKeys = index_.size();
    std::error_code ec;
    st.fileSize = std::filesystem::file_size(path_, ec);
    st.liveBytes = liveBytes_;
    st.usefulRatio = (st.fileSize > 0) ? (static_cast<double>(st.liveBytes) / st.fileSize) * 100.0 : 100.0;
    return st;
}

std::vector<std::string> KvStore::keys() const {
    std::vector<std::string> out;
    out.reserve(index_.size());
    for (const auto& [k, _] : index_) out.push_back(k);
    return out;
}
