#include "storage_task.h"
#include "kv_store.h"
#include "binio.h"
#include "menu_utils.h"
#include <iostream>
#include <iomanip>
#include <fstream>

void runDay8AutoTests();

void storageMenu() {
    std::string dbPath = "data/day8_kv.bin";
    int choice = -1;

    do {
        std::cout << "\n=== ДЕНЬ 8. ФАЙЛОВИЙ ФОРМАТ BITCASK KV (ВАРІАНТ 3) ===\n"
                  << "Файл сховища: " << dbPath << "\n"
                  << "1. Записати ключ-значення (put)\n"
                  << "2. Прочитати значення за ключем (get)\n"
                  << "3. Видалити ключ (tombstone)\n"
                  << "4. Компактація файлу (compact)\n"
                  << "5. Статистика сховища\n"
                  << "6. Hexdump перших 128 байтів файлу\n"
                  << "7. Симулювати пошкодження 1 байта у файлі\n"
                  << "8. Запустити автотести та тест на 10 000 записів\n"
                  << "0. Назад\n";
        choice = readInt("Ваш вибір: ", 0, 8);

        try {
            switch (choice) {
                case 1: {
                    KvStore kv(dbPath);
                    std::string k = readLine("Ключ: ");
                    std::string v = readLine("Значення: ");
                    kv.put(k, v);
                    std::cout << "Записано.\n";
                    break;
                }
                case 2: {
                    KvStore kv(dbPath);
                    std::string k = readLine("Ключ: ");
                    auto res = kv.get(k);
                    if (res) std::cout << "Значення: " << *res << "\n";
                    else std::cout << "Ключ не знайдено.\n";
                    break;
                }
                case 3: {
                    KvStore kv(dbPath);
                    std::string k = readLine("Ключ для видалення: ");
                    std::cout << (kv.remove(k) ? "Записано tombstone.\n" : "Ключ не знайдено.\n");
                    break;
                }
                case 4: {
                    KvStore kv(dbPath);
                    kv.compact();
                    std::cout << "Компактацію виконано успішно.\n";
                    break;
                }
                case 5: {
                    KvStore kv(dbPath);
                    auto st = kv.stats();
                    std::cout << "Активних ключів: " << st.activeKeys
                              << "\nРозмір файлу: " << st.fileSize << " байт"
                              << "\nКорисні дані: " << st.liveBytes << " байт ("
                              << std::fixed << std::setprecision(1) << st.usefulRatio << "%)\n";
                    break;
                }
                case 6:
                    printHexDump(dbPath, 128);
                    break;
                case 7: {
                    std::fstream f(dbPath, std::ios::in | std::ios::out | std::ios::binary);
                    if (!f.is_open()) { std::cout << "Файл не відкрито.\n"; break; }
                    f.seekg(0, std::ios::end);
                    auto sz = f.tellg();
                    if (sz <= 12) { std::cout << "У файлі немає записів для пошкодження.\n"; break; }
                    f.seekg(-1, std::ios::end);
                    auto pos = f.tellg();
                    char b = 0;
                    f.read(&b, 1);
                    b ^= 0x01;
                    f.seekp(pos);
                    f.write(&b, 1);
                    std::cout << "Байт на зміщенні " << pos << " інвертовано.\n";
                    break;
                }
                case 8:
                    runDay8AutoTests();
                    break;
                case 0: break;
            }
        } catch (const std::exception& e) {
            std::cout << "Помилка сховища: " << e.what() << "\n";
        }
    } while (choice != 0);
}
