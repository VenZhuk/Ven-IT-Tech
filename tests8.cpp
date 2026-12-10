#include "kv_store.h"
#include "binio.h"
#include <iostream>
#include <filesystem>
#include <chrono>

void runDay8AutoTests() {
    std::cout << "\n--- Автотести Key-Value сховища Bitcask (Варіант 3) ---\n";
    auto check = [](const std::string& name, bool ok) {
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    };

    const unsigned char testVec[] = "123456789";
    check("0. CRC-32('123456789') == 0xCBF43926", crc32(testVec, 9) == 0xCBF43926u);

    std::string p = "data/test_kv8.bin";
    std::filesystem::remove(p);

    {
        KvStore kv(p);
        kv.put("k1", "v1");
        kv.put("k2", "v2");
        kv.put("k1", "v3");
        check("1. put k1=v1, k2=v2, k1=v3 -> get('k1') == 'v3'", kv.get("k1").value_or("") == "v3");

        kv.remove("k2");
        check("2. delete k2 -> get('k2') не знайдено", !kv.get("k2").has_value());

        auto beforeSize = kv.stats().fileSize;
        kv.compact();
        auto afterSize = kv.stats().fileSize;
        check("3. compact() -> 1 активний запис, розмір файлу зменшився", kv.stats().activeKeys == 1 && afterSize < beforeSize);
    }

    {
        KvStore kvReopened(p);
        check("4. Перезапуск програми -> індекс відновлено, get('k1') == 'v3'", kvReopened.get("k1").value_or("") == "v3");
    }

    // Навмисне пошкодження 1 байта в кінці файлу
    {
        std::fstream f(p, std::ios::in | std::ios::out | std::ios::binary);
        f.seekg(-1, std::ios::end);
        auto pos = f.tellg();
        char b = 0;
        f.read(&b, 1);
        b ^= 0xFF;
        f.seekp(pos);
        f.write(&b, 1);
    }

    bool crcCaught = false;
    try {
        KvStore kvDamaged(p);
        (void)kvDamaged.get("k1");
    } catch (const std::runtime_error&) {
        crcCaught = true;
    }
    check("5. Пошкодження байта значення -> виявлено помилку CRC-32", crcCaught);

    // Навантажувальний тест на 10 000 записів
    std::string perfPath = "data/perf_kv8.bin";
    std::filesystem::remove(perfPath);
    auto t1 = std::chrono::steady_clock::now();
    {
        KvStore perf(perfPath);
        for (int i = 0; i < 10000; ++i) {
            perf.put("key_" + std::to_string(i), "value_payload_" + std::to_string(i));
        }
        auto t2 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10000; ++i) {
            auto v = perf.get("key_" + std::to_string(i));
            if (!v) throw std::runtime_error("Втрачено ключ у тесті 10 000");
        }
        auto t3 = std::chrono::steady_clock::now();
        auto writeMs = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
        auto readMs = std::chrono::duration_cast<std::chrono::milliseconds>(t3 - t2).count();
        std::cout << "[BENCHMARK 10 000 записів] Запис: " << writeMs << " мс | Читання: " << readMs
                  << " мс | Розмір файлу: " << perf.stats().fileSize << " байт\n";
    }
}
