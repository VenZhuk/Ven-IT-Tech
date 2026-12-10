#include "render.h"
#include <iostream>
#include <set>

void renderMaze(const MazeModel& model, const std::vector<Pos>& hintPath) {
    std::set<std::pair<int, int>> pathSet;
    for (const auto& p : hintPath) pathSet.insert({p.r, p.c});

    std::cout << "\nКроків: " << model.steps() << " | Позиція: ("
              << model.playerPos().r << "," << model.playerPos().c << ")\n";
    for (int r = 0; r < model.rows(); ++r) {
        for (int c = 0; c < model.cols(); ++c) {
            if (model.playerPos().r == r && model.playerPos().c == c) {
                std::cout << '@';
            } else if (pathSet.count({r, c}) && model.cell(r, c) == '.') {
                std::cout << '*'; // підказка шляху без зміни сітки лабіринту
            } else {
                std::cout << model.cell(r, c);
            }
        }
        std::cout << "\n";
    }
}
