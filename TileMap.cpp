#include "TileMap.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <fstream>
#include <sstream>
#include <utility>
#include "DataParse.h"

bool TileMap::IsTerrainWalkable(int row, int col) const {
    if (row < 0 || row >= rows || col < 0 || col >= cols) return false; // Ngoài bản đồ
    const Tile t = data[static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col)];
    return t != Tile::Water && t != Tile::Rock; // Nước và đá không đi được
}

bool TileMap::IsOccupied(int row, int col) const {
    if (occupied.empty() || row < 0 || row >= rows || col < 0 || col >= cols) return false;
    const size_t idx = static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col);
    return idx < occupied.size() && occupied[idx] != 0;
}

void TileMap::SetOccupied(int row, int col, bool value) {
    if (row < 0 || row >= rows || col < 0 || col >= cols) return;
    if (occupied.size() != data.size()) occupied.assign(data.size(), 0); // cấp phát khi cần dùng lần đầu
    occupied[static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col)] = value ? 1 : 0;
}

void TileMap::SetFootprintOccupied(int row, int col, int w, int h, bool value) {
    for (int r = row; r < row + h; ++r) {
        for (int c = col; c < col + w; ++c) SetOccupied(r, c, value);
    }
}

bool TileMap::BlocksSight(int row, int col) const {
    if (row < 0 || row >= rows || col < 0 || col >= cols) return true;
    const size_t cells = static_cast<size_t>(rows) * static_cast<size_t>(cols);
    const size_t idx = static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col);
    if (idx < data.size() && data[idx] == Tile::Rock) return true;
    return sightBlockers.size() == cells && sightBlockers[idx] != 0; // lớp sai kích thước = không có ô nào bị công trình / cây che
}

void TileMap::SetFootprintBlocksSight(int row, int col, int w, int h, bool value) {
    if (rows <= 0 || cols <= 0) return;
    const size_t cells = static_cast<size_t>(rows) * static_cast<size_t>(cols);
    if (sightBlockers.size() != cells) {
        if (!value) return; // chưa có lớp nào thì không có gì để bỏ
        sightBlockers.assign(cells, 0); // cấp phát khi cần dùng lần đầu
    }
    for (int r = row; r < row + h; ++r) {
        for (int c = col; c < col + w; ++c) {
            if (r < 0 || r >= rows || c < 0 || c >= cols) continue;
            sightBlockers[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)] = value ? 1 : 0;
        }
    }
}

bool TileMap::IsWalkableTile(int row, int col) const {
    return IsTerrainWalkable(row, col) && !IsOccupied(row, col);
}

bool TileMap::IsWalkableWorld(float worldX, float worldY) const {
    const int c = static_cast<int>(std::floor(worldX / tileSize));
    const int r = static_cast<int>(std::floor(worldY / tileSize));
    return IsWalkableTile(r, c);
}

bool TileMap::CanBoxStandAt(float worldX, float worldY, float boxSize) const {
    // Thu nhỏ ô vẽ 1 chút (0.45 thay vì 0.5) để lính dễ lách qua khe hẹp
    const float half = boxSize * 0.45f;
    return IsWalkableWorld(worldX - half, worldY - half) &&
        IsWalkableWorld(worldX + half, worldY - half) &&
        IsWalkableWorld(worldX - half, worldY + half) &&
        IsWalkableWorld(worldX + half, worldY + half);
}

