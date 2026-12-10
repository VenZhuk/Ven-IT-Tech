#pragma once
#include "model.h"
#include <string>
#include <vector>

bool saveMazeBinary(const std::string& path, const MazeModel& m);
bool loadMazeBinary(const std::string& path, MazeModel& m);
bool saveMazeText(const std::string& path, const MazeModel& m);
void loadMazeText(const std::string& path, MazeModel& m);
void appendHighScore(const std::string& path, const std::string& player, int steps, int rows, int cols);
void showHighScores(const std::string& path);
bool saveReplayLog(const std::string& path, std::uint32_t seed, int rows, int cols, const std::vector<std::string>& moves);
