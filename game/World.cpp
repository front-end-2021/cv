#include "game/World.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "game/Alerts.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/Fog.h"

namespace {
    // Điểm p có đứng được không (không đè nước/đá) và không đè lên các điểm trong `taken`.
    bool IsSpotFree(const GameState& g, const Waypoint& p, const std::vector<Waypoint>& taken) {
        if (!g.map.CanBoxStandAt(p.x, p.y, kSquareSize)) return false;
        for (const auto& t : taken) {
            if (std::hypot(t.x - p.x, t.y - p.y) < kSquareSize) return false;
        }
        return true;
    }

    // Tâm ô trống gần điểm (wx, wy) nhất. Trả về false nếu cả bản đồ không còn chỗ.
    bool FindNearestFreeSpot(const GameState& g, float wx, float wy,
        const std::vector<Waypoint>& taken, Waypoint& out) {
        float best = 1e18f;
        bool found = false;
        for (int row = 0; row < g.map.rows; ++row) {
            for (int col = 0; col < g.map.cols; ++col) {
                const Waypoint c{ (static_cast<float>(col) + 0.5f) * g.map.tileSize,
                                  (static_cast<float>(row) + 0.5f) * g.map.tileSize };
                if (!IsSpotFree(g, c, taken)) continue;
                const float d = (c.x - wx) * (c.x - wx) + (c.y - wy) * (c.y - wy);
                if (d < best) { best = d; out = c; found = true; }
            }
        }
        return found;
    }

    // Chỉ số loại đơn vị cho một điểm xuất phát: theo tên trong map, không có/không tồn tại thì mặc định theo phe.
    int ResolveTypeIndex(const GameState& g, const std::string& name, Team team) {
        if (!name.empty()) {
            const int idx = g.unitTypes.IndexOf(name);
            if (idx >= 0) return idx;
            SDL_Log("Khong co loai don vi '%s' trong Data/units.txt, dung loai mac dinh.", name.c_str());
        }
        return g.unitTypes.DefaultIndexFor(team);
    }
}

