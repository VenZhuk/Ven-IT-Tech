#include "game_task.h"
#include "model.h"
#include "render.h"
#include "commands.h"
#include "save.h"
#include "menu_utils.h"
#include <iostream>
#include <fstream>
#include <filesystem>

void runDay9AutoTests();

namespace {
void playInteractive(MazeModel& model, CommandHistory& hist) {
    std::vector<Pos> hint;
    while (model.state() == GameState::Playing) {
        renderMaze(model, hint);
        hint.clear();
        std::cout << "Керування: W/A/S/D - рух, U - undo, R - redo, H - підказка BFS, P - порівняти BFS/DFS, Q - у меню: ";
        std::string cmd = trim(readLine(""));
        if (cmd.empty()) continue;
        char c = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd[0])));
        if (c == 'Q') break;
        else if (c == 'W') {
            if (model.canMove(-1, 0)) hist.run(std::make_unique<MoveMazeCommand>(model, -1, 0, "W"));
            else std::cout << "Стіна!\n";
        } else if (c == 'S') {
            if (model.canMove(1, 0)) hist.run(std::make_unique<MoveMazeCommand>(model, 1, 0, "S"));
            else std::cout << "Стіна!\n";
        } else if (c == 'A') {
            if (model.canMove(0, -1)) hist.run(std::make_unique<MoveMazeCommand>(model, 0, -1, "A"));
            else std::cout << "Стіна!\n";
        } else if (c == 'D') {
            if (model.canMove(0, 1)) hist.run(std::make_unique<MoveMazeCommand>(model, 0, 1, "D"));
            else std::cout << "Стіна!\n";
        } else if (c == 'U') {
            if (!hist.undo()) std::cout << "Немає ходів для скасування.\n";
        } else if (c == 'R') {
            if (!hist.redo()) std::cout << "Немає ходів для повторення.\n";
        } else if (c == 'H') {
            hint = model.shortestPathBFS();
            std::cout << "Найкоротший шлях BFS: " << (hint.empty() ? 0 : hint.size() - 1) << " кроків.\n";
        } else if (c == 'P') {
            auto bfs = model.shortestPathBFS();
            auto dfs = model.anyPathDFS();
            std::cout << "Довжина шляху BFS: " << (bfs.empty() ? 0 : bfs.size() - 1)
                      << " | Довжина шляху DFS: " << (dfs.empty() ? 0 : dfs.size() - 1) << "\n";
        }
    }
    if (model.state() == GameState::Won) {
        renderMaze(model);
        std::cout << "Вітаємо! Ви пройшли лабіринт за " << model.steps() << " кроків!\n";
        std::string name = readLine("Введіть ваше ім'я для таблиці рекордів: ");
        appendHighScore("data/game_scores.txt", name, model.steps(), model.rows(), model.cols());
        saveReplayLog("data/game_3.log", model.seed(), model.rows(), model.cols(), hist.actionLog());
    }
}
} // namespace

void gameMenu() {
    std::filesystem::create_directories("data");
    MazeModel model;
    CommandHistory hist;

    int choice = -1;
    do {
        std::cout << "\n=== ДЕНЬ 9. ГРА «ЛАБІРИНТ» (ВАРІАНТ 3) ===\n"
                  << "1. Згенерувати новий лабіринт за seed і грати\n"
                  << "2. Завантажити лабіринт із текстового файлу та грати\n"
                  << "3. Продовжити поточну гру\n"
                  << "4. Зберегти гру у бінарний файл (.sav)\n"
                  << "5. Завантажити гру з бінарного файлу (.sav)\n"
                  << "6. Демонстраційний режим (автопроходження за BFS)\n"
                  << "7. Таблиця рекордів\n"
                  << "8. Запустити автотести ядра (10 перевірок)\n"
                  << "0. Назад\n";
        choice = readInt("Ваш вибір: ", 0, 8);

        try {
            switch (choice) {
                case 1: {
                    int r = readInt("Висота (5..40): ", 5, 40);
                    int c = readInt("Ширина (5..40): ", 5, 40);
                    int seed = readInt("Seed генератора: ", 1, 1000000);
                    model.generate(r, c, static_cast<std::uint32_t>(seed));
                    hist.clear();
                    playInteractive(model, hist);
                    break;
                }
                case 2: {
                    std::string p = chooseFilePath("data/maze_sample.txt");
                    if (!std::filesystem::exists(p)) {
                        std::ofstream out(p);
                        out << "#######\n#S..#.#\n#.#.#.#\n#.#...#\n#.###.#\n#...#E#\n#######\n";
                    }
                    loadMazeText(p, model);
                    hist.clear();
                    playInteractive(model, hist);
                    break;
                }
                case 3:
                    playInteractive(model, hist);
                    break;
                case 4: {
                    std::string p = chooseFilePath("data/game_3.sav");
                    std::cout << (saveMazeBinary(p, model) ? "Гру збережено.\n" : "Помилка збереження.\n");
                    break;
                }
                case 5: {
                    std::string p = chooseFilePath("data/game_3.sav");
                    if (loadMazeBinary(p, model)) {
                        hist.clear();
                        std::cout << "Гру завантажено.\n";
                    } else {
                        std::cout << "Помилка читання збереження або невірний CRC-32.\n";
                    }
                    break;
                }
                case 6: {
                    model.generate(11, 11, 123);
                    auto path = model.shortestPathBFS();
                    std::cout << "Автодемонстрація (seed=123), знайдено маршрут довжиною " << (path.size() - 1) << " кроків:\n";
                    renderMaze(model, path);
                    break;
                }
                case 7:
                    showHighScores("data/game_scores.txt");
                    break;
                case 8:
                    runDay9AutoTests();
                    break;
                case 0: break;
            }
        } catch (const std::exception& e) {
            std::cout << "Помилка: " << e.what() << "\n";
        }
    } while (choice != 0);
}