bool LoadTileMap(const std::string& filePath, TileMap& out) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        SDL_Log("Khong the mo file map: %s", filePath.c_str());
        return false;
    }

    std::vector<Tile> loadedMap;
    std::vector<SpawnPoint> spawnTiles; // toạ độ ô; đổi sang pixel khi đã biết kích thước map
    std::vector<SpawnPoint> enemyTiles;
    std::vector<SpawnPoint> animalTiles;
    std::vector<MineSpawn> loadedMines;
    std::vector<PlantSpawn> loadedPlants;
    std::vector<BuildingSpawn> loadedBuildings;
    int loadedGold = 0, loadedFood = 0, loadedWood = 0;
    std::string line;
    int rows = 0, cols = 0;
    const int maxTileCode = static_cast<int>(Tile::Desert);
    while (std::getline(file, line)) {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;

        if (line[first] == '@') {
            // Tách thành các từ: "@tên tham_số...". Tham số nào cũng đọc chặt (dataparse::Parse*).
            std::istringstream directive(line.substr(first + 1));
            std::string name;
            std::vector<std::string> args;
            directive >> name;
            for (std::string token; directive >> token;) args.push_back(token);
            auto bad = [&](const char* why) {
                SDL_Log("Dong lenh trong map khong hop le (%s): %s", why, line.c_str());
                return false;
                };
            if (name.empty()) return bad("thieu ten lenh");

            if (name == "spawn" || name == "enemy" || name == "target") {
                // @spawn / @enemy <cột> <hàng> [LoạiĐơnVị]
                float a = 0.0f, b = 0.0f;
                if (args.size() < 2 || !dataparse::ParseFloat(args[0], a) || !dataparse::ParseFloat(args[1], b)) return bad("can <cot> <hang>");
                if (args.size() > 3) return bad("co tham so thua");
                const std::string unitType = args.size() == 3 ? args[2] : std::string();
                (name == "spawn" ? spawnTiles : enemyTiles).push_back({ { a, b }, unitType });
            }
            else if (name == "animal") {
                // @animal <cột> <hàng> <Loại>: thú hoang (Deer, Lion, Elephant... trong Data/units.txt); bắt buộc ghi loại
                float a = 0.0f, b = 0.0f;
                if (args.size() != 3 || !dataparse::ParseFloat(args[0], a) || !dataparse::ParseFloat(args[1], b)) return bad("can <cot> <hang> <LoaiThu>");
                animalTiles.push_back({ { a, b }, args[2] });
            }
            else if (name == "gold" || name == "food" || name == "wood") {
                // @gold / @food / @wood <số>: vàng / thức ăn / gỗ ban đầu
                int amount = 0;
                if (args.size() != 1 || !dataparse::ParseInt(args[0], amount) || amount < 0) return bad("can mot so nguyen >= 0");
                (name == "gold" ? loadedGold : (name == "food" ? loadedFood : loadedWood)) = amount;
            }
            else if (name == "mine") {
                // @mine <cột> <hàng> [lượng]
                MineSpawn m;
                if (args.size() < 2 || args.size() > 3 || !dataparse::ParseInt(args[0], m.col) || !dataparse::ParseInt(args[1], m.row)) {
                    return bad("can <cot> <hang> [luong] la so nguyen");
                }
                if (args.size() == 3 && (!dataparse::ParseInt(args[2], m.amount) || m.amount <= 0)) return bad("luong phai la so nguyen > 0");
                loadedMines.push_back(m);
            }
            else if (name == "tree" || name == "fruit") {
                // @tree / @fruit <cột> <hàng> [lượng]
                PlantSpawn ps;
                ps.kind = (name == "tree") ? ResourceKind::Wood : ResourceKind::Food;
                ps.amount = DefaultResourceAmount(ps.kind);
                if (args.size() < 2 || args.size() > 3 || !dataparse::ParseInt(args[0], ps.col) || !dataparse::ParseInt(args[1], ps.row)) {
                    return bad("can <cot> <hang> [luong] la so nguyen");
                }
                if (args.size() == 3 && (!dataparse::ParseInt(args[2], ps.amount) || ps.amount <= 0)) return bad("luong phai la so nguyen > 0");
                loadedPlants.push_back(ps);
            }
            else if (name == "building") {
                // @building <Loại> <cột> <hàng> [player|enemy]
                BuildingSpawn bs;
                if (args.size() < 3 || args.size() > 4 || !dataparse::ParseInt(args[1], bs.col) || !dataparse::ParseInt(args[2], bs.row)) {
                    return bad("can <Loai> <cot> <hang> [player|enemy], cot/hang la so nguyen");
                }
                bs.type = args[0];
                if (args.size() == 4) {
                    if (args[3] == "player") bs.team = Team::Player;
                    else if (args[3] == "enemy") bs.team = Team::Enemy;
                    else return bad("phe phai la player hoac enemy");
                }
                loadedBuildings.push_back(bs);
            }
            else {
                SDL_Log("Lenh map khong ro: @%s", name.c_str());
                return false;
            }
            continue;
        }

        std::istringstream stream(line);
        std::vector<Tile> row;
        int tile = 0;
        while (stream >> tile) {
            if (tile < 0 || tile > maxTileCode) {
                SDL_Log("Gia tri tile khong hop le (chi chap nhan 0..%d).", maxTileCode);
                return false;
            }
            row.push_back(static_cast<Tile>(tile));
        }
        if (!stream.eof() || row.empty()) {
            SDL_Log("Dong map.txt chua du lieu khong hop le.");
            return false;
        }
        if (cols == 0) cols = static_cast<int>(row.size());
        if (static_cast<int>(row.size()) != cols) {
            SDL_Log("Cac dong trong map.txt phai co cung so cot.");
            return false;
        }
        loadedMap.insert(loadedMap.end(), row.begin(), row.end());
        ++rows;
    }

    if (rows == 0 || cols == 0) {
        SDL_Log("map.txt rong hoac khong co du lieu.");
        return false;
    }

    // Đổi toạ độ ô -> pixel; bỏ qua điểm nằm ngoài bản đồ.
    const float ts = out.tileSize;
    auto convert = [&](const std::vector<SpawnPoint>& in, const char* label) {
        std::vector<SpawnPoint> result;
        for (const auto& s : in) {
            const bool inside = s.pos.x >= 0.0f && s.pos.y >= 0.0f &&
                s.pos.x < static_cast<float>(cols) && s.pos.y < static_cast<float>(rows);
            if (!inside) {
                SDL_Log("@%s (%.1f, %.1f) nam ngoai map, bo qua.", label, s.pos.x, s.pos.y);
                continue;
            }
            result.push_back({ { s.pos.x * ts, s.pos.y * ts }, s.unitType });
        }
        return result;
        };
    std::vector<SpawnPoint> spawns = convert(spawnTiles, "spawn");
    std::vector<SpawnPoint> enemies = convert(enemyTiles, "enemy");
    std::vector<SpawnPoint> animals = convert(animalTiles, "animal");

    out.rows = rows;
    out.cols = cols;
    out.data = std::move(loadedMap);
    out.spawns = std::move(spawns);
    out.enemySpawns = std::move(enemies);
    out.animalSpawns = std::move(animals);

    // Mỏ và công trình: chỉ cần ô góc trên-trái nằm trong bản đồ ở đây; kích thước và địa hình được kiểm tra khi dựng ván (game/World.cpp) vì cần bảng loại công trình.
    auto insideMap = [&](int r, int c) { return r >= 0 && c >= 0 && r < rows && c < cols; };
    out.mines.clear();
    for (const auto& m : loadedMines) {
        if (!insideMap(m.row, m.col)) { SDL_Log("@mine (%d, %d) nam ngoai map, bo qua.", m.col, m.row); continue; }
        out.mines.push_back(m);
    }
    out.plants.clear();
    for (const auto& pl : loadedPlants) {
        if (!insideMap(pl.row, pl.col)) { SDL_Log("@%s (%d, %d) nam ngoai map, bo qua.", pl.kind == ResourceKind::Wood ? "tree" : "fruit", pl.col, pl.row); continue; }
        out.plants.push_back(pl);
    }
    out.buildings.clear();
    for (const auto& b : loadedBuildings) {
        if (!insideMap(b.row, b.col)) { SDL_Log("@building %s (%d, %d) nam ngoai map, bo qua.", b.type.c_str(), b.col, b.row); continue; }
        out.buildings.push_back(b);
    }
    out.startGold = loadedGold;
    out.startFood = loadedFood;
    out.startWood = loadedWood;
    out.occupied.clear(); // lớp ô bị chiếm thuộc ván đang chơi, không thuộc file map
    return true;
}
