#include "model.h"
#include <stdexcept>
#include <queue>
#include <algorithm>
#include <random>

MazeModel::MazeModel() {
    generate(11, 11, 42);
}

void MazeModel::generate(int rows, int cols, std::uint32_t seed) {
    if (rows < 5 || rows > 40 || cols < 5 || cols > 40) {
        throw std::invalid_argument("Розмір лабіринту має бути в межах 5..40");
    }
    // Для генерації ідеального лабіринту забезпечуємо непарні розміри
    if (rows % 2 == 0) --rows;
    if (cols % 2 == 0) --cols;

    rows_ = rows;
    cols_ = cols;
    seed_ = seed;
    grid_.assign(rows_, std::string(cols_, '#'));

    std::mt19937 rng(seed_);
    std::uint32_t state = rng();
    carveDFS(1, 1, state);

    start_ = {1, 1};
    grid_[1][1] = 'S';
    player_.setPos(start_);

    Pos ex{rows_ - 2, cols_ - 2};
    grid_[ex.r][ex.c] = 'E';
    exit_.setPos(ex);

    steps_ = 0;
    state_ = GameState::Playing;
}

void MazeModel::carveDFS(int r, int c, std::uint32_t& rngState) {
    grid_[r][c] = '.';
    int dirs[4][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}};
    // Перемішування напрямків через детермінований LCG/xorshift
    for (int i = 3; i > 0; --i) {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        int j = static_cast<int>(rngState % static_cast<std::uint32_t>(i + 1));
        std::swap(dirs[i], dirs[j]);
    }
    for (auto& d : dirs) {
        int nr = r + d[0];
        int nc = c + d[1];
        if (nr > 0 && nr < rows_ - 1 && nc > 0 && nc < cols_ - 1 && grid_[nr][nc] == '#') {
            grid_[r + d[0] / 2][c + d[1] / 2] = '.';
            carveDFS(nr, nc, rngState);
        }
    }
}

void MazeModel::loadFromLines(const std::vector<std::string>& lines) {
    if (lines.empty()) throw std::invalid_argument("порожній файл лабіринту");
    std::size_t w = lines[0].size();
    if (w < 3 || lines.size() < 3) throw std::invalid_argument("замалий розмір лабіринту");

    int sCount = 0, eCount = 0;
    Pos sPos{}, ePos{};

    for (std::size_t r = 0; r < lines.size(); ++r) {
        if (lines[r].size() != w) {
            throw std::invalid_argument("нерівні за довжиною рядки у файлі лабіринту");
        }
        for (std::size_t c = 0; c < w; ++c) {
            char ch = lines[r][c];
            if (ch != '#' && ch != '.' && ch != 'S' && ch != 'E') {
                throw std::invalid_argument("невідомий символ у лабіринті");
            }
            if (ch == 'S') { ++sCount; sPos = {static_cast<int>(r), static_cast<int>(c)}; }
            if (ch == 'E') { ++eCount; ePos = {static_cast<int>(r), static_cast<int>(c)}; }
        }
    }
    if (sCount != 1) throw std::invalid_argument("повинна бути рівно одна позначка старту S");
    if (eCount != 1) throw std::invalid_argument("немає виходу E (або їх більше одного)");

    rows_ = static_cast<int>(lines.size());
    cols_ = static_cast<int>(w);
    grid_ = lines;
    start_ = sPos;
    player_.setPos(sPos);
    exit_.setPos(ePos);
    steps_ = 0;
    state_ = GameState::Playing;

    if (shortestPathBFS().empty()) {
        throw std::invalid_argument("вихід E недосяжний зі старту S");
    }
}

std::vector<std::string> MazeModel::exportLines() const {
    return grid_;
}

bool MazeModel::canMove(int dr, int dc) const {
    int nr = player_.pos().r + dr;
    int nc = player_.pos().c + dc;
    if (nr < 0 || nr >= rows_ || nc < 0 || nc >= cols_) return false;
    return grid_[nr][nc] != '#';
}

bool MazeModel::movePlayer(int dr, int dc) {
    if (state_ != GameState::Playing || !canMove(dr, dc)) return false;
    Pos next{player_.pos().r + dr, player_.pos().c + dc};
    player_.setPos(next);
    ++steps_;
    if (next == exit_.pos()) state_ = GameState::Won;
    return true;
}

void MazeModel::setPlayerPos(Pos p) {
    player_.setPos(p);
    state_ = (p == exit_.pos()) ? GameState::Won : GameState::Playing;
}

std::vector<Pos> MazeModel::shortestPathBFS() const {
    std::vector<std::vector<bool>> vis(rows_, std::vector<bool>(cols_, false));
    std::vector<std::vector<Pos>> parent(rows_, std::vector<Pos>(cols_, {-1, -1}));
    std::queue<Pos> q;

    Pos src = player_.pos();
    Pos dst = exit_.pos();
    vis[src.r][src.c] = true;
    q.push(src);

    int dr[4] = {-1, 1, 0, 0};
    int dc[4] = {0, 0, -1, 1};

    while (!q.empty()) {
        Pos cur = q.front();
        q.pop();
        if (cur == dst) {
            std::vector<Pos> path;
            for (Pos p = dst; p.r != -1; p = parent[p.r][p.c]) {
                path.push_back(p);
                if (p == src) break;
            }
            std::reverse(path.begin(), path.end());
            return path;
        }
        for (int k = 0; k < 4; ++k) {
            int nr = cur.r + dr[k];
            int nc = cur.c + dc[k];
            if (nr >= 0 && nr < rows_ && nc >= 0 && nc < cols_ && !vis[nr][nc] && grid_[nr][nc] != '#') {
                vis[nr][nc] = true;
                parent[nr][nc] = cur;
                q.push({nr, nc});
            }
        }
    }
    return {};
}

bool MazeModel::findDfsRec(Pos cur, std::vector<std::vector<bool>>& vis, std::vector<Pos>& path) const {
    vis[cur.r][cur.c] = true;
    path.push_back(cur);
    if (cur == exit_.pos()) return true;

    int dr[4] = {-1, 1, 0, 0};
    int dc[4] = {0, 0, -1, 1};
    for (int k = 0; k < 4; ++k) {
        int nr = cur.r + dr[k];
        int nc = cur.c + dc[k];
        if (nr >= 0 && nr < rows_ && nc >= 0 && nc < cols_ && !vis[nr][nc] && grid_[nr][nc] != '#') {
            if (findDfsRec({nr, nc}, vis, path)) return true;
        }
    }
    path.pop_back();
    return false;
}

std::vector<Pos> MazeModel::anyPathDFS() const {
    std::vector<std::vector<bool>> vis(rows_, std::vector<bool>(cols_, false));
    std::vector<Pos> path;
    findDfsRec(player_.pos(), vis, path);
    return path;
}
