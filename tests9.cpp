#include "model.h"
#include "commands.h"
#include "save.h"
#include <iostream>
#include <vector>
#include <string>

void runDay9AutoTests() {
    std::cout << "\n--- Автотести гри «Лабіринт» (Варіант 3) ---\n";
    auto check = [](const std::string& name, bool ok) {
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    };

    // Контрольний приклад з методички
    std::vector<std::string> sample = {
        "#######",
        "#S..#.#",
        "#.#.#.#",
        "#.#...#",
        "#.###.#",
        "#...#E#",
        "#######"
    };
    MazeModel m;
    m.loadFromLines(sample);
    auto bfs = m.shortestPathBFS();
    check("1. Контрольний лабіринт: найкоротший шлях S->E = 8 кроків", bfs.size() == 9); // 9 вершин = 8 кроків

    bool noExitThrew = false;
    try {
        MazeModel bad;
        bad.loadFromLines({"#####", "#S..#", "#####"});
    } catch (const std::invalid_argument&) { noExitThrew = true; }
    check("2. Файл без позначки E -> помилка", noExitThrew);

    bool unevenThrew = false;
    try {
        MazeModel bad;
        bad.loadFromLines({"#####", "#S.E", "#####"});
    } catch (const std::invalid_argument&) { unevenThrew = true; }
    check("3. Нерівні за довжиною рядки -> помилка формату", unevenThrew);

    MazeModel gen1, gen2;
    gen1.generate(11, 11, 777);
    gen2.generate(11, 11, 777);
    check("4. Згенерований лабіринт має досяжний вихід", !gen1.shortestPathBFS().empty());
    check("5. Один і той самий seed двічі -> ідентичні лабіринти", gen1.exportLines() == gen2.exportLines());

    CommandHistory hist;
    Pos start = gen1.playerPos();
    if (gen1.canMove(1, 0)) hist.run(std::make_unique<MoveMazeCommand>(gen1, 1, 0, "S"));
    else hist.run(std::make_unique<MoveMazeCommand>(gen1, 0, 1, "D"));
    check("6. Виконання ходу через MoveMazeCommand змінює позицію", gen1.playerPos() != start);
    hist.undo();
    check("7. undo() повертає гравця на початкову позицію", gen1.playerPos() == start && gen1.steps() == 0);
    hist.redo();
    check("8. redo() повторює скасований хід", gen1.playerPos() != start && gen1.steps() == 1);

    saveMazeBinary("data/test_maze.sav", gen1);
    MazeModel loaded;
    bool savOk = loadMazeBinary("data/test_maze.sav", loaded);
    check("9. Бінарне збереження і завантаження з перевіркою CRC-32", savOk && loaded.playerPos() == gen1.playerPos());

    auto dfs = gen1.anyPathDFS();
    check("10. Рекурсивний DFS знаходить коректний шлях до виходу", !dfs.empty() && dfs.back() == gen1.exitPos());
}