void InitializeWorld(GameState& g) {
    if (g.unitTypes.Empty()) g.unitTypes.LoadBuiltInDefaults();

    g.camera.x = 0.0f;
    g.camera.y = 0.0f - g.camera.topInset;   // chừa chỗ cho header ở đỉnh để hàng ô đầu tiên không bị che (topInset = 0 thì là 0)
    g.selection = SelectionBox{};
    g.minimapDragging = false;
    for (auto& group : g.controlGroups) group.clear();
    g.result = MatchResult::Playing;
    g.tickAccumulator = 0.0f;
    g.renderAlpha = 1.0f;
    g.tickCount = 0;
    g.matchEndTick = 0;
    g.settingsOpen = false;   // bảng cài đặt đóng lại khi chơi ván mới (bảng thống kê và các cài đặt giữ nguyên theo ý người chơi)

    // Dựng lại toàn bộ danh sách. nextEntityId KHÔNG đặt lại: ID cũ không bao giờ trùng ID mới.
    g.units.clear();
    g.projectiles.clear();
    g.pathQueue.clear();
    g.buildings.clear();
    g.resources.clear();
    g.map.ClearOccupancy();
    g.placement = PlacementMode{};
    g.attackMoveArmed = false;
    g.notice.clear();
    g.noticeTimer = 0.0f;
    ClearAlerts(g);
    g.gold[0] = g.gold[1] = 0;
    g.wood[0] = g.wood[1] = 0;
    g.food[0] = g.food[1] = 0;
    g.stone[0] = g.stone[1] = 0;
    if (g.buildingTypes.Empty()) g.buildingTypes.LoadBuiltInDefaults();

    // Công trình và mỏ đi trước để lính được đặt sau tự tránh các ô chúng chiếm.
    for (const auto& bs : g.map.buildings) {
        const int typeIndex = g.buildingTypes.IndexOf(bs.type);
        if (typeIndex < 0) {
            SDL_Log("Khong co loai cong trinh '%s' trong Data/buildings.txt, bo qua.", bs.type.c_str());
            continue;
        }
        PlaceResult result = PlaceResult::Ok;
        if (!PlaceBuilding(g, typeIndex, bs.row, bs.col, bs.team, true, &result)) {
            SDL_Log("@building %s (%d, %d) khong dat duoc (ma loi %d), bo qua.", bs.type.c_str(), bs.col, bs.row, static_cast<int>(result));
        }
    }
    // Nguồn tài nguyên (mỏ vàng 2x2 ô, cây 1x1 ô) phải nằm trọn trong map, trên địa hình đi được và không đè lên vật khác.
    auto placeResource = [&](ResourceKind kind, int row, int col, int amount, const char* label) {
        const int tiles = ResourceTiles(kind);
        bool ok = row >= 0 && col >= 0 && row + tiles <= g.map.rows && col + tiles <= g.map.cols;
        for (int r = row; ok && r < row + tiles; ++r) {
            for (int c = col; ok && c < col + tiles; ++c) ok = IsTileBuildable(g, r, c);
        }
        if (!ok) {
            SDL_Log("@%s (%d, %d) khong dat duoc (ngoai map, de len nuoc/da hoac len vat khac), bo qua.", label, col, row);
            return;
        }
        g.AddResource(row, col, amount, kind);
        };
    for (const auto& m : g.map.mines) placeResource(ResourceKind::Gold, m.row, m.col, m.amount, "mine");
    for (const auto& pl : g.map.plants) placeResource(pl.kind, pl.row, pl.col, pl.amount, pl.kind == ResourceKind::Wood ? "tree" : "fruit");
    g.Gold(Team::Player) = g.map.startGold;
    g.Food(Team::Player) = g.map.startFood;
    g.Wood(Team::Player) = g.map.startWood;
    g.economyActive = !g.map.buildings.empty() || !g.map.mines.empty() || !g.map.plants.empty() ||
        g.map.startGold > 0 || g.map.startFood > 0 || g.map.startWood > 0;

    // Map không có @spawn: dùng số lính mặc định, xếp quanh góc trên-trái.
    std::vector<SpawnPoint> playerSpawns = g.map.spawns;
    if (playerSpawns.empty()) {
        for (int i = 0; i < kDefaultPlayerUnitCount; ++i) {
            playerSpawns.push_back({ { g.map.tileSize * 1.5f, g.map.tileSize * 1.5f }, "" });
        }
    }
    g.units.reserve(playerSpawns.size() + g.map.enemySpawns.size() + g.map.animalSpawns.size());

    std::vector<Waypoint> placed;
    auto spawnUnit = [&](const SpawnPoint& sp, Team team) {
        Waypoint pos = sp.pos;
        if (!IsSpotFree(g, pos, placed) && !FindNearestFreeSpot(g, sp.pos.x, sp.pos.y, placed, pos)) {
            SDL_Log("Khong tim duoc cho dat mot don vi.");
        }
        placed.push_back(pos);
        Unit& u = g.AddUnit(pos.x, pos.y, team, ResolveTypeIndex(g, sp.unitType, team));
        if (team != Team::Player) { // kẻ địch và thú hoang có chỗ để quay về
            u.hasHome = true;
            u.home = pos;
        }
        };

    for (const auto& sp : playerSpawns) spawnUnit(sp, Team::Player);
    for (const auto& sp : g.map.enemySpawns) spawnUnit(sp, Team::Enemy);
    // Thú hoang: loại phải có thật (không có loại mặc định cho thú).
    for (const auto& sp : g.map.animalSpawns) {
        if (g.unitTypes.IndexOf(sp.unitType) < 0) {
            SDL_Log("@animal: khong co loai '%s' trong Data/units.txt, bo qua.", sp.unitType.c_str());
            continue;
        }
        spawnUnit(sp, Team::Neutral);
    }

    g.startCount[static_cast<int>(Team::Player)] = g.CountUnits(Team::Player, false);
    g.startCount[static_cast<int>(Team::Enemy)] = g.CountUnits(Team::Enemy, false);

    // Dựng lại lưới sương mù cho bản đồ này (cờ bật / tắt giữ nguyên); đã có lính và công trình nên tầm nhìn ban đầu được tính luôn.
    ResetFog(g);
}

void RemoveGoneUnits(GameState& g) {
    g.units.erase(std::remove_if(g.units.begin(), g.units.end(),
        [](const Unit& u) { return u.IsGone(); }), g.units.end());
}

void RemoveDepletedResources(GameState& g) {
    // Duyệt ngược để gỡ an toàn trong lúc lặp.
    for (size_t i = g.resources.size(); i-- > 0;) {
        if (g.resources[i].Depleted()) g.RemoveResource(g.resources[i].id);
    }
}

void UpdateMatchResult(GameState& g) {
    if (g.result != MatchResult::Playing) return;
    if (g.CountUnits(Team::Player, true) == 0 && !HasProductionBuilding(g, Team::Player)) {
        g.result = MatchResult::Defeat;
        SDL_Log("THAT BAI.");
    }
    else if (g.StartCount(Team::Enemy) > 0 && g.CountUnits(Team::Enemy, true) == 0) {
        g.result = MatchResult::Victory;
        SDL_Log("CHIEN THANG.");
    }
}
