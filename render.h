#pragma once
#include "model.h"
#include <vector>

void renderMaze(const MazeModel& model, const std::vector<Pos>& hintPath = {});
