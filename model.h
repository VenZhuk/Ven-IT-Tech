#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <utility>

enum class GameState { Menu, Playing, Won, Lost };

struct Pos {
    int r = 0;
    int c = 0;
    bool operator==(const Pos& o) const noexcept { return r == o.r && c == o.c; }
    bool operator!=(const Pos& o) const noexcept { return !(*this == o); }
};

/// Абстрактний базовий клас сутності на полі лабіринту
class MazeEntity {
public:
    MazeEntity(Pos p, char sym) : pos_(p), sym_(sym) {}
    virtual ~MazeEntity() = default;
    Pos pos() const noexcept { return pos_; }
    void setPos(Pos p) noexcept { pos_ = p; }
    char symbol() const noexcept { return sym_; }
    virtual std::string role() const = 0;
protected:
    Pos pos_;
    char sym_;
};

class PlayerEntity : public MazeEntity {
public:
    explicit PlayerEntity(Pos p) : MazeEntity(p, '@') {}
    std::string role() const override { return "Гравець"; }
};

class ExitEntity : public MazeEntity {
public:
    explicit ExitEntity(Pos p) : MazeEntity(p, 'E') {}
    std::string role() const override { return "Вихід"; }
};

class MazeModel {
public:
    MazeModel();

    void generate(int rows, int cols, std::uint32_t seed);
    void loadFromLines(const std::vector<std::string>& lines);
    std::vector<std::string> exportLines() const;

    bool canMove(int dr, int dc) const;
    bool movePlayer(int dr, int dc);
    void setPlayerPos(Pos p);

    std::vector<Pos> shortestPathBFS() const;
    std::vector<Pos> anyPathDFS() const;

    int rows() const noexcept { return rows_; }
    int cols() const noexcept { return cols_; }
    char cell(int r, int c) const { return grid_[r][c]; }
    Pos startPos() const noexcept { return start_; }
    Pos exitPos() const noexcept { return exit_.pos(); }
    Pos playerPos() const noexcept { return player_.pos(); }
    GameState state() const noexcept { return state_; }
    void setState(GameState s) noexcept { state_ = s; }
    int steps() const noexcept { return steps_; }
    void setSteps(int s) noexcept { steps_ = s; }
    std::uint32_t seed() const noexcept { return seed_; }

private:
    int rows_ = 0;
    int cols_ = 0;
    std::vector<std::string> grid_;
    Pos start_{1, 1};
    PlayerEntity player_{{1, 1}};
    ExitEntity exit_{{1, 1}};
    GameState state_ = GameState::Menu;
    int steps_ = 0;
    std::uint32_t seed_ = 42;

    void carveDFS(int r, int c, std::uint32_t& rngState);
    bool findDfsRec(Pos cur, std::vector<std::vector<bool>>& vis, std::vector<Pos>& path) const;
};
