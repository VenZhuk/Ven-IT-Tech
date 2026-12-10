#include "parser_task.h"
#include "parser.h"
#include "menu_utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <deque>
#include <filesystem>

void runDay7AutoTests();

void parserMenu() {
    IniDocument doc;
    std::deque<std::string> history;
    std::string sampleIni =
        "; Конфігурація сервера\n"
        "[db]\n"
        "host = localhost\n"
        "port = 5432\n"
        "ssl = true\n"
        "[app]\n"
        "url = ${db.host}:${db.port}\n"
        "roles = admin, user, guest\n";

    std::filesystem::create_directories("samples");
    {
        std::ofstream f("samples/config.ini");
        if (f.is_open()) f << sampleIni;
    }

    int choice = -1;
    do {
        std::cout << "\n=== ДЕНЬ 7. ПАРСЕР INI-КОНФІГУРАЦІЇ (ВАРІАНТ 3) ===\n"
                  << "1. Розібрати вбудований приклад INI та вивести AST\n"
                  << "2. Завантажити та розібрати INI з файлу\n"
                  << "3. Перевірити конфігурацію за схемою\n"
                  << "4. Зберегти поточний INI у файл\n"
                  << "5. Режим REPL (запити get <секція.ключ>, історія 10 команд)\n"
                  << "6. Запустити автотести (12 тестів)\n"
                  << "0. Назад\n";
        choice = readInt("Ваш вибір: ", 0, 6);

        try {
            switch (choice) {
                case 1: {
                    doc.parse(sampleIni);
                    for (const auto& w : doc.warnings()) std::cout << w << "\n";
                    doc.printAst(std::cout);
                    break;
                }
                case 2: {
                    std::string p = chooseFilePath("samples/config.ini");
                    std::ifstream in(p);
                    if (!in.is_open()) { std::cout << "Файл не знайдено.\n"; break; }
                    std::ostringstream oss;
                    oss << in.rdbuf();
                    doc.parse(oss.str());
                    for (const auto& w : doc.warnings()) std::cout << w << "\n";
                    doc.printAst(std::cout);
                    break;
                }
                case 3: {
                    std::vector<SchemaRule> rules = {
                        {"db.host", "string", true, false, 0, 0},
                        {"db.port", "int",    true, true, 1, 65535},
                        {"db.ssl",  "bool",   true, false, 0, 0}
                    };
                    auto errs = doc.validateSchema(rules);
                    if (errs.empty()) std::cout << "Схема валідна! Порушень не виявлено.\n";
                    else for (const auto& e : errs) std::cout << "Порушення: " << e << "\n";
                    break;
                }
                case 4: {
                    std::string p = chooseFilePath("samples/config_out.ini");
                    std::cout << (doc.saveToFile(p) ? "Збережено.\n" : "Помилка запису.\n");
                    break;
                }
                case 5: {
                    std::cout << "REPL (введіть 'секція.ключ' для читання, 'hist' для історії, 'exit' для виходу):\n";
                    while (true) {
                        std::string cmd = trim(readLine("ini> "));
                        if (cmd == "exit") break;
                        if (cmd == "hist") {
                            for (std::size_t i = 0; i < history.size(); ++i)
                                std::cout << "  " << (i + 1) << ": " << history[i] << "\n";
                            continue;
                        }
                        if (history.size() == 10) history.pop_front();
                        history.push_back(cmd);
                        try {
                            std::cout << "  => " << doc.getString(cmd) << "\n";
                        } catch (const std::exception& e) {
                            std::cout << "  Помилка: " << e.what() << "\n";
                        }
                    }
                    break;
                }
                case 6:
                    runDay7AutoTests();
                    break;
                case 0: break;
            }
        } catch (const std::exception& e) {
            std::cout << "Помилка розбору: " << e.what() << "\n";
        }
    } while (choice != 0);
}
