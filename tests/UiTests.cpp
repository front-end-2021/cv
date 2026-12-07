// Kiểm thử giao diện & điều khiển của bước 5: Shift+click thêm vào vùng chọn, nhóm điều khiển Ctrl+số, HUD (bảng thông tin + nút lệnh).
// Không cần cửa sổ / SDL thật. Gồm:
//   - game/Selection.*: chọn thay thế / cộng thêm bằng Shift (kéo và bấm đơn lẻ), lính thắng công trình, nhả chuột nhanh, chọn riêng một lính
//   - nhóm điều khiển: lưu / gọi / lính chết / nhiều nhóm / ván mới; phím Ctrl+số và số (game/Commands.*) kể cả xung đột với phím huấn luyện
//   - nhóm điều khiển chứa công trình (ControlGroupBuildings / ControlGroupBuildingKeys), số rồi Space nhảy tới thành viên đầu nhóm (ControlGroupFocus),
//     nhà chính (MainBase), phím H về nhà chính (HomeKey), bảng phím Hold = D / Home = H (Hotkeys)
//   - camera chừa chỗ cho HUD ở đáy
//   - game/Hud.*: bố cục (không tràn cửa sổ, không đè nhau), nút theo thứ đang chọn, bật/tắt nút theo vàng và slot quân, vùng chặn chuột,
//     bấm từng loại nút, lưới ô lính, ô hàng đợi, bấm nhóm
//   - stress ngẫu nhiên: chọn / lưu / gọi / bấm HUD bừa, kiểm các bất biến
//   - double-click chọn cùng loại (game/Selection.*: SelectSameTypeOnScreen): vùng nhìn thấy (kể cả phần đáy bị HUD che), Shift, lính thắng công trình, địch / xác
//   - minimap (game/Minimap.*): bố cục trong bảng đáy, đổi tọa độ, chia địa hình phủ kín khung, bấm / kéo / chuột phải, không cuộn mép khi chuột trên minimap, vẽ không crash
//   - stress ngẫu nhiên thứ hai: double-click, minimap, chuột phải, camera
// Chạy: UiTests (thêm --gtest_filter=... để chọn). Số ván stress: biến môi trường UI_STRESS_SCENARIOS (mặc định 60).
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "TileMap.h"
#include "camera/camera.h"
#include "entity/UnitType.h"
#include "game/Commands.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/GameState.h"
#include "game/Game.h"
#include "game/Hud.h"
#include "game/Minimap.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Production.h"
#include "game/Render.h"
#include "game/Selection.h"
#include "game/Simulation.h"
#include "game/World.h"

namespace {
    // ---------------------------------------------------------------------------
    // Dụng cụ chung
    // ---------------------------------------------------------------------------
    struct Rng {
        std::uint32_t s;
        explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
        std::uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int Int(int lo, int hi) { return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1)); }
        bool Chance(int percent) { return Int(1, 100) <= percent; }
    };

    TileMap MakeOpenMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = 64.0f;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

    // Thức ăn và gỗ cấp dư sẵn để việc huấn luyện trong các test chỉ còn bị giới hạn bởi vàng (trừ khi test tự đổi).
    GameState MakeGame(int gold = 0, int food = 10000, int wood = 10000) {
        GameState g;
        g.map = MakeOpenMap(16, 24);   // 1536 x 1024 px
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.economyActive = true;
        g.Gold(Team::Player) = gold;
        g.Food(Team::Player) = food;
        g.Wood(Team::Player) = wood;
        return g;
    }

    int UnitIdx(const GameState& g, const char* name) { return g.unitTypes.IndexOf(name); }
    int BuildIdx(const GameState& g, const char* name) { return g.buildingTypes.IndexOf(name); }

    EntityId Spawn(GameState& g, Team team, Waypoint p, const char* type = "Soldier") {
        return g.AddUnit(p.x, p.y, team, UnitIdx(g, type)).id;
    }
    // Lính phe ta xếp thành hàng ngang cách nhau 100px trên dòng y (đủ xa để một cú bấm chỉ trúng một lính).
    EntityId SpawnAt(GameState& g, float x, float y, Team team = Team::Player, const char* type = "Soldier") {
        return g.AddUnit(x, y, team, UnitIdx(g, type)).id;
    }
    Unit& U(GameState& g, EntityId id) { return *g.FindUnit(id); }
    bool Sel(const GameState& g, EntityId id) { const Unit* u = g.FindUnit(id); return u && u->selected; }
    int SelectedUnitCount(const GameState& g) { int n = 0; for (const auto& u : g.units) if (u.selected) ++n; return n; }
    int SelectedBuildingCount(const GameState& g) { int n = 0; for (const auto& b : g.buildings) if (b.selected) ++n; return n; }

    Building& Prebuilt(GameState& g, const char* type, int row, int col, Team team = Team::Player) {
        PlaceResult r = PlaceResult::Ok;
        Building* b = PlaceBuilding(g, BuildIdx(g, type), row, col, team, true, &r);
        EXPECT_TRUE(b != nullptr) << "prebuilt " << type << " failed, result " << static_cast<int>(r);
        return *g.FindBuilding(b ? b->id : g.buildings.back().id);
    }
    Building& Foundation(GameState& g, const char* type, int row, int col) {
        PlaceResult r = PlaceResult::Ok;
        Building* b = PlaceBuilding(g, BuildIdx(g, type), row, col, Team::Player, false, &r);
        EXPECT_TRUE(b != nullptr) << "foundation " << type << " failed, result " << static_cast<int>(r);
        return *g.FindBuilding(b ? b->id : g.buildings.back().id);
    }
    void SelectOnlyBuilding(GameState& g, EntityId id) { DeselectAll(g); g.FindBuilding(id)->selected = true; }
    void SelectOnly(GameState& g, std::initializer_list<EntityId> ids) { DeselectAll(g); for (EntityId id : ids) U(g, id).selected = true; }

    // Camera ở (0,0) nên tọa độ màn hình = tọa độ thế giới.
    void Click(GameState& g, float x, float y, bool shift) {
        BeginSelection(g, x, y, shift);
        UpdateSelection(g, x, y);
        EndSelection(g);
    }
    void Drag(GameState& g, float x1, float y1, float x2, float y2, bool shift) {
        BeginSelection(g, x1, y1, shift);
        UpdateSelection(g, (x1 + x2) * 0.5f, (y1 + y2) * 0.5f);
        UpdateSelection(g, x2, y2);
        EndSelection(g);
    }
    void ClickUnit(GameState& g, EntityId id, bool shift) { Click(g, U(g, id).x, U(g, id).y, shift); }

    constexpr int kW = 1280;
    constexpr int kH = 720;

    // Bấm vào giữa nút đầu tiên khớp (action, arg; arg < 0 = không xét). Trả về HandleHudClick; false nếu không có nút đó.
    bool ClickHud(GameState& g, HudAction action, int arg = -1, bool shift = false, int w = kW, int h = kH) {
        const HudLayout L = BuildHudLayout(g, w, h);
        for (const auto& b : L.buttons) {
            if (b.action == action && (arg < 0 || b.arg == arg)) {
                return HandleHudClick(g, w, h, b.rect.x + b.rect.w * 0.5f, b.rect.y + b.rect.h * 0.5f, shift);
            }
        }
        EXPECT_TRUE(false) << "no HUD button for action " << static_cast<int>(action) << " arg " << arg;
        return false;
    }
    bool ClickUnitIcon(GameState& g, EntityId id, bool shift) {
        const HudLayout L = BuildHudLayout(g, kW, kH);
        for (const auto& b : L.buttons) {
            if (b.action == HudAction::SelectUnit && b.id == id) {
                return HandleHudClick(g, kW, kH, b.rect.x + b.rect.w * 0.5f, b.rect.y + b.rect.h * 0.5f, shift);
            }
        }
        EXPECT_TRUE(false) << "no unit icon for id " << id;
        return false;
    }

    const HudButton* FindButton(const HudLayout& L, HudAction action, int arg = -1) {
        for (const auto& b : L.buttons) {
            if (b.action == action && (arg < 0 || b.arg == arg)) return &b;
        }
        return nullptr;
    }
    int CountButtons(const HudLayout& L, HudAction action) {
        int n = 0;
        for (const auto& b : L.buttons) if (b.action == action) ++n;
        return n;
    }

    bool Overlaps(const SDL_FRect& a, const SDL_FRect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }
    bool InsideRect(const SDL_FRect& outer, const SDL_FRect& r) {
        return r.x >= outer.x - 0.01f && r.y >= outer.y - 0.01f && r.x + r.w <= outer.x + outer.w + 0.01f && r.y + r.h <= outer.y + outer.h + 0.01f;
    }

    void RunSteps(GameState& g, int ticks) { for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt); }

    // Ván có Townhall (slot + kho) để huấn luyện được.
    GameState EconomyGame(int gold = 500) {
        GameState g = MakeGame(gold);
        Prebuilt(g, "Townhall", 2, 2);
        return g;
    }
    EntityId TownhallId(const GameState& g) { return g.buildings.front().id; }
}

// ===========================================================================
// Shift + click / kéo: thêm vào vùng chọn
// ===========================================================================
TEST(SelectionShift, PlainBoxStillReplacesTheSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    Click(g, 300, 100, false);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, ShiftClickAddsAnotherUnit) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a });
    Click(g, 300, 100, true);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
    EXPECT_FALSE(Sel(g, c));
}

TEST(SelectionShift, ShiftClickCanBuildUpALargerSelectionOneByOne) {
    GameState g = MakeGame();
    std::vector<EntityId> ids;
    for (int i = 0; i < 5; ++i) ids.push_back(SpawnAt(g, 100.0f + 150.0f * static_cast<float>(i), 100));
    Click(g, 100, 100, false);
    for (int i = 1; i < 5; ++i) Click(g, 100.0f + 150.0f * static_cast<float>(i), 100, true);
    EXPECT_EQ(SelectedUnitCount(g), 5);
}

TEST(SelectionShift, ShiftClickOnASelectedUnitRemovesIt) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    Click(g, 100, 100, true);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, ShiftClickOnTheOnlySelectedUnitLeavesNothingSelected) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    Click(g, 100, 100, true);
    EXPECT_EQ(SelectedUnitCount(g), 0);
}

TEST(SelectionShift, ShiftDragAddsEveryUnitInsideTheBoxAndKeepsTheOldOnes) {
    GameState g = MakeGame();
    const EntityId old = SpawnAt(g, 100, 600);
    const EntityId in1 = SpawnAt(g, 300, 100), in2 = SpawnAt(g, 400, 150), out = SpawnAt(g, 900, 100);
    SelectOnly(g, { old });
    Drag(g, 250, 50, 450, 200, true);
    EXPECT_TRUE(Sel(g, old));
    EXPECT_TRUE(Sel(g, in1));
    EXPECT_TRUE(Sel(g, in2));
    EXPECT_FALSE(Sel(g, out));
}

TEST(SelectionShift, ShiftDragOverAlreadySelectedUnitsDoesNotDeselectThem) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 300, 100), b = SpawnAt(g, 400, 100);
    SelectOnly(g, { a });
    Drag(g, 250, 50, 450, 150, true);
    EXPECT_TRUE(Sel(g, a));   // kéo thì chỉ cộng thêm, không đảo chọn
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, ShiftClickOnEmptyGroundKeepsTheSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    Click(g, 900, 500, true);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, PlainClickOnEmptyGroundStillClearsTheSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    Click(g, 900, 500, false);
    EXPECT_EQ(SelectedUnitCount(g), 0);
}

TEST(SelectionShift, ShiftNeverSelectsEnemiesOrTheDead) {
    GameState g = MakeGame();
    const EntityId mine = SpawnAt(g, 100, 100);
    const EntityId foe = SpawnAt(g, 300, 100, Team::Enemy, "Grunt");
    const EntityId dead = SpawnAt(g, 500, 100);
    U(g, dead).TakeDamage(10000);
    SelectOnly(g, { mine });
    Drag(g, 0, 0, 700, 200, true);
    EXPECT_TRUE(Sel(g, mine));
    EXPECT_FALSE(Sel(g, foe));
    EXPECT_FALSE(Sel(g, dead));
}

TEST(SelectionShift, ShiftBoxKeepsOldSelectionWhileBoxMovesAcrossFrames) {
    GameState g = MakeGame();
    const EntityId old = SpawnAt(g, 100, 600), x = SpawnAt(g, 400, 100);
    SelectOnly(g, { old });
    BeginSelection(g, 350, 50, true);
    UpdateSelection(g, 450, 150);
    EXPECT_TRUE(Sel(g, x));
    EXPECT_TRUE(Sel(g, old));
    UpdateSelection(g, 360, 55);   // thu khung lại: x không còn trong khung nhưng vùng chọn cũ vẫn còn
    EXPECT_FALSE(Sel(g, x));
    EXPECT_TRUE(Sel(g, old));
    UpdateSelection(g, 450, 150);
    EXPECT_TRUE(Sel(g, x));
    EndSelection(g);
    EXPECT_TRUE(Sel(g, x));
    EXPECT_TRUE(Sel(g, old));
}

TEST(SelectionShift, UnitsBeatBuildingsEvenWhenAdding) {
    GameState g = MakeGame();
    Building& h = Prebuilt(g, "House", 8, 8);
    const EntityId hid = h.id;
    const EntityId a = SpawnAt(g, 100, 100);
    // Đang chọn lính, Shift + bấm công trình: công trình không được thêm vào.
    SelectOnly(g, { a });
    Click(g, h.x, h.y, true);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.FindBuilding(hid)->selected);
    // Đang chọn công trình, Shift + bấm lính: lính thắng, công trình bị bỏ chọn.
    SelectOnlyBuilding(g, hid);
    Click(g, 100, 100, true);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.FindBuilding(hid)->selected);
}

TEST(SelectionShift, ShiftClickAddsAndTogglesBuildings) {
    GameState g = MakeGame();
    const EntityId b1 = Prebuilt(g, "House", 2, 2).id;
    const EntityId b2 = Prebuilt(g, "House", 2, 8).id;
    SelectOnlyBuilding(g, b1);
    Click(g, g.FindBuilding(b2)->x, g.FindBuilding(b2)->y, true);
    EXPECT_TRUE(g.FindBuilding(b1)->selected);
    EXPECT_TRUE(g.FindBuilding(b2)->selected);
    Click(g, g.FindBuilding(b1)->x, g.FindBuilding(b1)->y, true);
    EXPECT_FALSE(g.FindBuilding(b1)->selected);
    EXPECT_TRUE(g.FindBuilding(b2)->selected);
}

TEST(SelectionShift, ShiftDragAddsBuildingsToABuildingSelection) {
    GameState g = MakeGame();
    const EntityId b1 = Prebuilt(g, "House", 2, 2).id;
    const EntityId b2 = Prebuilt(g, "House", 2, 8).id;
    SelectOnlyBuilding(g, b1);
    Drag(g, 400, 100, 700, 300, true);
    EXPECT_TRUE(g.FindBuilding(b1)->selected);
    EXPECT_TRUE(g.FindBuilding(b2)->selected);
}

TEST(SelectionShift, EnemyBuildingsAreNeverSelected) {
    GameState g = MakeGame();
    const EntityId foe = Prebuilt(g, "House", 8, 8, Team::Enemy).id;
    Click(g, g.FindBuilding(foe)->x, g.FindBuilding(foe)->y, true);
    EXPECT_FALSE(g.FindBuilding(foe)->selected);
    Click(g, g.FindBuilding(foe)->x, g.FindBuilding(foe)->y, false);
    EXPECT_FALSE(g.FindBuilding(foe)->selected);
}

TEST(SelectionShift, AUnitThatDiesMidDragLeavesTheSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    BeginSelection(g, 700, 500, true);
    U(g, a).TakeDamage(10000);
    UpdateSelection(g, 705, 505);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
    EndSelection(g);
    EXPECT_FALSE(Sel(g, a));
}

TEST(SelectionShift, ReleasingBeforeAnyUpdateStillAppliesTheClick) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    // Bấm và nhả trong cùng một khung hình (chưa có UpdateSelection nào): vẫn chọn.
    BeginSelection(g, 300, 100, false);
    EndSelection(g);
    EXPECT_TRUE(Sel(g, b));
    EXPECT_FALSE(Sel(g, a));
    // Cộng thêm cũng vậy.
    BeginSelection(g, 100, 100, true);
    EndSelection(g);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, EndSelectionClearsTheAdditiveState) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    BeginSelection(g, 100, 100, true);
    EXPECT_TRUE(g.selection.additive);
    EXPECT_EQ(static_cast<int>(g.selection.baseUnits.size()), 1);
    EndSelection(g);
    EXPECT_FALSE(g.selection.active);
    EXPECT_FALSE(g.selection.additive);
    EXPECT_TRUE(g.selection.baseUnits.empty());
    EXPECT_TRUE(g.selection.baseBuildings.empty());
    // Lần kéo thường kế tiếp không được dính vùng chọn cũ.
    Click(g, 900, 500, false);
    EXPECT_EQ(SelectedUnitCount(g), 0);
}

TEST(SelectionShift, WorksWithAScrolledCamera) {
    GameState g = MakeGame();
    g.camera.x = 400.0f;
    g.camera.y = 200.0f;
    const EntityId a = SpawnAt(g, 500, 300), b = SpawnAt(g, 800, 300);
    SelectOnly(g, { a });
    BeginSelection(g, 800.0f - g.camera.x, 300.0f - g.camera.y, true);
    UpdateSelection(g, 800.0f - g.camera.x, 300.0f - g.camera.y);
    EndSelection(g);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(SelectionShift, SelectOnlyUnitAndRemoveUnitFromSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    const EntityId foe = SpawnAt(g, 500, 100, Team::Enemy, "Grunt");
    const EntityId dead = SpawnAt(g, 700, 100);
    U(g, dead).TakeDamage(10000);
    SelectOnly(g, { a, b });
    EXPECT_TRUE(SelectOnlyUnit(g, b));
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
    EXPECT_FALSE(SelectOnlyUnit(g, foe));
    EXPECT_FALSE(SelectOnlyUnit(g, dead));
    EXPECT_FALSE(SelectOnlyUnit(g, 99999));
    EXPECT_TRUE(Sel(g, b)); // lần thất bại không đổi gì
    SelectOnly(g, { a, b });
    RemoveUnitFromSelection(g, a);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
    RemoveUnitFromSelection(g, 99999); // ID lạ: không sao
}

// ===========================================================================
// Nhóm điều khiển
// ===========================================================================
TEST(ControlGroups, SaveThenRecallSelectsExactlyTheGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b });
    EXPECT_EQ(SaveControlGroup(g, 1), 2);
    SelectOnly(g, { c });
    EXPECT_EQ(RecallControlGroup(g, 1), 2);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
    EXPECT_FALSE(Sel(g, c));
}

TEST(ControlGroups, SavingReplacesThePreviousGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 2);
    SelectOnly(g, { b });
    SaveControlGroup(g, 2);
    SelectOnly(g, {});
    EXPECT_EQ(RecallControlGroup(g, 2), 1);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(Sel(g, b));
}

TEST(ControlGroups, GroupsAreIndependentAndAUnitMayBeInSeveral) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    SaveControlGroup(g, 1);
    SelectOnly(g, { b });
    SaveControlGroup(g, 9);
    EXPECT_EQ(ControlGroupSize(g, 1), 2);
    EXPECT_EQ(ControlGroupSize(g, 9), 1);
    EXPECT_EQ(ControlGroupSize(g, 5), 0);
    RecallControlGroup(g, 1);
    EXPECT_EQ(SelectedUnitCount(g), 2);
    RecallControlGroup(g, 9);
    EXPECT_EQ(SelectedUnitCount(g), 1);
    EXPECT_TRUE(Sel(g, b));
}

TEST(ControlGroups, OnlySelectedLivingPlayerUnitsAreSaved) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), notSelected = SpawnAt(g, 300, 100);
    const EntityId foe = SpawnAt(g, 500, 100, Team::Enemy, "Grunt");
    const EntityId dead = SpawnAt(g, 700, 100);
    U(g, dead).TakeDamage(10000);
    U(g, foe).selected = true;     // (không thể xảy ra qua giao diện, nhưng nhóm vẫn không được nhận)
    U(g, dead).selected = true;
    U(g, a).selected = true;
    EXPECT_EQ(SaveControlGroup(g, 3), 1);
    DeselectAll(g);
    RecallControlGroup(g, 3);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, notSelected));
    EXPECT_FALSE(Sel(g, foe));
    EXPECT_FALSE(Sel(g, dead));
}

TEST(ControlGroups, SavingWithNothingSelectedKeepsTheOldGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 4);
    DeselectAll(g);
    EXPECT_EQ(SaveControlGroup(g, 4), 0);
    EXPECT_EQ(ControlGroupSize(g, 4), 1);
}

// ---- Nhóm điều khiển chứa công trình (Ctrl+số lưu được cả nhà) ----
TEST(ControlGroupBuildings, ABuildingGoesIntoAGroupWhenNoUnitIsSelected) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, house);
    EXPECT_EQ(SaveControlGroup(g, 1), 1);
    EXPECT_EQ(ControlGroupSize(g, 1), 1);
    EXPECT_TRUE(ControlGroupHoldsBuildings(g, 1));
    SelectOnly(g, { a });
    EXPECT_EQ(RecallControlGroup(g, 1), 1);
    EXPECT_TRUE(g.FindBuilding(house)->selected);
    EXPECT_FALSE(Sel(g, a));                 // gọi nhóm nhà thay luôn vùng chọn lính
}

TEST(ControlGroupBuildings, EverySelectedBuildingIsSaved) {
    GameState g = EconomyGame();
    const EntityId town = TownhallId(g);
    const EntityId barracks = Prebuilt(g, "Barracks", 8, 14).id;
    const EntityId house = Prebuilt(g, "House", 12, 4).id;
    const EntityId other = Prebuilt(g, "House", 12, 8).id;
    DeselectAll(g);
    for (EntityId id : { town, barracks, house }) g.FindBuilding(id)->selected = true;
    EXPECT_EQ(SaveControlGroup(g, 4), 3);
    DeselectAll(g);
    EXPECT_EQ(RecallControlGroup(g, 4), 3);
    EXPECT_TRUE(g.FindBuilding(town)->selected && g.FindBuilding(barracks)->selected && g.FindBuilding(house)->selected);
    EXPECT_FALSE(g.FindBuilding(other)->selected);
    EXPECT_EQ(SelectedUnitCount(g), 0);
    EXPECT_TRUE(IsControlGroupSelected(g, 4));
}

TEST(ControlGroupBuildings, UnitsWinWhenBothSomehowCarryTheSelectedFlag) {   // không xảy ra qua giao diện; nhóm vẫn thuần một loại
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    U(g, a).selected = true;
    g.FindBuilding(house)->selected = true;
    EXPECT_EQ(SaveControlGroup(g, 1), 1);
    EXPECT_FALSE(ControlGroupHoldsBuildings(g, 1));
    DeselectAll(g);
    EXPECT_EQ(RecallControlGroup(g, 1), 1);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.FindBuilding(house)->selected);
}

TEST(ControlGroupBuildings, SavingReplacesAGroupOfTheOtherKind) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnly(g, { a });
    SaveControlGroup(g, 2);
    SelectOnlyBuilding(g, house);
    EXPECT_EQ(SaveControlGroup(g, 2), 1);    // nhóm lính cũ bị thay bằng nhóm nhà
    EXPECT_TRUE(ControlGroupHoldsBuildings(g, 2));
    SelectOnly(g, { a });
    SaveControlGroup(g, 2);                  // và ngược lại
    EXPECT_FALSE(ControlGroupHoldsBuildings(g, 2));
    DeselectAll(g);
    RecallControlGroup(g, 2);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.FindBuilding(house)->selected);
}

TEST(ControlGroupBuildings, EnemyBuildingsAreNeverSavedAndNothingSelectedKeepsTheOldGroup) {
    GameState g = MakeGame();
    const EntityId mine = Prebuilt(g, "House", 8, 8).id;
    const EntityId theirs = Prebuilt(g, "House", 12, 12, Team::Enemy).id;
    SelectOnlyBuilding(g, mine);
    SaveControlGroup(g, 1);
    DeselectAll(g);
    g.FindBuilding(theirs)->selected = true;   // (không xảy ra qua giao diện)
    EXPECT_EQ(SaveControlGroup(g, 1), 0);
    EXPECT_EQ(ControlGroupSize(g, 1), 1);
    DeselectAll(g);
    EXPECT_EQ(SaveControlGroup(g, 1), 0);
    EXPECT_EQ(ControlGroupSize(g, 1), 1);
    RecallControlGroup(g, 1);
    EXPECT_TRUE(g.FindBuilding(mine)->selected);
    EXPECT_FALSE(g.FindBuilding(theirs)->selected);
}

TEST(ControlGroupBuildings, AFoundationCanBeGrouped) {
    GameState g = MakeGame(1000);
    const EntityId f = Foundation(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, f);
    EXPECT_EQ(SaveControlGroup(g, 1), 1);
    DeselectAll(g);
    EXPECT_EQ(RecallControlGroup(g, 1), 1);
    EXPECT_TRUE(g.FindBuilding(f)->selected);
}

TEST(ControlGroupBuildings, DestroyedBuildingsDropOutOfTheGroup) {
    GameState g = EconomyGame();
    const EntityId town = TownhallId(g);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    DeselectAll(g);
    g.FindBuilding(town)->selected = true;
    g.FindBuilding(house)->selected = true;
    SaveControlGroup(g, 1);
    ASSERT_TRUE(DestroyBuilding(g, house));
    EXPECT_EQ(ControlGroupSize(g, 1), 1);
    DeselectAll(g);
    EXPECT_EQ(RecallControlGroup(g, 1), 1);
    EXPECT_EQ(static_cast<int>(g.controlGroups[0].size()), 1);   // đã dọn khỏi danh sách
    EXPECT_TRUE(g.FindBuilding(town)->selected);
}

TEST(ControlGroupBuildings, AGroupWhoseBuildingsAreAllGoneCannotBeRecalled) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, house);
    SaveControlGroup(g, 3);
    ASSERT_TRUE(DestroyBuilding(g, house));
    EXPECT_EQ(ControlGroupSize(g, 3), 0);
    EXPECT_FALSE(ControlGroupHoldsBuildings(g, 3));
    SelectOnly(g, { a });
    EXPECT_EQ(RecallControlGroup(g, 3), 0);
    EXPECT_TRUE(Sel(g, a));                  // vùng chọn hiện tại giữ nguyên
}

TEST(ControlGroupBuildings, IsControlGroupSelectedNeedsAnExactMatch) {
    GameState g = EconomyGame();
    const EntityId town = TownhallId(g);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    const EntityId a = SpawnAt(g, 700, 700);
    DeselectAll(g);
    g.FindBuilding(town)->selected = true;
    g.FindBuilding(house)->selected = true;
    SaveControlGroup(g, 1);
    EXPECT_TRUE(IsControlGroupSelected(g, 1));
    g.FindBuilding(house)->selected = false;
    EXPECT_FALSE(IsControlGroupSelected(g, 1));       // thiếu
    g.FindBuilding(house)->selected = true;
    const EntityId extra = Prebuilt(g, "House", 12, 8).id;
    g.FindBuilding(extra)->selected = true;
    EXPECT_FALSE(IsControlGroupSelected(g, 1));       // thừa
    g.FindBuilding(extra)->selected = false;
    EXPECT_TRUE(IsControlGroupSelected(g, 1));
    U(g, a).selected = true;                          // (không xảy ra qua giao diện) có lính đang chọn thì không còn là nhóm công trình
    EXPECT_FALSE(IsControlGroupSelected(g, 1));
}

TEST(ControlGroupBuildings, RecallCancelsADragInProgress) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 700, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, house);
    SaveControlGroup(g, 1);
    BeginSelection(g, 650, 50, false);                // đang kéo quanh a
    UpdateSelection(g, 750, 150);
    EXPECT_TRUE(Sel(g, a));
    RecallControlGroup(g, 1);
    UpdateSelection(g, 760, 160);                     // khung hình sau: khung kéo không được ghi đè vùng chọn vừa gọi
    EXPECT_TRUE(g.FindBuilding(house)->selected);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_FALSE(g.selection.active);
}

TEST(ControlGroupBuildings, ANewMatchClearsBuildingGroupsToo) {
    GameState g = MakeGame();
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, house);
    SaveControlGroup(g, 1);
    InitializeWorld(g);
    EXPECT_EQ(ControlGroupSize(g, 1), 0);
    EXPECT_TRUE(g.controlGroups[0].empty());
}

TEST(ControlGroups, RecallingAnEmptyGroupKeepsTheCurrentSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    EXPECT_EQ(RecallControlGroup(g, 6), 0);
    EXPECT_TRUE(Sel(g, a));
}

TEST(ControlGroups, RecallReplacesABuildingSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 1);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    SelectOnlyBuilding(g, house);
    RecallControlGroup(g, 1);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_EQ(SelectedBuildingCount(g), 0);
}

TEST(ControlGroups, DeadAndRemovedUnitsDropOutOfTheGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b, c });
    SaveControlGroup(g, 1);
    U(g, b).TakeDamage(10000);                       // chết (còn trong danh sách lúc diễn hoạt ảnh chết)
    EXPECT_EQ(ControlGroupSize(g, 1), 2);
    RunSteps(g, 90);                                      // hoạt ảnh chết xong -> xác bị xóa khỏi danh sách đơn vị
    EXPECT_TRUE(g.FindUnit(b) == nullptr);
    EXPECT_EQ(ControlGroupSize(g, 1), 2);
    DeselectAll(g);
    EXPECT_EQ(RecallControlGroup(g, 1), 2);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, c));
    EXPECT_EQ(static_cast<int>(g.controlGroups[0].size()), 2); // đã dọn khỏi danh sách
}

TEST(ControlGroups, AGroupWhoseMembersAllDiedCannotBeRecalled) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 1);
    SelectOnly(g, { b });
    U(g, a).TakeDamage(10000);
    EXPECT_EQ(RecallControlGroup(g, 1), 0);
    EXPECT_TRUE(Sel(g, b)); // vùng chọn hiện tại giữ nguyên
}

TEST(ControlGroups, OutOfRangeNumbersAreIgnored) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    for (int n : { -1, 0, kControlGroupCount + 1, 100 }) {
        EXPECT_EQ(SaveControlGroup(g, n), 0);
        EXPECT_EQ(RecallControlGroup(g, n), 0);
        EXPECT_EQ(ControlGroupSize(g, n), 0);
        EXPECT_FALSE(IsControlGroupSelected(g, n));
    }
    EXPECT_TRUE(Sel(g, a));
}

TEST(ControlGroups, IsControlGroupSelectedNeedsAnExactMatch) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b });
    SaveControlGroup(g, 1);
    EXPECT_TRUE(IsControlGroupSelected(g, 1));
    SelectOnly(g, { a });
    EXPECT_FALSE(IsControlGroupSelected(g, 1));       // thiếu
    SelectOnly(g, { a, b, c });
    EXPECT_FALSE(IsControlGroupSelected(g, 1));       // thừa
    EXPECT_FALSE(IsControlGroupSelected(g, 2));       // nhóm rỗng
}

TEST(ControlGroups, RecallCancelsADragInProgress) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 700, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 1);
    BeginSelection(g, 650, 50, false);               // đang kéo quanh b
    UpdateSelection(g, 750, 150);
    EXPECT_TRUE(Sel(g, b));
    RecallControlGroup(g, 1);
    UpdateSelection(g, 760, 160);                    // khung hình sau: khung kéo không được ghi đè vùng chọn vừa gọi
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, b));
    EXPECT_FALSE(g.selection.active);
}

TEST(ControlGroups, ANewMatchClearsAllGroups) {
    GameState g = MakeGame();
    g.map.spawns.push_back({ Center(2, 2), "Soldier" });
    InitializeWorld(g);
    for (auto& u : g.units) u.selected = true;
    SaveControlGroup(g, 1);
    SaveControlGroup(g, 7);
    EXPECT_GT(ControlGroupSize(g, 1), 0);
    InitializeWorld(g);
    for (int n = 1; n <= kControlGroupCount; ++n) {
        EXPECT_EQ(ControlGroupSize(g, n), 0);
        EXPECT_TRUE(g.controlGroups[static_cast<size_t>(n - 1)].empty());
    }
}

// ---- phím Ctrl+số / số ----
TEST(ControlGroupKeys, CtrlNumberSavesAndTellsThePlayer) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    HandleSaveGroupKey(g, 3);
    EXPECT_EQ(ControlGroupSize(g, 3), 2);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(g.notice.find('3') != std::string::npos);
    EXPECT_TRUE(g.notice.find('2') != std::string::npos);
}

TEST(ControlGroupKeys, CtrlNumberWithNothingSelectedComplainsAndKeepsTheGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    HandleSaveGroupKey(g, 1);
    DeselectAll(g);
    g.noticeTimer = 0.0f;
    HandleSaveGroupKey(g, 1);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_EQ(ControlGroupSize(g, 1), 1);
}

TEST(ControlGroupKeys, NumberKeyRecallsTheGroupWhenNoTrainingBuildingIsSelected) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    HandleSaveGroupKey(g, 1);
    SelectOnly(g, { b });
    HandleNumberKey(g, 1);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, b));
    HandleNumberKey(g, 5);   // nhóm rỗng: không làm gì
    EXPECT_TRUE(Sel(g, a));
}

TEST(ControlGroupKeys, NumberKeyNoLongerTrainsItRecallsTheGroupEvenWithATrainingBuildingSelected) {
    GameState g = EconomyGame(500);
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnly(g, { a });
    HandleSaveGroupKey(g, 1);
    SelectOnlyBuilding(g, TownhallId(g));
    const int goldBefore = g.Gold(Team::Player);
    HandleNumberKey(g, 1);                       // trước đây phím 1 huấn luyện Worker; giờ huấn luyện là phím C (xem TrainHotkeys), phím số chỉ gọi nhóm
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
    EXPECT_EQ(g.Gold(Team::Player), goldBefore);
    EXPECT_TRUE(Sel(g, a));                      // gọi nhóm 1
    EXPECT_EQ(SelectedBuildingCount(g), 0);
}

TEST(ControlGroupKeys, NumberKeyRecallsAGroupEvenWithABuildingSelected) {
    GameState g = EconomyGame(500);
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnly(g, { a });
    HandleSaveGroupKey(g, 2);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleNumberKey(g, 2);                       // phím số luôn gọi nhóm
    EXPECT_TRUE(Sel(g, a));
    EXPECT_EQ(SelectedBuildingCount(g), 0);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
}

TEST(ControlGroupKeys, NumberKeyWhilePlacingIsIgnoredItNeitherPicksTheBuildingTypeNorRecallsTheGroup) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    const EntityId a = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    HandleSaveGroupKey(g, 2);
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    HandleNumberKey(g, 2);
    EXPECT_TRUE(g.placement.active);
    EXPECT_EQ(g.placement.buildingType, 0);   // phím số không còn chọn loại công trình (dùng h / a / b)
    EXPECT_TRUE(Sel(g, w));                   // và cũng không gọi nhóm 2
    EXPECT_FALSE(Sel(g, a));
}

// ---- Ctrl+số lưu nhà; phím số gọi nhóm nhà ----
TEST(ControlGroupBuildingKeys, CtrlNumberSavesBuildingsAndSaysSo) {
    GameState g = MakeGame();
    const EntityId h1 = Prebuilt(g, "House", 8, 8).id, h2 = Prebuilt(g, "House", 12, 8).id;
    SelectOnlyBuilding(g, h1);
    HandleSaveGroupKey(g, 2);
    EXPECT_EQ(ControlGroupSize(g, 2), 1);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(g.notice.find("Group 2") != std::string::npos);
    EXPECT_TRUE(g.notice.find("1 building") != std::string::npos);
    EXPECT_TRUE(g.notice.find("buildings") == std::string::npos);   // số ít
    g.FindBuilding(h2)->selected = true;
    HandleSaveGroupKey(g, 3);
    EXPECT_EQ(ControlGroupSize(g, 3), 2);
    EXPECT_TRUE(g.notice.find("2 buildings") != std::string::npos);
}

TEST(ControlGroupBuildingKeys, NothingSelectedComplainsInWordsThatMentionBuildings) {
    GameState g = MakeGame();
    HandleSaveGroupKey(g, 1);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(g.notice.find("buildings") != std::string::npos);
    EXPECT_EQ(ControlGroupSize(g, 1), 0);
}

TEST(ControlGroupBuildingKeys, NumberKeyRecallsABuildingGroupFromAUnitSelection) {
    GameState g = EconomyGame(500);
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleSaveGroupKey(g, 5);
    SelectOnly(g, { a });
    HandleNumberKey(g, 5);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->selected);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
}

TEST(ControlGroupBuildingKeys, PressingTheNumberOfTheGroupJustSavedDoesNotTrain) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleSaveGroupKey(g, 1);        // vừa lưu Townhall thành nhóm 1 và vẫn đang được chọn: bấm số 1 chỉ gọi lại nhóm, không huấn luyện
    const int gold = g.Gold(Team::Player);
    HandleNumberKey(g, 1);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
    EXPECT_EQ(g.Gold(Team::Player), gold);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->selected);
    EXPECT_TRUE(IsControlGroupSelected(g, 1));
}

TEST(ControlGroupBuildingKeys, ARecalledTownhallGroupIsNotTrainedByPressingItsNumberAgain) {
    GameState g = EconomyGame(500);
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleSaveGroupKey(g, 1);
    SelectOnly(g, { a });
    HandleNumberKey(g, 1);           // gọi nhóm: chọn Townhall
    HandleNumberKey(g, 1);           // bấm lần nữa (thói quen bấm đúp số): vẫn chỉ là gọi nhóm, không tốn vàng
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->selected);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
    EXPECT_EQ(g.Gold(Team::Player), 500);
}

TEST(ControlGroupBuildingKeys, TheTrainButtonStillTrainsWhenTheTownhallIsGroupOne) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleSaveGroupKey(g, 1);
    ASSERT_TRUE(ClickHud(g, HudAction::Train, 0));   // nút Train vẫn huấn luyện dù Townhall đang là nhóm 1
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
    EXPECT_LT(g.Gold(Team::Player), 500);
}

TEST(ControlGroupBuildingKeys, TheTrainKeyWorksWhateverGroupTheTownhallIsIn) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    HandleSaveGroupKey(g, 3);
    HandleNumberKey(g, 1);           // nhóm 1 trống: không làm gì, và số không huấn luyện
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
    EXPECT_TRUE(HandleTrainHotkey(g, 'c'));
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
    HandleNumberKey(g, 3);           // phím 3 (đúng nhóm đang chọn) chỉ gọi lại nhóm
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
}

TEST(ControlGroupBuildingKeys, ABuildingGroupDoesNotBlockTheTrainKeyAndTheNumberStillRecallsIt) {
    GameState g = EconomyGame(500);
    const EntityId barracks = Prebuilt(g, "Barracks", 8, 14).id;
    DeselectAll(g);
    g.FindBuilding(TownhallId(g))->selected = true;
    g.FindBuilding(barracks)->selected = true;
    HandleSaveGroupKey(g, 1);                        // nhóm 1 = Townhall + Barracks
    SelectOnlyBuilding(g, TownhallId(g));
    EXPECT_TRUE(HandleTrainHotkey(g, 'c'));
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
    HandleNumberKey(g, 1);                           // gọi nhóm 1: chọn cả Townhall và Barracks
    EXPECT_EQ(SelectedBuildingCount(g), 2);
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);   // và không huấn luyện thêm
}

// ===========================================================================
// Phím chữ n / e / b chọn loại công trình khi đang đặt nhà
// ===========================================================================
TEST(BuildingHotkeys, HotkeysMapToTheFirstThreeTypesInOrder) {
    GameState g = MakeGame(500);
    ASSERT_GE(g.buildingTypes.Count(), 3);
    EXPECT_EQ(BuildingHotkeyLabel(0), 'N');
    EXPECT_EQ(BuildingHotkeyLabel(1), 'E');
    EXPECT_EQ(BuildingHotkeyLabel(2), 'B');
    EXPECT_EQ(BuildingHotkeyLabel(3), 0);    // không có phím thứ tư
    EXPECT_EQ(BuildingHotkeyLabel(-1), 0);
}

TEST(BuildingHotkeys, NEAndBChooseTheTypeWhilePlacing) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));

    EXPECT_FALSE(HandleBuildingHotkey(g, 'a'));   // A không còn chọn House
    EXPECT_EQ(g.placement.buildingType, 0);
    EXPECT_TRUE(HandleBuildingHotkey(g, 'e'));
    EXPECT_EQ(g.placement.buildingType, 1);
    EXPECT_TRUE(HandleBuildingHotkey(g, 'b'));
    EXPECT_EQ(g.placement.buildingType, 2);
    EXPECT_TRUE(HandleBuildingHotkey(g, 'n'));
    EXPECT_EQ(g.placement.buildingType, 0);
    EXPECT_TRUE(g.placement.active);          // chọn loại không làm thoát chế độ đặt nhà (kể cả B)
}

TEST(BuildingHotkeys, UpperCaseWorksToo) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    EXPECT_TRUE(HandleBuildingHotkey(g, 'B'));
    EXPECT_EQ(g.placement.buildingType, 2);
    EXPECT_TRUE(HandleBuildingHotkey(g, 'E'));
    EXPECT_EQ(g.placement.buildingType, 1);
}

TEST(BuildingHotkeys, OtherKeysAreNotConsumedAndChangeNothing) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 1));
    EXPECT_FALSE(HandleBuildingHotkey(g, 's'));
    EXPECT_FALSE(HandleBuildingHotkey(g, 'x'));
    EXPECT_FALSE(HandleBuildingHotkey(g, '1'));   // số không còn là phím chọn công trình
    EXPECT_FALSE(HandleBuildingHotkey(g, '2'));
    EXPECT_EQ(g.placement.buildingType, 1);
}

TEST(BuildingHotkeys, IgnoredWhenNotPlacingSoDAndAStillMeanHoldAndAttackMove) {
    GameState g = MakeGame(500);
    const EntityId a = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    EXPECT_FALSE(HandleBuildingHotkey(g, 'n'));   // main.cpp sẽ để phím d rơi xuống HandleHoldKey
    EXPECT_FALSE(HandleBuildingHotkey(g, 'e'));
    EXPECT_FALSE(HandleBuildingHotkey(g, 'b'));
    EXPECT_FALSE(g.placement.active);
    HandleHoldKey(g);
    EXPECT_TRUE(U(g, a).IsHolding());
    HandleAttackMoveKey(g);
    EXPECT_TRUE(g.attackMoveArmed);
}

TEST(BuildingHotkeys, ChooseBuildingTypeValidatesItsArgument) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ChooseBuildingType(g, 2);                     // chưa đặt nhà: bỏ qua
    EXPECT_FALSE(g.placement.active);
    ASSERT_TRUE(BeginPlacement(g, 0));
    ChooseBuildingType(g, 99);                    // không có loại này: giữ nguyên
    EXPECT_EQ(g.placement.buildingType, 0);
    ChooseBuildingType(g, -1);
    EXPECT_EQ(g.placement.buildingType, 0);
    ChooseBuildingType(g, 2);
    EXPECT_EQ(g.placement.buildingType, 2);
}

TEST(BuildingHotkeys, ChosenTypeIsTheOneThatGetsPlaced) {
    GameState g = MakeGame(1000);
    const EntityId w = SpawnAt(g, 300, 300, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    ASSERT_TRUE(HandleBuildingHotkey(g, 'b'));    // Barracks
    UpdatePlacement(g, 640.0f, 512.0f);
    ASSERT_TRUE(ConfirmPlacement(g));
    ASSERT_EQ(g.buildings.size(), 1u);
    EXPECT_EQ(g.buildings.back().typeId, BuildIdx(g, "Barracks"));
}

// ===========================================================================
// Camera chừa chỗ cho HUD
// ===========================================================================
TEST(HudCamera, BottomInsetLetsTheCameraScrollPastTheBottomEdge) {
    Camera cam(0, 0);
    cam.ClampCamera(0, 99999, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, 1088 - 720, 0.01);          // mặc định như cũ
    cam.bottomInset = kHudPanelHeight;
    cam.ClampCamera(0, 99999, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, 1088 - 720 + kHudPanelHeight, 0.01);
    cam.ClampCamera(-50, -50, 1280, 720, 2048, 1088);   // biên trên và trái không đổi
    EXPECT_NEAR(cam.x, 0.0f, 0.01);
    EXPECT_NEAR(cam.y, 0.0f, 0.01);
}

TEST(HudCamera, AMapSmallerThanTheWindowStillClampsToZero) {
    Camera cam(0, 0);
    cam.bottomInset = kHudPanelHeight;
    cam.ClampCamera(500, 500, 1280, 720, 800, 500);
    EXPECT_NEAR(cam.x, 0.0f, 0.01);
    EXPECT_NEAR(cam.y, 0.0f, 0.01);
}

TEST(HudCamera, UpdateGameFrameReservesTheHudStrip) {
    GameState g = MakeGame();
    Input in;
    static bool keys[512] = {};
    in.keys = keys;
    UpdateGameFrame(g, in, 0.016f, kW, kH);
    EXPECT_NEAR(g.camera.bottomInset, kHudPanelHeight, 0.01);
}

TEST(HudCamera, FocusCentersInTheVisiblePartAboveTheHud) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    const EntityId a = SpawnAt(g, 700, 600);
    SelectOnly(g, { a });
    FocusCameraOnSelection(g, kW, kH);
    EXPECT_NEAR(g.camera.x, 700.0f - kW * 0.5f > 0 ? 700.0f - kW * 0.5f : 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 600.0f - (kH - kHudPanelHeight) * 0.5f, 0.01);
}

// ===========================================================================
// Camera: nhóm điều khiển rồi Space, phím H về nhà chính
// ===========================================================================
namespace {
    // Ván có bản đồ lớn (60 x 40 ô = 3840 x 2560 px) để camera có chỗ nhảy; camera chừa đáy cho HUD như lúc chơi thật.
    GameState BigViewGame(int gold = 0) {
        GameState g = MakeGame(gold);
        g.map = MakeOpenMap(40, 60);
        g.camera.bottomInset = kHudPanelHeight;
        return g;
    }

    // Một khung hình của UpdateGameFrame với phím Space giữ / thả (không phím nào khác; chuột ở giữa cửa sổ nên không cuộn mép; không chạy tick nào).
    void StepFrame(GameState& g, bool space, int w = kW, int h = kH) {
        static bool keys[512] = {};
        keys[SDL_SCANCODE_SPACE] = space;
        Input in;
        in.keys = keys;
        in.mouseX = static_cast<float>(w) * 0.5f;
        in.mouseY = static_cast<float>(h) * 0.5f;
        UpdateGameFrame(g, in, 0.0f, w, h);
    }

    // Camera mong đợi khi căn giữa điểm (x, y) trong phần cửa sổ nhìn thấy được: dưới header (camera.topInset; 0 nếu chưa qua UpdateGameFrame)
    // và trên bảng HUD ở đáy, kẹp trong bản đồ (camera được cuộn lên trên đỉnh bản đồ tối đa topInset để hàng ô đầu nằm dưới header).
    void ExpectCameraCenteredOn(const GameState& g, float x, float y, int w = kW, int h = kH) {
        const float top = g.camera.topInset;
        const float visibleH = static_cast<float>(h) - kHudPanelHeight;     // đáy vùng nhìn thấy, tính từ đỉnh cửa sổ
        const float wantX = std::clamp(x - static_cast<float>(w) * 0.5f, 0.0f, std::max(0.0f, g.map.WorldW() - static_cast<float>(w)));
        const float wantY = std::clamp(y - (top + visibleH) * 0.5f, -top, std::max(-top, g.map.WorldH() - visibleH));
        EXPECT_NEAR(g.camera.x, wantX, 0.01);
        EXPECT_NEAR(g.camera.y, wantY, 0.01);
    }
}

// ---- Số rồi Space: camera nhảy tới thành viên đầu nhóm ----
TEST(ControlGroupFocus, NumberThenSpaceJumpsToTheFirstUnitOfTheGroup) {
    GameState g = BigViewGame();
    const EntityId first = SpawnAt(g, 3000, 2000);    // id nhỏ nhất = thành viên đầu nhóm, ở rất xa
    const EntityId b = SpawnAt(g, 200, 300), c = SpawnAt(g, 400, 300);
    SelectOnly(g, { first, b, c });
    HandleSaveGroupKey(g, 1);                          // Ctrl+1
    DeselectAll(g);
    g.camera.x = 0.0f;
    g.camera.y = 0.0f;
    HandleNumberKey(g, 1);                             // phím 1
    EXPECT_EQ(SelectedUnitCount(g), 3);
    StepFrame(g, false);
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);               // chưa ấn Space: camera đứng yên
    EXPECT_NEAR(g.camera.y, 0.0f, 0.01);
    StepFrame(g, true);                                // Space
    ExpectCameraCenteredOn(g, 3000, 2000);
}

TEST(ControlGroupFocus, TheFirstMemberIsTheLowestIdWhateverTheOrderOfSelecting) {
    GameState g = BigViewGame();
    const EntityId a = SpawnAt(g, 200, 300);
    const EntityId b = SpawnAt(g, 2500, 1800);
    const EntityId c = SpawnAt(g, 3300, 400);
    SelectOnly(g, { c, a, b });                        // thứ tự chọn không quan trọng
    HandleSaveGroupKey(g, 6);
    SelectOnly(g, { c });                              // vùng chọn lúc này chỉ có c
    g.camera.x = 1500.0f;
    g.camera.y = 900.0f;
    HandleNumberKey(g, 6);
    StepFrame(g, true);
    ExpectCameraCenteredOn(g, 200, 300);               // a: id nhỏ nhất
}

TEST(ControlGroupFocus, WhenTheFirstMemberDiesTheNextOneBecomesFirst) {
    GameState g = BigViewGame();
    const EntityId first = SpawnAt(g, 3000, 2000);
    const EntityId second = SpawnAt(g, 2000, 1500);
    const EntityId third = SpawnAt(g, 200, 300);
    SelectOnly(g, { first, second, third });
    HandleSaveGroupKey(g, 1);
    U(g, first).TakeDamage(10000);
    DeselectAll(g);
    g.camera.x = 0.0f;
    g.camera.y = 0.0f;
    HandleNumberKey(g, 1);
    EXPECT_EQ(SelectedUnitCount(g), 2);
    StepFrame(g, true);
    ExpectCameraCenteredOn(g, 2000, 1500);
}

TEST(ControlGroupFocus, EachGroupJumpsToItsOwnFirstUnit) {
    GameState g = BigViewGame();
    const EntityId east = SpawnAt(g, 3500, 300);
    const EntityId south = SpawnAt(g, 300, 2300);
    SelectOnly(g, { east });
    HandleSaveGroupKey(g, 1);
    SelectOnly(g, { south });
    HandleSaveGroupKey(g, 2);
    HandleNumberKey(g, 1);
    StepFrame(g, true);
    ExpectCameraCenteredOn(g, 3500, 300);
    HandleNumberKey(g, 2);
    StepFrame(g, true);
    ExpectCameraCenteredOn(g, 300, 2300);
}

TEST(ControlGroupFocus, SpaceJumpsToTheFirstBuildingOfABuildingGroup) {
    GameState g = BigViewGame(500);
    const EntityId barracks = Prebuilt(g, "Barracks", 5, 5).id;     // id nhỏ hơn: đầu nhóm. Tâm (416, 384)
    const EntityId town = Prebuilt(g, "Townhall", 20, 30).id;       // tâm (2016, 1376)
    DeselectAll(g);
    g.FindBuilding(barracks)->selected = true;
    g.FindBuilding(town)->selected = true;
    HandleSaveGroupKey(g, 2);
    DeselectAll(g);
    g.camera.x = 2000.0f;
    g.camera.y = 1500.0f;
    HandleNumberKey(g, 2);
    EXPECT_EQ(SelectedBuildingCount(g), 2);
    StepFrame(g, true);
    ExpectCameraCenteredOn(g, 416, 384);
}

TEST(ControlGroupFocus, TheWholeFlowForATownhallSavedAsGroupOne) {
    GameState g = BigViewGame(500);
    const EntityId town = Prebuilt(g, "Townhall", 20, 30).id;
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnlyBuilding(g, town);
    HandleSaveGroupKey(g, 1);                          // Ctrl+1 trên Townhall
    SelectOnly(g, { a });
    g.camera.x = 0.0f;
    g.camera.y = 0.0f;
    HandleNumberKey(g, 1);                             // gọi nhóm: chọn Townhall
    HandleNumberKey(g, 1);                             // bấm số thêm lần nữa không huấn luyện (tốn vàng)
    StepFrame(g, true);                                // Space
    ExpectCameraCenteredOn(g, 2016, 1376);
    EXPECT_TRUE(g.FindBuilding(town)->selected);
    EXPECT_TRUE(g.FindBuilding(town)->queue.empty());
    EXPECT_EQ(g.Gold(Team::Player), 500);
}

// ---- Nhà chính ----
TEST(MainBase, NoDropoffMeansNoMainBase) {
    GameState g = BigViewGame();
    EXPECT_TRUE(FindMainBase(g) == nullptr);
    SpawnAt(g, 100, 100);
    Prebuilt(g, "House", 8, 8);
    Prebuilt(g, "Barracks", 12, 8);                    // trại lính huấn luyện được nhưng không phải kho
    EXPECT_TRUE(FindMainBase(g) == nullptr);
}

TEST(MainBase, TheTownhallBeatsOtherBuildingsEvenWhenBuiltLater) {
    GameState g = BigViewGame();
    Prebuilt(g, "House", 8, 8);
    Prebuilt(g, "Barracks", 12, 8);
    const EntityId town = Prebuilt(g, "Townhall", 20, 30).id;
    const Building* base = FindMainBase(g);
    ASSERT_TRUE(base != nullptr);
    EXPECT_EQ(base->id, town);
}

TEST(MainBase, TheEarliestTownhallWins) {
    GameState g = BigViewGame();
    const EntityId first = Prebuilt(g, "Townhall", 4, 4).id;
    Prebuilt(g, "Townhall", 20, 30);
    ASSERT_TRUE(FindMainBase(g) != nullptr);
    EXPECT_EQ(FindMainBase(g)->id, first);
}

TEST(MainBase, ACompleteBaseBeatsAFoundationAndAFoundationBeatsNothing) {
    GameState g = BigViewGame(1000);
    const EntityId foundation = Foundation(g, "Townhall", 4, 4).id;   // id nhỏ hơn nhưng chưa xây xong
    ASSERT_TRUE(FindMainBase(g) != nullptr);
    EXPECT_EQ(FindMainBase(g)->id, foundation);                       // chưa có gì tốt hơn
    const EntityId done = Prebuilt(g, "Townhall", 20, 30).id;
    EXPECT_EQ(FindMainBase(g)->id, done);
}

TEST(MainBase, EnemyBuildingsAreIgnored) {
    GameState g = BigViewGame();
    const EntityId theirs = Prebuilt(g, "Townhall", 4, 4, Team::Enemy).id;
    EXPECT_TRUE(FindMainBase(g) == nullptr);
    const EntityId mine = Prebuilt(g, "Townhall", 20, 30).id;
    ASSERT_TRUE(FindMainBase(g) != nullptr);
    EXPECT_EQ(FindMainBase(g)->id, mine);
    EXPECT_NE(mine, theirs);
}

TEST(MainBase, ADestroyedTownhallIsNoLongerTheBase) {
    GameState g = BigViewGame();
    const EntityId first = Prebuilt(g, "Townhall", 4, 4).id;
    const EntityId second = Prebuilt(g, "Townhall", 20, 30).id;
    ASSERT_TRUE(DestroyBuilding(g, first));
    ASSERT_TRUE(FindMainBase(g) != nullptr);
    EXPECT_EQ(FindMainBase(g)->id, second);
    ASSERT_TRUE(DestroyBuilding(g, second));
    EXPECT_TRUE(FindMainBase(g) == nullptr);
}

// ---- Phím H ----
TEST(HomeKey, TheCameraCentersOnTheMainBase) {
    GameState g = BigViewGame();
    Prebuilt(g, "Townhall", 20, 30);                   // tâm (31.5 * 64, 21.5 * 64) = (2016, 1376)
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    ExpectCameraCenteredOn(g, 2016, 1376);
    EXPECT_EQ(g.noticeTimer, 0.0f);                    // thành công thì không có thông báo
}

TEST(HomeKey, TheCameraJumpsBackFromFarAwayAndHonoursTheHudStrip) {
    GameState g = BigViewGame();
    Prebuilt(g, "Townhall", 20, 30);
    g.camera.x = 10.0f;
    g.camera.y = 10.0f;
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    // Giữa phần nhìn thấy được, tức cao 720 - 132 chứ không phải 720.
    EXPECT_NEAR(g.camera.y, 1376.0f - (static_cast<float>(kH) - kHudPanelHeight) * 0.5f, 0.01);
    ExpectCameraCenteredOn(g, 2016, 1376);
}

TEST(HomeKey, NearTheMapCornerTheCameraIsClamped) {
    GameState g = BigViewGame();
    Prebuilt(g, "Townhall", 2, 2);                     // tâm (224, 224)
    g.camera.x = 2000.0f;
    g.camera.y = 1500.0f;
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 0.0f, 0.01);
}

TEST(HomeKey, WorksInATinyWindow) {
    GameState g = BigViewGame();
    Prebuilt(g, "Townhall", 20, 30);
    EXPECT_TRUE(HandleHomeKey(g, 320, 200));
    ExpectCameraCenteredOn(g, 2016, 1376, 320, 200);
}

TEST(HomeKey, OnlyTheCameraMovesSelectionAndModesStay) {
    GameState g = BigViewGame(500);
    Prebuilt(g, "Townhall", 20, 30);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    const EntityId s = SpawnAt(g, 300, 100);
    SelectOnly(g, { w, s });
    g.attackMoveArmed = true;
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    EXPECT_TRUE(Sel(g, w) && Sel(g, s));
    EXPECT_TRUE(g.attackMoveArmed);                    // chế độ Attack-move không bị hủy
    g.attackMoveArmed = false;
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 1));
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));             // đang đặt nhà vẫn về nhà được (để đặt nhà gần căn cứ)
    EXPECT_TRUE(g.placement.active);
    EXPECT_EQ(g.placement.buildingType, 1);
    EXPECT_TRUE(Sel(g, w));
}

TEST(HomeKey, WithoutAMainBaseTheCameraStaysAndThePlayerIsTold) {
    GameState g = BigViewGame();
    SpawnAt(g, 100, 100);
    Prebuilt(g, "House", 8, 8);
    g.camera.x = 300.0f;
    g.camera.y = 200.0f;
    EXPECT_FALSE(HandleHomeKey(g, kW, kH));
    EXPECT_NEAR(g.camera.x, 300.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 200.0f, 0.01);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(g.notice.find("main base") != std::string::npos);
}

TEST(HomeKey, AfterTheMainBaseIsLostItSaysSo) {
    GameState g = BigViewGame();
    const EntityId town = Prebuilt(g, "Townhall", 20, 30).id;
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    ASSERT_TRUE(DestroyBuilding(g, town));
    g.camera.x = 5.0f;
    EXPECT_FALSE(HandleHomeKey(g, kW, kH));
    EXPECT_NEAR(g.camera.x, 5.0f, 0.01);
}

TEST(HomeKey, AFoundationOfANewTownhallCountsWhenThereIsNothingElse) {
    GameState g = BigViewGame(1000);
    Foundation(g, "Townhall", 20, 30);
    EXPECT_TRUE(HandleHomeKey(g, kW, kH));
    ExpectCameraCenteredOn(g, 2016, 1376);
}

// ---- Bảng phím ----
TEST(Hotkeys, NormalModeKeysAreAllDistinct) {
    // S Stop, A Attack-move, B Build, R chơi lại, F bật/tắt sương mù (debug), E (chọn House khi đang đặt nhà); cộng Hold, Home và C (huấn luyện thợ).
    // A và B còn là phím huấn luyện lính bắn xa / đánh gần, nhưng chỉ khi đang chọn công trình huấn luyện được (xem TrainHotkeys): lúc đó không có lính nào được chọn để Attack-move / Build.
    std::set<char> keys = { 's', 'a', 'b', 'r', 'f', 'e' };
    keys.insert(kHoldHotkey);
    keys.insert(kHomeHotkey);
    keys.insert(kTrainWorkerHotkey);
    EXPECT_EQ(static_cast<int>(keys.size()), 9);
    EXPECT_EQ(kBuildingHotkeys[1], 'e');   // House
    EXPECT_EQ(kTrainMeleeHotkey, 'b');
    EXPECT_EQ(kTrainRangedHotkey, 'a');
    EXPECT_EQ(kTrainWorkerHotkey, 'c');
    EXPECT_EQ(kHomeHotkey, 'h');
    EXPECT_EQ(kHoldHotkey, 'd');
}

TEST(Hotkeys, HomeAndHoldAreNotPlacementHotkeysSoTheyKeepWorkingWhilePlacing) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    EXPECT_FALSE(HandleBuildingHotkey(g, kHomeHotkey));
    EXPECT_FALSE(HandleBuildingHotkey(g, kHoldHotkey));
    EXPECT_EQ(g.placement.buildingType, 0);
    HandleHoldKey(g);                                  // đang đặt nhà: Hold bị bỏ qua như trước
    EXPECT_FALSE(U(g, w).IsHolding());
}

TEST(Hotkeys, TheLabelsOnTheHudShowTheRealKeys) {
    GameState g = MakeGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const HudButton* hold = FindButton(L, HudAction::Hold);
    const HudButton* attack = FindButton(L, HudAction::AttackMove);
    const HudButton* stop = FindButton(L, HudAction::Stop);
    ASSERT_TRUE(hold != nullptr && attack != nullptr && stop != nullptr);
    EXPECT_EQ(hold->sub, std::string("[D]"));
    EXPECT_EQ(attack->sub, std::string("[A]"));
    EXPECT_EQ(stop->sub, std::string("[S]"));
    EXPECT_EQ(HotkeyLabel('d'), 'D');
    EXPECT_EQ(HotkeyLabel('D'), 'D');
    EXPECT_EQ(HotkeyLabel('7'), '7');
}

TEST(Hotkeys, HoldStillWorksThroughItsHandlerAndItsButton) {
    GameState g = MakeGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    HandleHoldKey(g);
    EXPECT_TRUE(U(g, s).IsHolding());
    U(g, s).OrderStop();
    ASSERT_TRUE(ClickHud(g, HudAction::Hold));
    EXPECT_TRUE(U(g, s).IsHolding());
}

// ---- Bảng điều khiển hiện nhóm công trình ----
TEST(HudGroups, ABuildingGroupHasAButtonThatRecallsIt) {
    GameState g = EconomyGame();
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnlyBuilding(g, TownhallId(g));
    SaveControlGroup(g, 1);
    const HudLayout before = BuildHudLayout(g, kW, kH);
    const HudButton* b = FindButton(before, HudAction::RecallGroup, 1);
    ASSERT_TRUE(b != nullptr);
    EXPECT_EQ(b->label, std::string("1:1"));
    EXPECT_TRUE(b->active);                            // vùng chọn đúng là nhóm 1
    SelectOnly(g, { a });
    const HudLayout after = BuildHudLayout(g, kW, kH);
    ASSERT_TRUE(FindButton(after, HudAction::RecallGroup, 1) != nullptr);
    EXPECT_FALSE(FindButton(after, HudAction::RecallGroup, 1)->active);
    EXPECT_TRUE(ClickHud(g, HudAction::RecallGroup, 1));
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->selected);
    EXPECT_FALSE(Sel(g, a));
    EXPECT_GT(CountButtons(BuildHudLayout(g, kW, kH), HudAction::Train), 0);   // thẻ lệnh đổi sang của công trình
}

// ===========================================================================
// HUD: bố cục
// ===========================================================================
TEST(HudLayout, PanelSitsAtTheBottomAndFillsTheWidth) {
    GameState g = MakeGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_NEAR(L.panel.y + L.panel.h, static_cast<float>(kH), 0.01);
    EXPECT_NEAR(L.panel.h, kHudPanelHeight, 0.01);
    EXPECT_NEAR(L.panel.w, static_cast<float>(kW), 0.01);
    EXPECT_TRUE(InsideRect(L.panel, L.info));
    EXPECT_TRUE(InsideRect(L.panel, L.card));
    EXPECT_FALSE(Overlaps(L.info, L.card));
}

TEST(HudLayout, NothingSelectedMeansNoButtons) {
    GameState g = MakeGame();
    SpawnAt(g, 100, 100);
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(L.buttons.empty());
}

TEST(HudLayout, ASoldierGetsAttackStopHoldButNoBuild) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(FindButton(L, HudAction::AttackMove) != nullptr);
    EXPECT_TRUE(FindButton(L, HudAction::Stop) != nullptr);
    EXPECT_TRUE(FindButton(L, HudAction::Hold) != nullptr);
    EXPECT_TRUE(FindButton(L, HudAction::Build) == nullptr);
    EXPECT_TRUE(FindButton(L, HudAction::Train) == nullptr);
}

TEST(HudLayout, AWorkerAlsoGetsBuild) {
    GameState g = MakeGame();
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    const EntityId s = SpawnAt(g, 300, 100);
    SelectOnly(g, { s });
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Build) == nullptr);
    SelectOnly(g, { w, s });
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Build) != nullptr);
}

TEST(HudLayout, ButtonStatesFollowTheGame) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::AttackMove)->active);
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Hold)->active);
    HandleAttackMoveKey(g);
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::AttackMove)->active);
    HandleHoldKey(g);   // thoát chế độ Attack-move, cả hai đều Hold
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::AttackMove)->active);
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Hold)->active);
    U(g, b).OrderStop();   // chỉ còn một lính Hold: nút Hold không còn sáng
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Hold)->active);
}

TEST(HudLayout, TownhallOffersWorkerTrainingAndCancelOnlyWithAQueue) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    HudLayout L = BuildHudLayout(g, kW, kH);
    const HudButton* train = FindButton(L, HudAction::Train, 0);
    ASSERT_TRUE(train != nullptr);
    EXPECT_EQ(train->label, std::string("Worker [C]"));
    EXPECT_EQ(train->sub, std::string("3g 30f"));
    EXPECT_TRUE(train->enabled);
    EXPECT_EQ(CountButtons(L, HudAction::Train), 1);
    EXPECT_TRUE(FindButton(L, HudAction::CancelOrder) == nullptr);
    EXPECT_EQ(CountButtons(L, HudAction::CancelQueued), 0);

    EnqueueUnit(g, TownhallId(g), UnitIdx(g, "Worker"));
    EnqueueUnit(g, TownhallId(g), UnitIdx(g, "Worker"));
    L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(FindButton(L, HudAction::CancelOrder) != nullptr);
    EXPECT_EQ(CountButtons(L, HudAction::CancelQueued), 2);
    EXPECT_EQ(FindButton(L, HudAction::CancelQueued, 1)->id, TownhallId(g));
}

TEST(HudLayout, BarracksTrainsSoldiers) {
    GameState g = EconomyGame(500);
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    SelectOnlyBuilding(g, bar);
    const HudLayout L = BuildHudLayout(g, kW, kH);
    ASSERT_TRUE(FindButton(L, HudAction::Train, 0) != nullptr);
    EXPECT_EQ(FindButton(L, HudAction::Train, 0)->label, std::string("Soldier [B]"));
    EXPECT_EQ(FindButton(L, HudAction::Train, 0)->sub, std::string("3g 30f 30w"));
}

TEST(HudLayout, AFoundationOffersCancelAndNoTraining) {
    GameState g = MakeGame(500);
    const EntityId f = Foundation(g, "Barracks", 4, 4).id;
    SelectOnlyBuilding(g, f);
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(FindButton(L, HudAction::CancelOrder) != nullptr);
    EXPECT_EQ(CountButtons(L, HudAction::Train), 0);
    EXPECT_EQ(CountButtons(L, HudAction::CancelQueued), 0);
}

TEST(HudLayout, PlacementModeListsEveryBuildingTypeAndACancelButton) {
    GameState g = MakeGame(100);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 1));
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_EQ(CountButtons(L, HudAction::ChooseBuilding), g.buildingTypes.Count());
    EXPECT_TRUE(FindButton(L, HudAction::CancelPlacement) != nullptr);
    EXPECT_EQ(CountButtons(L, HudAction::AttackMove), 0);   // đang đặt nhà: không có nút lệnh lính
    for (int i = 0; i < g.buildingTypes.Count(); ++i) {
        const HudButton* b = FindButton(L, HudAction::ChooseBuilding, i);
        ASSERT_TRUE(b != nullptr);
        EXPECT_EQ(b->active, i == 1);
        EXPECT_EQ(b->enabled, g.buildingTypes.Get(i).cost <= 100);   // vàng 100: nhà 80g mua được, 150g / 200g thì không
    }
}

TEST(HudLayout, PlacementButtonsShowTheLetterHotkeysNotNumbers) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const char* const expected[] = { "[N]", "[E]", "[B]" };
    for (int i = 0; i < 3; ++i) {
        const HudButton* b = FindButton(L, HudAction::ChooseBuilding, i);
        ASSERT_TRUE(b != nullptr);
        EXPECT_NE(b->sub.find(expected[i]), std::string::npos) << "button " << i << " sub=" << b->sub;
        EXPECT_EQ(b->sub.find('['), b->sub.rfind('[')) << "chỉ một nhãn phím trên nút " << i;
        for (char digit = '0'; digit <= '9'; ++digit) {
            const std::string bracketed = std::string("[") + digit + "]";
            EXPECT_EQ(b->sub.find(bracketed), std::string::npos) << "button " << i << " vẫn ghi phím số: " << b->sub;
        }
    }
}

TEST(HudLayout, TrainButtonIsDimWhenTheTrainIsImpossible) {
    GameState g = EconomyGame(2);
    SelectOnlyBuilding(g, TownhallId(g));
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Train, 0)->enabled);   // thiếu vàng
    g.Gold(Team::Player) = 1000;
    g.Food(Team::Player) = 29;
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Train, 0)->enabled);   // thiếu thức ăn
    g.Food(Team::Player) = 1000;
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Train, 0)->enabled);
    for (int i = 0; i < kMaxQueueLength; ++i) EnqueueUnit(g, TownhallId(g), UnitIdx(g, "Worker"));
    // Slot quân của Townhall là 10: tới đây có thể đã hết slot hoặc hết chỗ hàng đợi; cả hai đều phải làm nút mờ.
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Train, 0)->enabled);
}

TEST(HudLayout, TrainButtonIsDimWhenSupplyIsFull) {
    GameState g = EconomyGame(1000);
    for (int i = 0; i < 10; ++i) SpawnAt(g, 100.0f + 60.0f * static_cast<float>(i), 800, Team::Player, "Worker"); // đúng 10/10 slot
    SelectOnlyBuilding(g, TownhallId(g));
    EXPECT_EQ(SupplyUsed(g, Team::Player), SupplyCap(g, Team::Player));
    EXPECT_FALSE(FindButton(BuildHudLayout(g, kW, kH), HudAction::Train, 0)->enabled);
}

TEST(HudLayout, GroupButtonsAppearOnlyForNonEmptyGroups) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    EXPECT_FALSE(BuildHudLayout(g, kW, kH).hasGroupBar);
    SelectOnly(g, { a, b });
    SaveControlGroup(g, 2);
    SelectOnly(g, { a });
    SaveControlGroup(g, 5);
    HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(L.hasGroupBar);
    EXPECT_EQ(CountButtons(L, HudAction::RecallGroup), 2);
    const HudButton* g2 = FindButton(L, HudAction::RecallGroup, 2);
    const HudButton* g5 = FindButton(L, HudAction::RecallGroup, 5);
    ASSERT_TRUE(g2 != nullptr);
    ASSERT_TRUE(g5 != nullptr);
    EXPECT_EQ(g2->label, std::string("2:2"));
    EXPECT_EQ(g5->label, std::string("5:1"));
    EXPECT_FALSE(g2->active);
    EXPECT_TRUE(g5->active);                         // vùng chọn hiện tại đúng là nhóm 5
    EXPECT_TRUE(g2->rect.y + g2->rect.h <= L.panel.y); // thanh nhóm nằm ngay trên bảng đáy
    EXPECT_FALSE(Overlaps(g2->rect, g5->rect));
}

TEST(HudLayout, ManyUnitsFillTheGridAndReportTheRest) {
    GameState g = MakeGame();
    std::vector<EntityId> ids;
    for (int i = 0; i < 120; ++i) ids.push_back(SpawnAt(g, 50.0f + 10.0f * static_cast<float>(i % 100), 50.0f + 10.0f * static_cast<float>(i / 100)));
    for (EntityId id : ids) U(g, id).selected = true;
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const int icons = CountButtons(L, HudAction::SelectUnit);
    EXPECT_GT(icons, 0);
    EXPECT_EQ(icons + L.hiddenUnits, 120);
    EXPECT_GT(L.hiddenUnits, 0);
    std::set<EntityId> seen;
    for (const auto& b : L.buttons) {
        if (b.action != HudAction::SelectUnit) continue;
        EXPECT_TRUE(InsideRect(L.info, b.rect));
        EXPECT_TRUE(seen.insert(b.id).second);       // mỗi lính một ô
    }
}

TEST(HudLayout, FewUnitsShowAllOfThemAndNothingHidden) {
    GameState g = MakeGame();
    for (int i = 0; i < 7; ++i) U(g, SpawnAt(g, 100.0f + 100.0f * static_cast<float>(i), 100)).selected = true;
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_EQ(CountButtons(L, HudAction::SelectUnit), 7);
    EXPECT_EQ(L.hiddenUnits, 0);
}

TEST(HudLayout, ASingleUnitHasNoIconGrid) {
    GameState g = MakeGame();
    U(g, SpawnAt(g, 100, 100)).selected = true;
    EXPECT_EQ(CountButtons(BuildHudLayout(g, kW, kH), HudAction::SelectUnit), 0);
}

TEST(HudLayout, EveryButtonStaysInsideTheWindowAndNothingOverlaps) {
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 } }) {
        GameState g = EconomyGame(1000);
        const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
        std::vector<EntityId> units;
        for (int i = 0; i < 30; ++i) units.push_back(SpawnAt(g, 50.0f + 30.0f * static_cast<float>(i), 800, Team::Player, i % 4 == 0 ? "Worker" : "Soldier"));
        for (int variant = 0; variant < 5; ++variant) {
            DeselectAll(g);
            g.placement.active = false;
            if (variant == 0) for (EntityId id : units) U(g, id).selected = true;
            if (variant == 1) { U(g, units[0]).selected = true; SaveControlGroup(g, 1); SaveControlGroup(g, 9); }
            if (variant == 2) { g.FindBuilding(bar)->selected = true; for (int i = 0; i < 3; ++i) EnqueueUnit(g, bar, UnitIdx(g, "Soldier")); }
            if (variant == 3) { g.FindBuilding(TownhallId(g))->selected = true; for (int i = 0; i < 5; ++i) EnqueueUnit(g, TownhallId(g), UnitIdx(g, "Worker")); }
            if (variant == 4) { U(g, units[0]).selected = true; BeginPlacement(g, 0); }
            const HudLayout L = BuildHudLayout(g, sz.w, sz.h);
            const SDL_FRect window = { 0.0f, 0.0f, static_cast<float>(sz.w), static_cast<float>(sz.h) };
            EXPECT_TRUE(InsideRect(window, L.panel));
            EXPECT_TRUE(InsideRect(L.panel, L.info));
            EXPECT_TRUE(InsideRect(L.panel, L.card));
            for (size_t i = 0; i < L.buttons.size(); ++i) {
                const HudButton& b = L.buttons[i];
                EXPECT_TRUE(InsideRect(window, b.rect)) << "button " << i << " variant " << variant << " size " << sz.w;
                if (b.kind == HudButtonKind::Group) EXPECT_FALSE(Overlaps(b.rect, L.panel));
                else if (b.kind == HudButtonKind::Command) EXPECT_TRUE(InsideRect(L.card, b.rect));
                else EXPECT_TRUE(InsideRect(L.info, b.rect));
                for (size_t j = i + 1; j < L.buttons.size(); ++j) EXPECT_FALSE(Overlaps(b.rect, L.buttons[j].rect)) << i << " vs " << j;
            }
        }
    }
}

// ===========================================================================
// HUD: vùng chặn chuột
// ===========================================================================
TEST(HudBlocking, PanelBlocksButTheWorldAboveDoesNot) {
    GameState g = MakeGame();
    EXPECT_TRUE(IsOverHud(g, kW, kH, 640, kH - 5));
    EXPECT_TRUE(IsOverHud(g, kW, kH, 5, kH - kHudPanelHeight + 1));
    EXPECT_FALSE(IsOverHud(g, kW, kH, 640, kH - kHudPanelHeight - 40));
    EXPECT_FALSE(IsOverHud(g, kW, kH, 640, 300));
}

TEST(HudBlocking, TheHeaderBlocksTheWholeTopStripWhateverTheEconomy) {
    GameState g = MakeGame();
    EXPECT_TRUE(IsOverHud(g, kW, kH, 20, 12));
    EXPECT_TRUE(IsOverHud(g, kW, kH, kW - 3, kHudHeaderHeight - 1));
    EXPECT_FALSE(IsOverHud(g, kW, kH, 640, kHudHeaderHeight + 8));      // ngay dưới header là thế giới
    g.economyActive = false;                                            // không có kinh tế: header vẫn còn (đồng hồ và nút), chỉ mất nhóm tài nguyên
    EXPECT_TRUE(IsOverHud(g, kW, kH, 20, 12));
    EXPECT_TRUE(IsOverHud(g, kW, kH, kW - 3, kHudHeaderHeight - 1));
    EXPECT_FALSE(BuildHudLayout(g, kW, kH).hasResourceBar);
}

TEST(HudBlocking, GroupBarBlocksOnlyWhereItIs) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const float y = kH - kHudPanelHeight - 14.0f; // giữa thanh nhóm
    EXPECT_FALSE(IsOverHud(g, kW, kH, 20, y));
    SelectOnly(g, { a });
    SaveControlGroup(g, 1);
    EXPECT_TRUE(IsOverHud(g, kW, kH, 20, y));
    EXPECT_FALSE(IsOverHud(g, kW, kH, 900, y));
}

// ===========================================================================
// HUD: bấm chuột
// ===========================================================================
TEST(HudClick, ClickingTheWorldIsNotConsumed) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    EXPECT_FALSE(HandleHudClick(g, kW, kH, 640, 300, false));
    EXPECT_TRUE(Sel(g, a));
}

TEST(HudClick, ClickingThePanelBackgroundIsConsumedAndChangesNothing) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    EXPECT_TRUE(HandleHudClick(g, kW, kH, 700, kH - 60, false));   // khoảng trống giữa bảng thông tin và thẻ lệnh
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(HudClick, AttackButtonTogglesAttackMoveMode) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    EXPECT_TRUE(ClickHud(g, HudAction::AttackMove));
    EXPECT_TRUE(g.attackMoveArmed);
    EXPECT_TRUE(ClickHud(g, HudAction::AttackMove));
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(HudClick, StopButtonStopsTheSelectedUnits) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId other = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    OrderMoveTo(g, U(g, other), 900.0f, 500.0f);
    RunSteps(g, 5);
    ASSERT_TRUE(U(g, a).hasMoveGoal);
    ClickHud(g, HudAction::Stop);
    EXPECT_FALSE(U(g, a).hasMoveGoal);
    EXPECT_TRUE(U(g, other).hasMoveGoal);   // lính không được chọn không bị ảnh hưởng
}

TEST(HudClick, HoldButtonPutsTheSelectedUnitsOnHold) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b });
    ClickHud(g, HudAction::Hold);
    EXPECT_TRUE(U(g, a).IsHolding());
    EXPECT_TRUE(U(g, b).IsHolding());
    EXPECT_FALSE(U(g, c).IsHolding());
}

TEST(HudClick, BuildButtonEntersPlacementAndTheListPicksTheType) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ClickHud(g, HudAction::Build);
    ASSERT_TRUE(g.placement.active);
    EXPECT_EQ(g.placement.buildingType, 0);
    ClickHud(g, HudAction::ChooseBuilding, 2);
    EXPECT_TRUE(g.placement.active);
    EXPECT_EQ(g.placement.buildingType, 2);
    ClickHud(g, HudAction::CancelPlacement);
    EXPECT_FALSE(g.placement.active);
}

TEST(HudClick, ClickingAnAttackButtonWhilePlacingIsNotPossibleButPanelStillBlocks) {
    GameState g = MakeGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    BeginPlacement(g, 0);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, 700, kH - 60, false)); // nền bảng: nuốt, vẫn đang đặt nhà
    EXPECT_TRUE(g.placement.active);
}

TEST(HudClick, TrainButtonQueuesAUnitAndChargesGold) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    const int before = g.Gold(Team::Player);
    ClickHud(g, HudAction::Train, 0);
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
    EXPECT_EQ(g.Gold(Team::Player), before - g.unitTypes.Get(UnitIdx(g, "Worker")).cost);
}

TEST(HudClick, TrainButtonWithoutGoldExplainsInsteadOfQueuing) {
    GameState g = EconomyGame(2);
    SelectOnlyBuilding(g, TownhallId(g));
    g.noticeTimer = 0.0f;
    ClickHud(g, HudAction::Train, 0);   // nút mờ vẫn bấm được
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
    EXPECT_EQ(g.Gold(Team::Player), 2);
    EXPECT_GT(g.noticeTimer, 0.0f);
}

TEST(HudClick, CancelButtonRemovesTheLastQueuedUnitAndRefunds) {
    GameState g = EconomyGame(500);
    SelectOnlyBuilding(g, TownhallId(g));
    ClickHud(g, HudAction::Train, 0);
    ClickHud(g, HudAction::Train, 0);
    const int afterTwo = g.Gold(Team::Player);
    ClickHud(g, HudAction::CancelOrder);
    EXPECT_EQ(static_cast<int>(g.FindBuilding(TownhallId(g))->queue.size()), 1);
    EXPECT_EQ(g.Gold(Team::Player), afterTwo + g.unitTypes.Get(UnitIdx(g, "Worker")).cost);
}

TEST(HudClick, ClickingAQueueIconCancelsThatUnitOnly) {
    GameState g = EconomyGame(1000);
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    Prebuilt(g, "House", 12, 12);   // thêm slot quân
    SelectOnlyBuilding(g, bar);
    EnqueueUnit(g, bar, UnitIdx(g, "Soldier"));
    EnqueueUnit(g, bar, UnitIdx(g, "Soldier"));
    EnqueueUnit(g, bar, UnitIdx(g, "Soldier"));
    g.FindBuilding(bar)->queue[1].timeLeft = 7.0f;   // đánh dấu phần tử giữa để biết ai bị hủy
    const HudLayout L = BuildHudLayout(g, kW, kH);
    ASSERT_EQ(CountButtons(L, HudAction::CancelQueued), 3);
    const int goldBefore = g.Gold(Team::Player);
    ClickHud(g, HudAction::CancelQueued, 1);
    const Building& b = *g.FindBuilding(bar);
    ASSERT_EQ(static_cast<int>(b.queue.size()), 2);
    EXPECT_GT(g.Gold(Team::Player), goldBefore);
    EXPECT_TRUE(std::fabs(b.queue[0].timeLeft - 7.0f) > 0.01f && std::fabs(b.queue[1].timeLeft - 7.0f) > 0.01f);
}

TEST(HudClick, CancelButtonOnAFoundationRemovesItAndRefunds75Percent) {
    GameState g = MakeGame(500);
    const int cost = g.buildingTypes.Get(BuildIdx(g, "Barracks")).cost;
    const EntityId f = Foundation(g, "Barracks", 4, 4).id;
    EXPECT_EQ(g.Gold(Team::Player), 500 - cost);
    SelectOnlyBuilding(g, f);
    ClickHud(g, HudAction::CancelOrder);
    EXPECT_TRUE(g.FindBuilding(f) == nullptr);
    EXPECT_EQ(g.Gold(Team::Player), 500 - cost + static_cast<int>(static_cast<float>(cost) * kCancelRefundRatio));
}

TEST(HudClick, GroupButtonRecallsTheGroup) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a });
    SaveControlGroup(g, 4);
    SelectOnly(g, { b });
    EXPECT_TRUE(ClickHud(g, HudAction::RecallGroup, 4));
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, b));
}

TEST(HudClick, GroupButtonWorksEvenWhenATrainingBuildingKeyWouldClash) {
    GameState g = EconomyGame(500);
    const EntityId a = SpawnAt(g, 100, 600);
    SelectOnly(g, { a });
    SaveControlGroup(g, 1);
    SelectOnlyBuilding(g, TownhallId(g));
    ClickHud(g, HudAction::RecallGroup, 1);          // phím 1 sẽ huấn luyện, nhưng nút nhóm thì gọi nhóm
    EXPECT_TRUE(Sel(g, a));
    EXPECT_EQ(SelectedBuildingCount(g), 0);
    EXPECT_TRUE(g.FindBuilding(TownhallId(g))->queue.empty());
}

TEST(HudClick, UnitIconSelectsJustThatUnit) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b, c });
    EXPECT_TRUE(ClickUnitIcon(g, b, false));
    EXPECT_EQ(SelectedUnitCount(g), 1);
    EXPECT_TRUE(Sel(g, b));
}

TEST(HudClick, ShiftClickOnAUnitIconRemovesItFromTheSelection) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100), c = SpawnAt(g, 500, 100);
    SelectOnly(g, { a, b, c });
    EXPECT_TRUE(ClickUnitIcon(g, b, true));
    EXPECT_EQ(SelectedUnitCount(g), 2);
    EXPECT_FALSE(Sel(g, b));
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(Sel(g, c));
}

TEST(HudClick, RemovingUnitsOneByOneShrinksTheLayoutConsistently) {
    GameState g = MakeGame();
    std::vector<EntityId> ids;
    for (int i = 0; i < 4; ++i) ids.push_back(SpawnAt(g, 100.0f + 150.0f * static_cast<float>(i), 100));
    for (EntityId id : ids) U(g, id).selected = true;
    for (int left = 4; left > 1; --left) {
        EXPECT_EQ(CountButtons(BuildHudLayout(g, kW, kH), HudAction::SelectUnit), left);
        ClickUnitIcon(g, ids[static_cast<size_t>(4 - left)], true);
    }
    EXPECT_EQ(CountButtons(BuildHudLayout(g, kW, kH), HudAction::SelectUnit), 0); // một lính: bảng đơn
    EXPECT_EQ(SelectedUnitCount(g), 1);
}

TEST(HudClick, EveryCommandButtonDoesSomethingWithoutCrashingOnAnyWindowSize) {
    for (int w : { 640, 800, 1280 }) {
        GameState g = EconomyGame(1000);
        const EntityId worker = SpawnAt(g, 300, 700, Team::Player, "Worker");
        const EntityId soldier = SpawnAt(g, 400, 700);
        SelectOnly(g, { worker, soldier });
        const HudLayout L = BuildHudLayout(g, w, 480);
        for (const auto& b : L.buttons) HandleHudClick(g, w, 480, b.rect.x + 1.0f, b.rect.y + 1.0f, false);
        SUCCEED();
    }
}

// ===========================================================================
// HUD: trạng thái lính
// ===========================================================================
TEST(HudStatus, DescribesWhatTheUnitIsDoing) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Idle"));
    OrderMoveTo(g, U(g, a), 900.0f, 100.0f);
    RunSteps(g, 5);
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Moving"));
    U(g, a).OrderHold();
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Holding position"));
    U(g, a).OrderStop();
    U(g, a).EnterAttackMove(800.0f, 100.0f);
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Attack-moving"));
    U(g, a).ResetCombatMode();
    U(g, a).job.kind = JobKind::Gather;
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Mining"));
    U(g, a).job.returning = true;
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Delivering gold"));
    U(g, a).job.kind = JobKind::Build;
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Building"));
    U(g, a).CancelJob();
    const EntityId foe = SpawnAt(g, 160, 100, Team::Enemy, "Grunt");
    U(g, a).OrderAttack(foe);
    EXPECT_EQ(HudUnitStatus(U(g, a)), std::string("Attacking"));
}

// ===========================================================================
// Vẽ: chỉ kiểm không lỗi / không crash (renderer rỗng, như các bộ test khác)
// ===========================================================================
TEST(HudRender, DrawsEveryHudStateWithoutCrashing) {
    GameState g = EconomyGame(500);
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    const EntityId w = SpawnAt(g, 300, 700, Team::Player, "Worker");
    const EntityId s1 = SpawnAt(g, 400, 700), s2 = SpawnAt(g, 500, 700);
    U(g, s2).TakeDamage(40);
    const EntityId foe = SpawnAt(g, 900, 700, Team::Enemy, "Grunt");
    (void)foe;
    for (int variant = 0; variant < 9; ++variant) {
        DeselectAll(g);
        g.placement.active = false;
        g.attackMoveArmed = false;
        g.notice.clear();
        g.noticeTimer = 0.0f;
        switch (variant) {
        case 0: break;
        case 1: SelectOnly(g, { s1 }); break;
        case 2: SelectOnly(g, { w, s1, s2 }); SaveControlGroup(g, 1); SaveControlGroup(g, 9); break;
        case 3: SelectOnly(g, { w }); BeginPlacement(g, 0); break;
        case 4: SelectOnly(g, { s1 }); HandleAttackMoveKey(g); break;
        case 5: SelectOnlyBuilding(g, bar); EnqueueUnit(g, bar, UnitIdx(g, "Soldier")); break;
        case 6: SelectOnlyBuilding(g, TownhallId(g)); g.Notify("Not enough gold"); break;
        case 7: { const EntityId f = Foundation(g, "House", 12, 12).id; SelectOnlyBuilding(g, f); break; }
        case 8: g.FindBuilding(bar)->selected = true; g.FindBuilding(TownhallId(g))->selected = true; break;
        }
        RenderGame(nullptr, g, kW, kH);
        RenderGame(nullptr, g, 320, 200);   // cửa sổ rất nhỏ
    }
    g.economyActive = false;
    RenderGame(nullptr, g, kW, kH);
    SUCCEED();
}

// ===========================================================================
// Stress ngẫu nhiên: chọn / lưu / gọi / bấm HUD bừa, kiểm các bất biến
// ===========================================================================
namespace {
    int StressScenarios() {
        const char* env = std::getenv("UI_STRESS_SCENARIOS");
        const int n = env ? std::atoi(env) : 60;
        return n > 0 ? n : 60;
    }

    // Trả về mô tả lỗi, rỗng nếu ổn.
    std::string CheckInvariants(const GameState& g) {
        for (const auto& u : g.units) {
            if (u.selected && (u.team != Team::Player || !u.IsAlive())) return "selected unit is not a living player unit";
        }
        for (const auto& b : g.buildings) {
            if (b.selected && b.team != Team::Player) return "selected enemy building";
        }
        if (SelectedUnitCount(g) > 0 && SelectedBuildingCount(g) > 0) return "units and buildings selected together";
        for (const auto& group : g.controlGroups) {
            bool hasUnit = false, hasBuilding = false;
            for (EntityId id : group) {
                const Unit* u = g.FindUnit(id);
                if (u && u->team != Team::Player) return "enemy in a control group";
                const Building* b = g.FindBuilding(id);
                if (b && b->team != Team::Player) return "enemy building in a control group";
                hasUnit = hasUnit || u != nullptr;
                hasBuilding = hasBuilding || b != nullptr;
            }
            if (hasUnit && hasBuilding) return "control group mixes units and buildings";
            if (!std::is_sorted(group.begin(), group.end())) return "control group ids not sorted";
        }
        if (!std::isfinite(g.camera.x) || !std::isfinite(g.camera.y) || g.camera.x < 0.0f || g.camera.y < 0.0f - g.camera.topInset) return "camera out of range";
        if (!std::is_sorted(g.selection.baseUnits.begin(), g.selection.baseUnits.end())) return "baseUnits not sorted";
        if (!g.selection.active && (g.selection.additive || !g.selection.baseUnits.empty() || !g.selection.baseBuildings.empty())) return "stale additive state";
        return "";
    }
}

TEST(UiStress, RandomSelectionGroupsAndHudClicks) {
    const int scenarios = StressScenarios();
    int hudConsumed = 0, shiftAdds = 0, recalls = 0;
    for (int seed = 1; seed <= scenarios; ++seed) {
        Rng rng(static_cast<std::uint32_t>(seed) * 7919u);
        GameState g = EconomyGame(400);
        Prebuilt(g, "Barracks", 8, 14);
        for (int i = 0; i < 24; ++i) {
            const bool enemy = rng.Chance(20);
            SpawnAt(g, 80.0f + static_cast<float>(rng.Int(0, 1300)), 80.0f + static_cast<float>(rng.Int(0, 800)),
                enemy ? Team::Enemy : Team::Player, enemy ? "Grunt" : (rng.Chance(30) ? "Worker" : "Soldier"));
        }
        // Kẻ đứng đè lên nhau hoặc lên công trình không quan trọng ở đây (không chạy mô phỏng dài).
        for (int step = 0; step < 150; ++step) {
            const int w = rng.Chance(50) ? 1280 : 800;
            const int h = rng.Chance(50) ? 720 : 600;
            const float mx = static_cast<float>(rng.Int(0, w - 1)), my = static_cast<float>(rng.Int(0, h - 1));
            const bool shift = rng.Chance(40);
            switch (rng.Int(0, 14)) {
            case 0: case 1: Click(g, mx, my, shift); if (shift) ++shiftAdds; break;
            case 2: Drag(g, mx, my, static_cast<float>(rng.Int(0, w - 1)), static_cast<float>(rng.Int(0, h - 1)), shift); break;
            case 3: HandleSaveGroupKey(g, rng.Int(1, kControlGroupCount)); break;
            case 4: case 5: HandleNumberKey(g, rng.Int(1, kControlGroupCount)); ++recalls; break;
            case 6: case 7: if (HandleHudClick(g, w, h, mx, my, shift)) ++hudConsumed; break;
            case 8: { // bấm đúng một nút bất kỳ
                const HudLayout L = BuildHudLayout(g, w, h);
                if (!L.buttons.empty()) {
                    const HudButton& b = L.buttons[static_cast<size_t>(rng.Int(0, static_cast<int>(L.buttons.size()) - 1))];
                    if (HandleHudClick(g, w, h, b.rect.x + b.rect.w * 0.5f, b.rect.y + b.rect.h * 0.5f, shift)) ++hudConsumed;
                }
                break;
            }
            case 9: // giết vài lính; game bỏ chọn lính chết ở nhịp mô phỏng kế tiếp nên chạy 1 nhịp trước khi kiểm
                for (auto& u : g.units) if (u.team == Team::Player && u.IsAlive() && rng.Chance(8)) u.TakeDamage(10000);
                RunSteps(g, 1);
                break;
            case 10: RunSteps(g, rng.Int(1, 40)); break;
            case 11: if (rng.Chance(30)) HandleBuildKey(g); else if (rng.Chance(30)) HandleCancelKey(g); break;
            case 12: IssueSmartOrder(g, mx, my); break;
            case 13: HandleHomeKey(g, w, h); break;
            case 14: StepFrame(g, true, w, h); break;   // giữ Space một khung hình (camera nhảy tới vùng chọn)
            }
            const std::string bad = CheckInvariants(g);
            ASSERT_TRUE(bad.empty()) << "seed " << seed << " step " << step << ": " << bad;
            RenderGame(nullptr, g, w, h);
        }
    }
    EXPECT_GT(hudConsumed, 0);
    EXPECT_GT(shiftAdds, 0);
    EXPECT_GT(recalls, 0);
}

// ===========================================================================
// Double-click: chọn mọi thứ cùng loại đang hiện trên màn hình (game/Selection.*: SelectSameTypeOnScreen)
// ===========================================================================
namespace {
    // Ván giống lúc chơi thật: camera chừa đáy cho HUD (UpdateGameFrame đặt bottomInset mỗi khung hình).
    GameState ViewGame(int gold = 0) {
        GameState g = MakeGame(gold);
        g.camera.bottomInset = kHudPanelHeight;
        return g;
    }

    // Bấm đúp như main.cpp thấy: lần bấm 1 là bấm thường (nhấn + nhả), lần bấm 2 (SDL clicks = 2) gọi SelectSameTypeOnScreen.
    int DoubleClick(GameState& g, float x, float y, bool shift = false, int w = kW, int h = kH) {
        Click(g, x, y, shift);
        return SelectSameTypeOnScreen(g, x, y, w, h, shift);
    }

}

TEST(DoubleClick, SelectsEveryUnitOfTheSameTypeOnScreen) {
    GameState g = ViewGame();
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100), s3 = SpawnAt(g, 500, 300);
    const EntityId w1 = SpawnAt(g, 200, 200, Team::Player, "Worker"), w2 = SpawnAt(g, 400, 200, Team::Player, "Worker");
    EXPECT_EQ(DoubleClick(g, 100, 100), 3);
    EXPECT_TRUE(Sel(g, s1) && Sel(g, s2) && Sel(g, s3));
    EXPECT_FALSE(Sel(g, w1) || Sel(g, w2));
    EXPECT_EQ(SelectedUnitCount(g), 3);

    EXPECT_EQ(DoubleClick(g, 200, 200), 2);     // bấm đúp lên thợ: chỉ thợ
    EXPECT_TRUE(Sel(g, w1) && Sel(g, w2));
    EXPECT_FALSE(Sel(g, s1) || Sel(g, s2) || Sel(g, s3));
}

TEST(DoubleClick, ARepeatedDoubleClickGivesTheSameSelection) {   // bấm lần 3, 4... (clicks >= 2) không làm hỏng gì
    GameState g = ViewGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    EXPECT_EQ(DoubleClick(g, 100, 100), 2);
    EXPECT_EQ(SelectSameTypeOnScreen(g, 100, 100, kW, kH, false), 2);
    EXPECT_TRUE(Sel(g, a) && Sel(g, b));
}

TEST(DoubleClick, EnemiesAndTheDeadAreNeverSelected) {
    GameState g = ViewGame();
    const EntityId a = SpawnAt(g, 100, 100), dead = SpawnAt(g, 300, 100);
    const EntityId foe = SpawnAt(g, 500, 100, Team::Enemy, "Soldier");   // địch cùng loại lính
    U(g, dead).TakeDamage(10000);
    EXPECT_EQ(DoubleClick(g, 100, 100), 1);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, dead));
    EXPECT_FALSE(Sel(g, foe));
}

TEST(DoubleClick, ClickingAnEnemyOrEmptyGroundDoesNothingAndKeepsTheSelection) {
    GameState g = ViewGame();
    const EntityId a = SpawnAt(g, 100, 100), foe = SpawnAt(g, 600, 300, Team::Enemy, "Grunt");
    SelectOnly(g, { a });
    EXPECT_EQ(SelectSameTypeOnScreen(g, 600, 300, kW, kH, false), 0);   // kẻ địch
    EXPECT_EQ(SelectSameTypeOnScreen(g, 900, 400, kW, kH, false), 0);   // chỗ trống
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(Sel(g, foe));
}

TEST(DoubleClick, UnitsOffScreenAreSkippedButPartiallyVisibleOnesCount) {
    GameState g = ViewGame();
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId edge = SpawnAt(g, 1290, 100);   // hitbox 1270..1310: còn 10px trong cửa sổ rộng 1280
    const EntityId out = SpawnAt(g, 1305, 200);    // hitbox 1285..1325: hoàn toàn ngoài
    const EntityId far = SpawnAt(g, 1450, 100);
    EXPECT_EQ(DoubleClick(g, 100, 100), 2);
    EXPECT_TRUE(Sel(g, a) && Sel(g, edge));
    EXPECT_FALSE(Sel(g, out) || Sel(g, far));
}

TEST(DoubleClick, TheStripHiddenByTheHudDoesNotCount) {
    GameState g = ViewGame();                       // vùng nhìn thấy cao 720 - 132 = 588
    const EntityId a = SpawnAt(g, 100, 100);
    const EntityId visible = SpawnAt(g, 300, 500);
    const EntityId partly = SpawnAt(g, 500, 600);   // hitbox 580..620: nhô 8px lên trên bảng
    const EntityId hidden = SpawnAt(g, 700, 640);   // hitbox 620..660: hoàn toàn dưới bảng
    EXPECT_EQ(DoubleClick(g, 100, 100), 3);
    EXPECT_TRUE(Sel(g, a) && Sel(g, visible) && Sel(g, partly));
    EXPECT_FALSE(Sel(g, hidden));
}

TEST(DoubleClick, WorksWithAScrolledCamera) {
    GameState g = ViewGame();
    g.camera.x = 200.0f;
    g.camera.y = 100.0f;                            // nhìn thấy thế giới x 200..1480, y 100..688
    const EntityId a = SpawnAt(g, 1450, 300);       // trên màn hình tại (1250, 200)
    const EntityId in = SpawnAt(g, 600, 400);
    const EntityId left = SpawnAt(g, 100, 300);     // hitbox 80..120: ngoài vùng nhìn (bắt đầu từ x = 200)
    const EntityId above = SpawnAt(g, 600, 50);     // hitbox y 30..70: phía trên vùng nhìn
    EXPECT_EQ(DoubleClick(g, 1250, 200), 2);
    EXPECT_TRUE(Sel(g, a) && Sel(g, in));
    EXPECT_FALSE(Sel(g, left) || Sel(g, above));
}

TEST(DoubleClick, TheUnitUnderTheCursorIsSelectedEvenIfTheCursorIsOutsideTheVisibleStrip) {
    GameState g = ViewGame();
    const EntityId under = SpawnAt(g, 300, 650);    // dưới bảng HUD (nơi gọi hàm bất kể)
    const EntityId other = SpawnAt(g, 300, 300);
    EXPECT_EQ(SelectSameTypeOnScreen(g, 300, 650, kW, kH, false), 2);
    EXPECT_TRUE(Sel(g, under) && Sel(g, other));
}

TEST(DoubleClick, WithoutShiftItReplacesThePreviousSelection) {
    GameState g = ViewGame();
    const EntityId w = SpawnAt(g, 200, 200, Team::Player, "Worker");
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100);
    SelectOnly(g, { w });
    EXPECT_EQ(SelectSameTypeOnScreen(g, 100, 100, kW, kH, false), 2);
    EXPECT_FALSE(Sel(g, w));
    EXPECT_TRUE(Sel(g, s1) && Sel(g, s2));
}

TEST(DoubleClick, WithShiftItAddsToThePreviousSelection) {
    GameState g = ViewGame();
    const EntityId w = SpawnAt(g, 200, 200, Team::Player, "Worker");
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100), far = SpawnAt(g, 1400, 100);
    SelectOnly(g, { w });
    EXPECT_EQ(DoubleClick(g, 100, 100, true), 2);   // lần bấm 1 (Shift) thêm s1, lần bấm 2 thêm mọi lính trên màn hình
    EXPECT_TRUE(Sel(g, w) && Sel(g, s1) && Sel(g, s2));
    EXPECT_FALSE(Sel(g, far));
}

TEST(DoubleClick, ShiftDoubleClickOnAnAlreadySelectedUnitStillSelectsTheWholeType) {
    GameState g = ViewGame();
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100);
    SelectOnly(g, { s1 });
    EXPECT_EQ(DoubleClick(g, 100, 100, true), 2);   // lần bấm 1 (Shift) bỏ chọn s1, lần bấm 2 chọn lại cả loại
    EXPECT_TRUE(Sel(g, s1) && Sel(g, s2));
}

TEST(DoubleClick, OverlappingUnitsTheOneWithTheNearestCentreWins) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 400, 300);
    const EntityId w = SpawnAt(g, 420, 300, Team::Player, "Worker");
    const EntityId w2 = SpawnAt(g, 800, 300, Team::Player, "Worker");
    // Hitbox lính 380..420, thợ 400..440: điểm bấm x = 415 trúng cả hai; tâm thợ (420) gần hơn tâm lính (400).
    EXPECT_EQ(SelectSameTypeOnScreen(g, 415, 300, kW, kH, false), 2);
    EXPECT_TRUE(Sel(g, w) && Sel(g, w2));
    EXPECT_FALSE(Sel(g, s));
}

TEST(DoubleClick, ItCancelsADragInProgressAndTheReleaseDoesNotOverwriteIt) {
    GameState g = ViewGame();
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100);
    BeginSelection(g, 100, 100, false);                 // khung kéo đang dở
    ASSERT_TRUE(g.selection.active);
    EXPECT_EQ(SelectSameTypeOnScreen(g, 100, 100, kW, kH, false), 2);
    EXPECT_FALSE(g.selection.active);
    UpdateSelection(g, 110, 110);                       // các khung hình sau và lúc nhả chuột không được tính lại vùng chọn
    EndSelection(g);
    EXPECT_TRUE(Sel(g, s1) && Sel(g, s2));
}

TEST(DoubleClick, BuildingsOfTheSameTypeOnScreenAreSelected) {
    GameState g = ViewGame();
    const EntityId h1 = Prebuilt(g, "House", 3, 3).id, h2 = Prebuilt(g, "House", 3, 8).id, h3 = Prebuilt(g, "House", 8, 3).id;
    const EntityId barracks = Prebuilt(g, "Barracks", 8, 8).id;
    const EntityId offscreen = Prebuilt(g, "House", 3, 21).id;           // x = 1344: ngoài cửa sổ
    const EntityId foeHouse = Prebuilt(g, "House", 6, 14, Team::Enemy).id;   // cùng loại, nằm trên màn hình nhưng là của địch
    EXPECT_EQ(DoubleClick(g, 4.0f * 64.0f, 4.0f * 64.0f), 3);            // tâm House (3,3)
    EXPECT_TRUE(g.FindBuilding(h1)->selected && g.FindBuilding(h2)->selected && g.FindBuilding(h3)->selected);
    EXPECT_FALSE(g.FindBuilding(barracks)->selected);
    EXPECT_FALSE(g.FindBuilding(offscreen)->selected);
    EXPECT_FALSE(g.FindBuilding(foeHouse)->selected);
    EXPECT_EQ(SelectedUnitCount(g), 0);
}

TEST(DoubleClick, UnitsBeatBuildingsWhenAddingWithShift) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    const EntityId h1 = Prebuilt(g, "House", 3, 3).id, h2 = Prebuilt(g, "House", 3, 8).id;
    SelectOnly(g, { s });
    EXPECT_EQ(DoubleClick(g, 4.0f * 64.0f, 4.0f * 64.0f, true), 0);      // đã có lính: công trình thua
    EXPECT_TRUE(Sel(g, s));
    EXPECT_FALSE(g.FindBuilding(h1)->selected || g.FindBuilding(h2)->selected);
}

TEST(DoubleClick, WithoutShiftABuildingDoubleClickReplacesSelectedUnits) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    const EntityId h1 = Prebuilt(g, "House", 3, 3).id, h2 = Prebuilt(g, "House", 3, 8).id;
    SelectOnly(g, { s });
    EXPECT_EQ(DoubleClick(g, 4.0f * 64.0f, 4.0f * 64.0f), 2);
    EXPECT_FALSE(Sel(g, s));
    EXPECT_TRUE(g.FindBuilding(h1)->selected && g.FindBuilding(h2)->selected);
}

TEST(DoubleClick, ADoubleClickOnAUnitDropsSelectedBuildings) {
    GameState g = ViewGame();
    const EntityId s1 = SpawnAt(g, 100, 100), s2 = SpawnAt(g, 300, 100);
    const EntityId house = Prebuilt(g, "House", 8, 8).id;
    g.FindBuilding(house)->selected = true;
    EXPECT_EQ(SelectSameTypeOnScreen(g, 100, 100, kW, kH, true), 2);    // kể cả khi cộng thêm bằng Shift
    EXPECT_TRUE(Sel(g, s1) && Sel(g, s2));
    EXPECT_EQ(SelectedBuildingCount(g), 0);                              // lính và công trình không bao giờ cùng được chọn
}

// ===========================================================================
// Minimap (game/Minimap.*, bố cục trong game/Hud.*)
// ===========================================================================
namespace {
    MinimapView MinimapOf(const GameState& g, int w = kW, int h = kH) { return BuildHudLayout(g, w, h).minimap; }
    // Điểm màn hình trên minimap ứng với điểm thế giới (wx, wy).
    SDL_FPoint OnMinimap(const MinimapView& v, float wx, float wy) { return WorldToMinimap(v, wx, wy); }
    bool SameRect(const SDL_FRect& a, const SDL_FRect& b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }
    float Area(const SDL_FRect& r) { return r.w * r.h; }

    GameState MapOnlyGame(int rows, int cols) {
        GameState g;
        g.map = MakeOpenMap(rows, cols);
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        return g;
    }
    Input NoInput() {
        static bool keys[512] = {};
        Input in;
        in.keys = keys;
        return in;
    }
}

// ---------------------------------------------------------------------------
// Bố cục
// ---------------------------------------------------------------------------
TEST(MinimapLayout, SitsAtTheLeftOfTheBottomPanelAndTheInfoPanelMovesRight) {
    GameState g = ViewGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const MinimapView& m = L.minimap;
    ASSERT_TRUE(m.visible);
    EXPECT_TRUE(InsideRect(L.panel, m.rect));
    EXPECT_FALSE(Overlaps(m.rect, L.info));
    EXPECT_FALSE(Overlaps(m.rect, L.card));
    EXPECT_TRUE(m.rect.x + m.rect.w <= L.info.x);       // bảng thông tin bắt đầu sau minimap
    EXPECT_TRUE(InsideRect(L.panel, L.info));
    EXPECT_LE(m.rect.w, 176.0f);
    EXPECT_LE(m.rect.h, kHudPanelHeight - 16.0f);       // vừa phần ruột của bảng đáy
    // Cùng tỉ lệ với bản đồ (1536 x 1024), lệch tối đa do làm tròn xuống số nguyên.
    EXPECT_NEAR(m.rect.w / m.rect.h, 1536.0f / 1024.0f, 0.03);
    EXPECT_NEAR(m.scaleX * 1536.0f, m.rect.w, 0.01);
    EXPECT_NEAR(m.scaleY * 1024.0f, m.rect.h, 0.01);
    // Rect nguyên (để các ô địa hình khít nhau).
    EXPECT_EQ(m.rect.x, std::floor(m.rect.x));
    EXPECT_EQ(m.rect.y, std::floor(m.rect.y));
    EXPECT_EQ(m.rect.w, std::floor(m.rect.w));
    EXPECT_EQ(m.rect.h, std::floor(m.rect.h));
}

TEST(MinimapLayout, HudMinimapViewAlwaysMatchesTheLayout) {
    GameState g = ViewGame();
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 }, Size{ 320, 200 }, Size{ 100, 100 } }) {
        const MinimapView a = HudMinimapView(g, sz.w, sz.h);
        const MinimapView b = MinimapOf(g, sz.w, sz.h);
        EXPECT_EQ(a.visible, b.visible);
        EXPECT_TRUE(SameRect(a.rect, b.rect));
        EXPECT_EQ(a.scaleX, b.scaleX);
        EXPECT_EQ(a.scaleY, b.scaleY);
    }
}

TEST(MinimapLayout, TheInfoPanelKeepsAtLeastItsMinimumWidthAtEveryWindowSize) {
    GameState g = ViewGame();
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 } }) {
        const HudLayout L = BuildHudLayout(g, sz.w, sz.h);
        EXPECT_TRUE(L.minimap.visible) << sz.w;                // các cỡ này đủ chỗ: minimap thu nhỏ lại chứ không biến mất
        EXPECT_GE(L.info.w, 180.0f - 0.01f) << sz.w;
        EXPECT_FALSE(Overlaps(L.minimap.rect, L.info)) << sz.w;
        EXPECT_FALSE(Overlaps(L.minimap.rect, L.card)) << sz.w;
        EXPECT_TRUE(InsideRect(L.panel, L.minimap.rect)) << sz.w;
    }
    EXPECT_LT(MinimapOf(g, 640, 480).rect.w, MinimapOf(g, 1280, 720).rect.w);   // cửa sổ hẹp: nhỏ hơn
}

TEST(MinimapLayout, HidesInATinyWindowAndTheInfoPanelTakesTheSpaceBack) {
    GameState g = ViewGame();
    const HudLayout tiny = BuildHudLayout(g, 320, 200);
    EXPECT_FALSE(tiny.minimap.visible);
    GameState noMap;                                           // bản đồ rỗng: cũng không có minimap, bảng thông tin ở sát lề trái
    const HudLayout empty = BuildHudLayout(noMap, kW, kH);
    EXPECT_FALSE(empty.minimap.visible);
    EXPECT_LT(empty.info.x, 20.0f);
    EXPECT_NEAR(tiny.info.x, empty.info.x, 0.01);
    EXPECT_GT(empty.info.w, BuildHudLayout(g, kW, kH).info.w); // có minimap thì bảng thông tin hẹp đi
}

TEST(MinimapLayout, ATallMapIsLimitedByHeightAndAVeryFlatMapIsHidden) {
    GameState tall = MapOnlyGame(40, 10);                      // 640 x 2560 px
    const MinimapView t = MinimapOf(tall);
    ASSERT_TRUE(t.visible);
    EXPECT_LE(t.rect.h, kHudPanelHeight - 16.0f);
    EXPECT_LT(t.rect.w, t.rect.h);
    EXPECT_NEAR(t.rect.w / t.rect.h, 640.0f / 2560.0f, 0.03);

    GameState flat = MapOnlyGame(2, 200);                      // 12800 x 128 px: cao chưa tới 8px thì chẳng còn gì để nhìn
    EXPECT_FALSE(MinimapOf(flat).visible);
}

TEST(MinimapLayout, NeverOverlapsAnyButtonAtAnyWindowSize) {
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 } }) {
        GameState g = EconomyGame(1000);
        std::vector<EntityId> units;
        for (int i = 0; i < 30; ++i) units.push_back(SpawnAt(g, 50.0f + 30.0f * static_cast<float>(i), 800, Team::Player, i % 4 == 0 ? "Worker" : "Soldier"));
        for (EntityId id : units) U(g, id).selected = true;
        SaveControlGroup(g, 1);
        const HudLayout L = BuildHudLayout(g, sz.w, sz.h);
        ASSERT_TRUE(L.minimap.visible);
        for (const auto& b : L.buttons) {
            if (b.kind == HudButtonKind::Group) continue;       // thanh nhóm nằm phía trên bảng đáy
            EXPECT_FALSE(Overlaps(b.rect, L.minimap.rect)) << "size " << sz.w;
        }
    }
}

// ---------------------------------------------------------------------------
// Đổi tọa độ
// ---------------------------------------------------------------------------
TEST(MinimapCoords, ScreenAndWorldConvertBothWays) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    const Waypoint topLeft = MinimapToWorld(v, v.rect.x, v.rect.y);
    const Waypoint bottomRight = MinimapToWorld(v, v.rect.x + v.rect.w, v.rect.y + v.rect.h);
    EXPECT_NEAR(topLeft.x, 0.0f, 0.01);
    EXPECT_NEAR(topLeft.y, 0.0f, 0.01);
    EXPECT_NEAR(bottomRight.x, g.map.WorldW(), 0.5);
    EXPECT_NEAR(bottomRight.y, g.map.WorldH(), 0.5);
    for (const Waypoint p : { Waypoint{ 0, 0 }, Waypoint{ 768, 512 }, Waypoint{ 1000, 77 }, Waypoint{ 1536, 1024 } }) {
        const SDL_FPoint s = OnMinimap(v, p.x, p.y);
        const Waypoint back = MinimapToWorld(v, s.x, s.y);
        EXPECT_NEAR(back.x, p.x, 0.5);
        EXPECT_NEAR(back.y, p.y, 0.5);
    }
}

TEST(MinimapCoords, PointsOutsideTheFrameAreClampedToItsEdge) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    const Waypoint a = MinimapToWorld(v, -500, -500);
    const Waypoint b = MinimapToWorld(v, 9000, 9000);
    EXPECT_NEAR(a.x, 0.0f, 0.01);
    EXPECT_NEAR(a.y, 0.0f, 0.01);
    EXPECT_NEAR(b.x, g.map.WorldW(), 0.5);
    EXPECT_NEAR(b.y, g.map.WorldH(), 0.5);
    EXPECT_TRUE(MinimapContains(v, v.rect.x, v.rect.y));
    EXPECT_FALSE(MinimapContains(v, v.rect.x + v.rect.w, v.rect.y));   // cạnh phải / dưới không thuộc khung (như Footprint)
    EXPECT_FALSE(MinimapContains(v, v.rect.x - 1, v.rect.y + 5));
    EXPECT_FALSE(MinimapContains(MinimapView{}, 0, 0));                // minimap ẩn không chứa điểm nào
}

TEST(MinimapCoords, WorldRectsAreClippedToTheFrame) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    const SDL_FRect whole = WorldRectToMinimap(v, -500, -500, 5000, 5000);
    EXPECT_TRUE(SameRect(whole, v.rect));
    const SDL_FRect half = WorldRectToMinimap(v, 768, 0, 5000, 5000);   // từ giữa bản đồ trở ra ngoài
    EXPECT_NEAR(half.x, v.rect.x + v.rect.w * 0.5f, 0.01);
    EXPECT_NEAR(half.w, v.rect.w * 0.5f, 0.01);
    EXPECT_NEAR(half.h, v.rect.h, 0.01);
    const SDL_FRect none = WorldRectToMinimap(v, 3000, 3000, 100, 100);
    EXPECT_EQ(Area(none), 0.0f);
}

TEST(MinimapCoords, TheCameraFrameFollowsTheCameraAndTheHudStrip) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    g.camera.x = 0; g.camera.y = 0;
    SDL_FRect c = MinimapCameraRect(g, v, kW, kH);                       // nhìn thấy 1280 x 588 trên bản đồ 1536 x 1024
    EXPECT_NEAR(c.x, v.rect.x, 0.01);
    EXPECT_NEAR(c.y, v.rect.y, 0.01);
    EXPECT_NEAR(c.w, 1280.0f * v.scaleX, 0.01);
    EXPECT_NEAR(c.h, (720.0f - kHudPanelHeight) * v.scaleY, 0.01);

    g.camera.ClampCamera(99999, 99999, kW, kH, g.map.WorldW(), g.map.WorldH());   // cuộn hết cỡ xuống góc dưới-phải
    c = MinimapCameraRect(g, v, kW, kH);
    EXPECT_NEAR(c.x + c.w, v.rect.x + v.rect.w, 0.01);                   // khung chạm đúng mép dưới-phải của minimap
    EXPECT_NEAR(c.y + c.h, v.rect.y + v.rect.h, 0.01);

    g.camera.x = 0; g.camera.y = 0;
    c = MinimapCameraRect(g, v, 3000, 2000);                             // cửa sổ lớn hơn cả bản đồ: khung phủ kín minimap
    EXPECT_TRUE(SameRect(c, v.rect));
}

TEST(MinimapCoords, CenterCameraOnCentersInTheVisiblePartAndClampsToTheMap) {
    GameState g = ViewGame();
    CenterCameraOn(g, 800, 500, kW, kH);
    EXPECT_NEAR(g.camera.x, 800.0f - 640.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 500.0f - (720.0f - kHudPanelHeight) * 0.5f, 0.01);
    CenterCameraOn(g, 0, 0, kW, kH);
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 0.0f, 0.01);
    CenterCameraOn(g, 99999, 99999, kW, kH);
    EXPECT_NEAR(g.camera.x, 1536.0f - 1280.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 1024.0f - (720.0f - kHudPanelHeight), 0.01);
}

// ---------------------------------------------------------------------------
// Địa hình trên minimap
// ---------------------------------------------------------------------------
namespace {
    // Kiểm tra các hình chữ nhật phủ kín khung đúng một lần: mỗi pixel đúng một hình. Trả về chỉ số hình phủ từng pixel (-1 nếu thiếu / -2 nếu chồng).
    std::vector<int> CoverageOf(const std::vector<MinimapCell>& cells, const SDL_FRect& frame) {
        const int w = static_cast<int>(frame.w), h = static_cast<int>(frame.h);
        std::vector<int> owner(static_cast<size_t>(w) * static_cast<size_t>(h), -1);
        for (size_t i = 0; i < cells.size(); ++i) {
            const SDL_FRect& c = cells[i].rect;
            EXPECT_EQ(c.x, std::floor(c.x));
            EXPECT_EQ(c.y, std::floor(c.y));
            EXPECT_EQ(c.w, std::floor(c.w));
            EXPECT_EQ(c.h, std::floor(c.h));
            EXPECT_GT(c.w, 0.0f);
            EXPECT_GT(c.h, 0.0f);
            for (int y = static_cast<int>(c.y - frame.y); y < static_cast<int>(c.y - frame.y + c.h); ++y) {
                for (int x = static_cast<int>(c.x - frame.x); x < static_cast<int>(c.x - frame.x + c.w); ++x) {
                    if (x < 0 || y < 0 || x >= w || y >= h) { EXPECT_TRUE(false) << "cell outside the frame"; continue; }
                    int& o = owner[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
                    o = (o == -1) ? static_cast<int>(i) : -2;
                }
            }
        }
        return owner;
    }
    bool FullyCoveredOnce(const std::vector<int>& owner) {
        for (int o : owner) if (o < 0) return false;
        return true;
    }

    TileMap RandomTerrain(Rng& rng, int rows, int cols) {
        TileMap m = MakeOpenMap(rows, cols);
        for (auto& t : m.data) {
            const int k = rng.Int(0, 9);
            t = k < 5 ? Tile::Grass : (k < 7 ? Tile::Dirt : (k < 9 ? Tile::Water : Tile::Rock));
        }
        return m;
    }
}

TEST(MinimapTerrain, CellsCoverTheFrameExactlyOnceWithoutGapsOrOverlaps) {
    Rng rng(4242);
    const int sizes[][2] = { { 15, 24 }, { 20, 32 }, { 1, 1 }, { 3, 7 }, { 64, 64 }, { 33, 100 }, { 100, 33 } };
    for (const auto& s : sizes) {
        const TileMap m = RandomTerrain(rng, s[0], s[1]);
        const MinimapView v = MakeMinimapView(m, 10, 600, 176, 116);
        ASSERT_TRUE(v.visible) << s[0] << "x" << s[1];
        const std::vector<MinimapCell> cells = BuildMinimapTerrain(m, v);
        const std::vector<int> owner = CoverageOf(cells, v.rect);
        EXPECT_TRUE(FullyCoveredOnce(owner)) << s[0] << "x" << s[1];
        float area = 0.0f;
        for (const auto& c : cells) area += Area(c.rect);
        EXPECT_NEAR(area, Area(v.rect), 0.01) << s[0] << "x" << s[1];
    }
}

TEST(MinimapTerrain, EachTileShowsItsOwnTerrainWhenTilesAreAtLeastTwoPixels) {
    Rng rng(777);
    const TileMap m = RandomTerrain(rng, 15, 24);                 // mỗi ô ~7px trên minimap
    const MinimapView v = MakeMinimapView(m, 10, 600, 176, 116);
    ASSERT_TRUE(v.visible);
    const std::vector<MinimapCell> cells = BuildMinimapTerrain(m, v);
    const std::vector<int> owner = CoverageOf(cells, v.rect);
    const int w = static_cast<int>(v.rect.w);
    for (int row = 0; row < m.rows; ++row) {
        for (int col = 0; col < m.cols; ++col) {
            const SDL_FPoint p = OnMinimap(v, (static_cast<float>(col) + 0.5f) * m.tileSize, (static_cast<float>(row) + 0.5f) * m.tileSize);
            const int px = static_cast<int>(p.x - v.rect.x), py = static_cast<int>(p.y - v.rect.y);
            const int who = owner[static_cast<size_t>(py) * static_cast<size_t>(w) + static_cast<size_t>(px)];
            ASSERT_GE(who, 0);
            EXPECT_TRUE(cells[static_cast<size_t>(who)].tile == m.data[static_cast<size_t>(row) * static_cast<size_t>(m.cols) + static_cast<size_t>(col)]) << row << "," << col;
        }
    }
}

TEST(MinimapTerrain, TilesOfTheSameTypeOnARowAreMergedIntoOneRectangle) {
    GameState g = MapOnlyGame(15, 24);                            // toàn cỏ
    const MinimapView v = MinimapOf(g);
    const std::vector<MinimapCell> cells = BuildMinimapTerrain(g.map, v);
    EXPECT_EQ(cells.size(), static_cast<size_t>(15));             // đúng một hình mỗi hàng
    g.map.data[static_cast<size_t>(5) * 24 + 10] = Tile::Water;   // một ô nước giữa hàng 5: hàng đó tách thành 3 hình
    EXPECT_EQ(BuildMinimapTerrain(g.map, v).size(), static_cast<size_t>(15 + 2));
}

TEST(MinimapTerrain, AHugeMapIsSampledSparselyButStillCoversTheFrame) {
    Rng rng(99);
    const TileMap m = RandomTerrain(rng, 400, 400);               // mỗi ô nhỏ hơn 0.5px
    const MinimapView v = MakeMinimapView(m, 10, 600, 176, 116);
    ASSERT_TRUE(v.visible);
    const std::vector<MinimapCell> cells = BuildMinimapTerrain(m, v);
    EXPECT_TRUE(FullyCoveredOnce(CoverageOf(cells, v.rect)));
    EXPECT_LE(cells.size(), static_cast<size_t>(Area(v.rect)));   // không bao giờ nhiều hình hơn số pixel
}

TEST(MinimapTerrain, NothingIsBuiltForAHiddenMinimapOrAnEmptyMap) {
    GameState g = ViewGame();
    EXPECT_TRUE(BuildMinimapTerrain(g.map, MinimapView{}).empty());
    TileMap bad = MakeOpenMap(15, 24);
    const MinimapView v = MakeMinimapView(bad, 10, 600, 176, 116);
    bad.data.resize(10);                                          // dữ liệu thiếu so với rows x cols: bỏ qua thay vì đọc ngoài mảng
    EXPECT_TRUE(BuildMinimapTerrain(bad, v).empty());
    EXPECT_TRUE(BuildMinimapTerrain(TileMap{}, v).empty());
}

// ---------------------------------------------------------------------------
// Chuột trái: bấm / kéo
// ---------------------------------------------------------------------------
TEST(MinimapMouse, LeftClickCentersTheCameraAndStartsADrag) {
    GameState g = ViewGame();
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 800, 500);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, false));              // HUD nhận cú bấm
    EXPECT_NEAR(g.camera.x, 800.0f - 640.0f, 0.5);
    EXPECT_NEAR(g.camera.y, 500.0f - (720.0f - kHudPanelHeight) * 0.5f, 0.5);
    EXPECT_TRUE(g.minimapDragging);
    EXPECT_FALSE(g.selection.active);                                     // không bắt đầu kéo khung chọn quân
}

TEST(MinimapMouse, ClickingTheMinimapNeverChangesTheSelection) {
    GameState g = ViewGame();
    const EntityId a = SpawnAt(g, 100, 100), b = SpawnAt(g, 300, 100);
    SelectOnly(g, { a, b });
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1200, 800);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, false));
    EXPECT_TRUE(Sel(g, a) && Sel(g, b));
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, true));               // kể cả giữ Shift
    EXPECT_TRUE(Sel(g, a) && Sel(g, b));
}

TEST(MinimapMouse, DraggingFollowsTheMouseUntilTheButtonIsReleased) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    const SDL_FPoint p1 = OnMinimap(v, 400, 300), p2 = OnMinimap(v, 850, 700);   // camera tối đa x = 1536 - 1280 = 256
    ASSERT_TRUE(MinimapLeftPress(g, v, kW, kH, p1.x, p1.y));
    EXPECT_NEAR(g.camera.x, 0.0f, 0.5);                                   // 400 - 640 < 0: kẹp về 0
    UpdateMinimapDrag(g, v, kW, kH, p2.x, p2.y);
    EXPECT_NEAR(g.camera.x, 850.0f - 640.0f, 0.5);
    EXPECT_NEAR(g.camera.y, 700.0f - 294.0f, 0.5);
    EndMinimapDrag(g);
    EXPECT_FALSE(g.minimapDragging);
    const float cx = g.camera.x, cy = g.camera.y;
    UpdateMinimapDrag(g, v, kW, kH, p1.x, p1.y);                          // thả rồi: chuột di chuyển không kéo camera nữa
    EXPECT_EQ(g.camera.x, cx);
    EXPECT_EQ(g.camera.y, cy);
}

TEST(MinimapMouse, DraggingOutsideTheFrameClampsToTheEdgeOfTheMap) {
    GameState g = ViewGame();
    const MinimapView v = MinimapOf(g);
    const SDL_FPoint p = OnMinimap(v, 700, 500);
    ASSERT_TRUE(MinimapLeftPress(g, v, kW, kH, p.x, p.y));
    UpdateMinimapDrag(g, v, kW, kH, 9000, 9000);                          // chuột bay ra xa phía dưới-phải
    EXPECT_NEAR(g.camera.x, 1536.0f - 1280.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 1024.0f - (720.0f - kHudPanelHeight), 0.01);
    UpdateMinimapDrag(g, v, kW, kH, -9000, -9000);
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, 0.0f, 0.01);
    EXPECT_TRUE(g.minimapDragging);                                       // vẫn đang kéo tới khi nhả chuột
}

TEST(MinimapMouse, ClicksOutsideTheFrameAreNotMinimapClicks) {
    GameState g = ViewGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const MinimapView& v = L.minimap;
    EXPECT_FALSE(MinimapLeftPress(g, v, kW, kH, 640, 200));               // thế giới
    EXPECT_FALSE(g.minimapDragging);
    // Viền quanh minimap và bảng thông tin: HUD vẫn nuốt cú bấm nhưng camera không đi đâu.
    EXPECT_TRUE(HandleHudClick(g, kW, kH, v.rect.x - 1.0f, v.rect.y + 5.0f, false));
    EXPECT_TRUE(HandleHudClick(g, kW, kH, L.info.x + 5.0f, L.info.y + 5.0f, false));
    EXPECT_FALSE(g.minimapDragging);
    EXPECT_EQ(g.camera.x, 0.0f);
    EXPECT_EQ(g.camera.y, 0.0f);
    EXPECT_FALSE(MinimapLeftPress(g, MinimapView{}, kW, kH, 20, 650));    // minimap ẩn
}

TEST(MinimapMouse, ATinyWindowHasNoMinimapToClick) {
    GameState g = ViewGame();
    EXPECT_TRUE(HandleHudClick(g, 320, 200, 20.0f, 200.0f - 40.0f, false));   // bảng đáy ở cửa sổ 320x200: chỉ là nền bảng
    EXPECT_FALSE(g.minimapDragging);
}

TEST(MinimapMouse, InAttackMoveModeALeftClickSendsTheUnitsThereAndTheCameraStays) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    HandleAttackMoveKey(g);
    ASSERT_TRUE(g.attackMoveArmed);
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1000, 700);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, false));
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_FALSE(g.minimapDragging);
    EXPECT_EQ(g.camera.x, 0.0f);
    EXPECT_EQ(g.camera.y, 0.0f);
    EXPECT_TRUE(U(g, s).IsAttackMoving());
    EXPECT_NEAR(U(g, s).attackMoveGoal.x, 1000.0f, 70.0f);
    EXPECT_NEAR(U(g, s).attackMoveGoal.y, 700.0f, 70.0f);
}

TEST(MinimapMouse, AttackMoveModeWithNoUnitsLeftStillEndsTheMode) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    HandleAttackMoveKey(g);
    DeselectAll(g);                                                       // lính bị bỏ chọn giữa chừng
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1000, 700);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, false));
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_FALSE(U(g, s).IsAttackMoving());
}

TEST(MinimapMouse, WhilePlacingABuildingTheMinimapStillScrollsTheCamera) {
    GameState g = ViewGame(500);
    const EntityId w = SpawnAt(g, 100, 100, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_TRUE(BeginPlacement(g, 0));
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1300, 800);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, p.x, p.y, false));
    EXPECT_TRUE(g.placement.active);                                      // vẫn đang đặt nhà, chưa đặt gì
    EXPECT_EQ(g.buildings.size(), static_cast<size_t>(0));
    EXPECT_NEAR(g.camera.x, 1536.0f - 1280.0f, 0.5);                      // cuộn tới chỗ muốn xây
}

// ---------------------------------------------------------------------------
// Chuột phải: ra lệnh
// ---------------------------------------------------------------------------
TEST(MinimapMouse, RightClickMovesTheSelectedUnitsToThatPlace) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1000, 600);
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, p.x, p.y));
    EXPECT_TRUE(U(g, s).hasMoveGoal);
    EXPECT_NEAR(U(g, s).moveGoal.x, 1000.0f, 70.0f);
    EXPECT_NEAR(U(g, s).moveGoal.y, 600.0f, 70.0f);
    EXPECT_EQ(g.camera.x, 0.0f);                                          // chuột phải không đưa camera đi
    EXPECT_FALSE(g.minimapDragging);
}

TEST(MinimapMouse, RightClickOnAnEnemyDotAttacksIt) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    const EntityId foe = SpawnAt(g, 1000, 600, Team::Enemy, "Grunt");
    SelectOnly(g, { s });
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1000, 600);
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, p.x, p.y));
    EXPECT_EQ(U(g, s).attackTargetId, foe);
}

TEST(MinimapMouse, RightClickSetsTheRallyPointOfASelectedBarracks) {
    GameState g = ViewGame(500);
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    SelectOnlyBuilding(g, bar);
    const SDL_FPoint p = OnMinimap(MinimapOf(g), 1200, 300);
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, p.x, p.y));
    EXPECT_TRUE(g.FindBuilding(bar)->hasRally);
    EXPECT_NEAR(g.FindBuilding(bar)->rally.x, 1200.0f, 12.0f);
    EXPECT_NEAR(g.FindBuilding(bar)->rally.y, 300.0f, 12.0f);
}

TEST(MinimapMouse, RightClickElsewhereOnTheHudIsSwallowedAndOnTheWorldIsNot) {
    GameState g = ViewGame();
    const EntityId s = SpawnAt(g, 100, 100);
    SelectOnly(g, { s });
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, L.info.x + 5.0f, L.info.y + 5.0f));       // bảng thông tin
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, L.minimap.rect.x - 1.0f, L.minimap.rect.y + 5.0f)); // viền minimap
    EXPECT_FALSE(U(g, s).hasMoveGoal);
    EXPECT_FALSE(HandleHudRightClick(g, kW, kH, 640, 200));                              // thế giới: main.cpp tự ra lệnh
    EXPECT_FALSE(U(g, s).hasMoveGoal);
    EXPECT_FALSE(MinimapRightClick(g, MinimapView{}, 10, 10));
}

// ---------------------------------------------------------------------------
// Camera theo từng khung hình
// ---------------------------------------------------------------------------
TEST(MinimapFrame, EdgeScrollIsSuppressedWhileTheMouseIsOverTheMinimap) {
    GameState g = MakeGame();
    const MinimapView v = HudMinimapView(g, kW, kH);
    ASSERT_TRUE(v.visible);
    Input in = NoInput();
    in.mouseInWindow = true;
    // Góc dưới-trái: vừa nằm trong minimap, vừa nằm trong vùng 20px cuộn mép của cửa sổ.
    in.mouseX = v.rect.x + 2.0f;
    in.mouseY = v.rect.y + v.rect.h - 2.0f;
    ASSERT_TRUE(MinimapContains(v, in.mouseX, in.mouseY));
    ASSERT_TRUE(in.mouseY > kH - 20.0f && in.mouseX < 20.0f);
    for (int i = 0; i < 10; ++i) UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_EQ(g.camera.x, 0.0f);
    EXPECT_EQ(g.camera.y, 0.0f);

    // Đối chứng: cùng mép dưới nhưng ngoài minimap thì camera cuộn như cũ (để biết phép thử trên không vô nghĩa).
    GameState g2 = MakeGame();
    in.mouseX = 640.0f;
    in.mouseY = kH - 3.0f;
    for (int i = 0; i < 10; ++i) UpdateGameFrame(g2, in, 0.1f, kW, kH);
    EXPECT_GT(g2.camera.y, 100.0f);
}

TEST(MinimapFrame, ArrowKeysStillScrollWhileTheMouseIsOverTheMinimap) {
    GameState g = MakeGame();
    const MinimapView v = HudMinimapView(g, kW, kH);
    static bool keys[512] = {};
    keys[SDL_SCANCODE_DOWN] = true;
    Input in;
    in.keys = keys;
    in.mouseInWindow = true;
    in.mouseX = v.rect.x + 5.0f;
    in.mouseY = v.rect.y + 5.0f;
    for (int i = 0; i < 5; ++i) UpdateGameFrame(g, in, 0.1f, kW, kH);
    keys[SDL_SCANCODE_DOWN] = false;
    EXPECT_GT(g.camera.y, 100.0f);
}

TEST(MinimapFrame, ADragMovesTheCameraEveryFrameAndStopsWhenReleased) {
    GameState g = MakeGame();
    const MinimapView v = HudMinimapView(g, kW, kH);
    const SDL_FPoint start = OnMinimap(v, 400, 300);
    ASSERT_TRUE(HandleHudClick(g, kW, kH, start.x, start.y, false));
    Input in = NoInput();
    const SDL_FPoint to = OnMinimap(v, 850, 700);
    in.mouseX = to.x;
    in.mouseY = to.y;
    UpdateGameFrame(g, in, 0.016f, kW, kH);
    EXPECT_NEAR(g.camera.x, 850.0f - 640.0f, 0.5);
    EXPECT_NEAR(g.camera.y, 700.0f - (kHudHeaderHeight + static_cast<float>(kH) - kHudPanelHeight) * 0.5f, 0.5);   // giữa phần nằm giữa header và bảng đáy
    EndMinimapDrag(g);
    in.mouseX = start.x;
    in.mouseY = start.y;
    UpdateGameFrame(g, in, 0.016f, kW, kH);
    EXPECT_NEAR(g.camera.x, 850.0f - 640.0f, 0.5);                        // đứng yên
}

TEST(MinimapFrame, ADragEndsByItselfWhenTheMinimapDisappears) {
    GameState g = MakeGame();
    g.minimapDragging = true;
    UpdateMinimapDrag(g, MinimapView{}, kW, kH, 50, 650);
    EXPECT_FALSE(g.minimapDragging);
}

TEST(MinimapFrame, ANewMatchStopsADrag) {
    GameState g = MakeGame();
    g.minimapDragging = true;
    InitializeWorld(g);
    EXPECT_FALSE(g.minimapDragging);
}

// ---------------------------------------------------------------------------
// Vẽ: chỉ kiểm không lỗi / không crash (renderer rỗng, như các bộ test khác)
// ---------------------------------------------------------------------------
TEST(MinimapRender, DrawsEveryKindOfThingWithoutCrashing) {
    GameState g = EconomyGame(500);
    Prebuilt(g, "Barracks", 8, 8);
    Prebuilt(g, "House", 12, 12, Team::Enemy);
    Foundation(g, "House", 12, 3);
    g.AddResource(2, 10, 1000);
    const EntityId a = SpawnAt(g, 0.0f, 0.0f);                                           // đúng góc bản đồ
    const EntityId b = SpawnAt(g, g.map.WorldW(), g.map.WorldH());                       // đúng góc đối diện (chấm phải bị kẹp vào khung)
    SpawnAt(g, 700, 700, Team::Enemy, "Grunt");
    const EntityId dead = SpawnAt(g, 800, 700);
    U(g, dead).TakeDamage(10000);
    SelectOnly(g, { a, b });
    g.camera.x = 300.0f; g.camera.y = 200.0f;
    for (int w : { 1280, 800, 640, 320 }) {
        RenderGame(nullptr, g, w, 480);
        DrawMinimap(nullptr, g, HudMinimapView(g, w, 480), w, 480);
    }
    DrawMinimap(nullptr, g, MinimapView{}, kW, kH);                                      // ẩn: không vẽ gì
    g.selection.active = false;
    SelectOnlyBuilding(g, g.buildings.front().id);
    RenderGame(nullptr, g, kW, kH);
    SUCCEED();
}

TEST(MinimapRender, DrawsHugeAndTinyMapsWithoutCrashing) {
    Rng rng(5);
    for (const auto& s : { std::pair<int, int>{ 400, 400 }, std::pair<int, int>{ 1, 1 }, std::pair<int, int>{ 3, 200 }, std::pair<int, int>{ 200, 3 } }) {
        GameState g = MapOnlyGame(s.first, s.second);
        g.map = RandomTerrain(rng, s.first, s.second);
        SpawnAt(g, 10, 10);
        SpawnAt(g, g.map.WorldW() * 0.5f, g.map.WorldH() * 0.5f, Team::Enemy, "Grunt");
        g.camera.bottomInset = kHudPanelHeight;
        RenderGame(nullptr, g, kW, kH);
    }
    SUCCEED();
}

// ===========================================================================
// Stress ngẫu nhiên: double-click, minimap, chọn, HUD, camera
// ===========================================================================
TEST(UiStress, RandomDoubleClicksAndMinimapOperations) {
    const int scenarios = StressScenarios();
    int doubleClicks = 0, doubleClickHits = 0, minimapPresses = 0, rightClicks = 0;
    for (int seed = 1; seed <= scenarios; ++seed) {
        Rng rng(static_cast<std::uint32_t>(seed) * 104729u);
        GameState g = EconomyGame(400);
        Prebuilt(g, "Barracks", 8, 14);
        Prebuilt(g, "House", 3, 12);
        Prebuilt(g, "House", 3, 16);
        g.AddResource(10, 4, 800);
        for (int i = 0; i < 30; ++i) {
            const bool enemy = rng.Chance(20);
            SpawnAt(g, 80.0f + static_cast<float>(rng.Int(0, 1300)), 80.0f + static_cast<float>(rng.Int(0, 800)),
                enemy ? Team::Enemy : Team::Player, enemy ? "Grunt" : (rng.Chance(40) ? "Worker" : "Soldier"));
        }
        Input in = NoInput();
        for (int step = 0; step < 150; ++step) {
            const int w = rng.Chance(50) ? 1280 : 800;
            const int h = rng.Chance(50) ? 720 : 600;
            const float mx = static_cast<float>(rng.Int(0, w - 1)), my = static_cast<float>(rng.Int(0, h - 1));
            const bool shift = rng.Chance(40);
            const MinimapView mv = HudMinimapView(g, w, h);
            switch (rng.Int(0, 13)) {
            case 0: Click(g, mx, my, shift); break;
            case 1: Drag(g, mx, my, static_cast<float>(rng.Int(0, w - 1)), static_cast<float>(rng.Int(0, h - 1)), shift); break;
            case 2: case 3: case 4: {                                   // bấm đúp lên một lính / công trình bất kỳ hoặc chỗ bất kỳ
                float x = mx, y = my;
                if (!g.units.empty() && rng.Chance(70)) {
                    const Unit& u = g.units[static_cast<size_t>(rng.Int(0, static_cast<int>(g.units.size()) - 1))];
                    x = u.x - g.camera.x; y = u.y - g.camera.y;
                }
                if (y >= static_cast<float>(h) - kHudPanelHeight) break;    // main.cpp không gọi khi chuột nằm trên HUD
                const bool additive = shift;
                Click(g, x, y, additive);
                const int n = SelectSameTypeOnScreen(g, x, y, w, h, additive);
                ++doubleClicks;
                if (n > 0) {
                    ++doubleClickHits;
                    if (!additive) {                                    // không cộng thêm: mọi thứ được chọn phải cùng một loại
                        int type = -1;
                        bool mixed = false;
                        for (const auto& u : g.units) if (u.selected) { if (type == -1) type = u.typeId; else if (type != u.typeId) mixed = true; }
                        for (const auto& b : g.buildings) if (b.selected) { if (type == -1) type = b.typeId; else if (type != b.typeId) mixed = true; }
                        ASSERT_FALSE(mixed) << "seed " << seed << " step " << step << ": double-click selected mixed types";
                    }
                }
                break;
            }
            case 5: case 6: if (mv.visible) {                           // bấm minimap tại điểm bất kỳ trong khung
                const float x = mv.rect.x + static_cast<float>(rng.Int(0, static_cast<int>(mv.rect.w) - 1));
                const float y = mv.rect.y + static_cast<float>(rng.Int(0, static_cast<int>(mv.rect.h) - 1));
                g.camera.bottomInset = kHudPanelHeight;
                EXPECT_TRUE(HandleHudClick(g, w, h, x, y, shift));
                ++minimapPresses;
            } break;
            case 7: if (mv.visible) {                                   // kéo: cập nhật tới chỗ bất kỳ kể cả ngoài cửa sổ
                g.camera.bottomInset = kHudPanelHeight;
                UpdateMinimapDrag(g, mv, w, h, static_cast<float>(rng.Int(-300, w + 300)), static_cast<float>(rng.Int(-300, h + 300)));
            } break;
            case 8: EndMinimapDrag(g); break;
            case 9: {                                                   // chuột phải tại chỗ bất kỳ (trên HUD thì HUD nhận)
                if (!HandleHudRightClick(g, w, h, mx, my)) IssueSmartOrder(g, mx + g.camera.x, my + g.camera.y);
                ++rightClicks;
                break;
            }
            case 10: if (rng.Chance(50)) HandleAttackMoveKey(g); else if (rng.Chance(30)) HandleBuildKey(g); break;
            case 11: for (auto& u : g.units) if (u.team == Team::Player && u.IsAlive() && rng.Chance(8)) u.TakeDamage(10000);
                     RunSteps(g, 1); break;
            case 12: RunSteps(g, rng.Int(1, 30)); break;
            case 13: {                                                  // một khung hình đầy đủ với chuột ở đâu đó
                in.mouseX = mx; in.mouseY = my; in.mouseInWindow = rng.Chance(70);
                UpdateGameFrame(g, in, 0.016f, w, h);
                const float maxX = std::max(0.0f, g.map.WorldW() - static_cast<float>(w));
                const float maxY = std::max(0.0f, g.map.WorldH() - (static_cast<float>(h) - g.camera.bottomInset));
                ASSERT_TRUE(g.camera.x >= 0.0f && g.camera.x <= maxX + 0.01f && g.camera.y >= -g.camera.topInset - 0.01f && g.camera.y <= maxY + 0.01f)
                    << "seed " << seed << " step " << step << ": camera out of bounds " << g.camera.x << "," << g.camera.y;
                break;
            }
            }
            const std::string bad = CheckInvariants(g);
            ASSERT_TRUE(bad.empty()) << "seed " << seed << " step " << step << ": " << bad;
            RenderGame(nullptr, g, w, h);
        }
    }
    EXPECT_GT(doubleClicks, 0);
    EXPECT_GT(doubleClickHits, 0);
    EXPECT_GT(minimapPresses, 0);
    EXPECT_GT(rightClicks, 0);
}

// ===========================================================================
// Header: tài nguyên (trái) - đồng hồ (giữa) - nút Stats / Settings (phải)
// ===========================================================================
namespace {
    const HudButton* FindHeaderButton(const HudLayout& L, HudAction action) {
        for (const auto& b : L.headerButtons) {
            if (b.action == action) return &b;
        }
        return nullptr;
    }
    // Bấm vào giữa nút của header (Stats / Settings / dòng trong bảng cài đặt). Trả về HandleHudClick; false nếu không có nút đó.
    bool ClickHeaderButton(GameState& g, HudAction action, int w = kW, int h = kH) {
        const HudLayout L = BuildHudLayout(g, w, h);
        const HudButton* b = FindHeaderButton(L, action);
        if (!b) {
            EXPECT_TRUE(false) << "no header button for action " << static_cast<int>(action);
            return false;
        }
        return HandleHudClick(g, w, h, b->rect.x + b->rect.w * 0.5f, b->rect.y + b->rect.h * 0.5f, false);
    }
    std::string StatsValue(const GameState& g, const std::string& label) {
        for (const auto& row : HudStatsRows(g)) {
            if (row.first == label) return row.second;
        }
        ADD_FAILURE() << "no stats row " << label;
        return "";
    }
}

// ---------------------------------------------------------------------------
// Đồng hồ
// ---------------------------------------------------------------------------
TEST(HudClock, FormatsMinutesAndSecondsThenHours) {
    EXPECT_EQ(HudFormatTime(0), "00:00");
    EXPECT_EQ(HudFormatTime(9), "00:09");
    EXPECT_EQ(HudFormatTime(59), "00:59");
    EXPECT_EQ(HudFormatTime(60), "01:00");
    EXPECT_EQ(HudFormatTime(125), "02:05");
    EXPECT_EQ(HudFormatTime(3599), "59:59");
    EXPECT_EQ(HudFormatTime(3600), "1:00:00");
    EXPECT_EQ(HudFormatTime(3725), "1:02:05");
    EXPECT_EQ(HudFormatTime(-5), "00:00");
}

TEST(HudClock, CountsWholeSecondsOfSimulationTime) {
    GameState g = MakeGame();
    EXPECT_EQ(HudElapsedSeconds(g), 0);
    g.tickCount = static_cast<std::uint64_t>(kTickRate) * 125u + 7u;
    EXPECT_EQ(HudElapsedSeconds(g), 125);
    g.tickCount = static_cast<std::uint64_t>(kTickRate) * 3u - 1u;      // chưa đủ 3 giây
    EXPECT_EQ(HudElapsedSeconds(g), 2);
}

TEST(HudClock, FollowsTheSimulationFromTheStartOfTheMatch) {
    GameState g = MakeGame();
    SpawnAt(g, 100, 100);
    RunSteps(g, kTickRate * 3);
    EXPECT_EQ(HudElapsedSeconds(g), 3);
    EXPECT_EQ(HudFormatTime(HudElapsedSeconds(g)), "00:03");
    RunSteps(g, kTickRate * 60);
    EXPECT_EQ(HudFormatTime(HudElapsedSeconds(g)), "01:03");
}

TEST(HudClock, StopsWhenTheMatchIsDecided) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    RunSteps(g, kTickRate * 3);
    ASSERT_TRUE(g.result == MatchResult::Playing);
    U(g, a).TakeDamage(10000);                  // phe ta hết quân và không có nhà sản xuất: thua ở tick kế tiếp
    RunSteps(g, 1);
    ASSERT_TRUE(g.result == MatchResult::Defeat);
    const int atTheEnd = HudElapsedSeconds(g);
    EXPECT_EQ(atTheEnd, 3);
    RunSteps(g, kTickRate * 30);
    EXPECT_GT(g.tickCount, static_cast<std::uint64_t>(kTickRate) * 30u);   // mô phỏng vẫn chạy
    EXPECT_EQ(HudElapsedSeconds(g), atTheEnd);                             // nhưng đồng hồ đứng yên
}

TEST(HudClock, AFreshMatchStartsFromZero) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    RunSteps(g, kTickRate * 5);
    U(g, a).TakeDamage(10000);
    RunSteps(g, 1);
    ASSERT_TRUE(g.result == MatchResult::Defeat);
    InitializeWorld(g);
    EXPECT_TRUE(g.result == MatchResult::Playing);
    EXPECT_EQ(g.matchEndTick, 0u);
    EXPECT_EQ(HudElapsedSeconds(g), 0);
    RunSteps(g, kTickRate * 2);
    EXPECT_EQ(HudElapsedSeconds(g), 2);
}

// ---------------------------------------------------------------------------
// Bố cục
// ---------------------------------------------------------------------------
TEST(HudHeaderLayout, IsAFullWidthStripAtTheTop) {
    GameState g = MakeGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_NEAR(L.header.x, 0.0f, 0.01);
    EXPECT_NEAR(L.header.y, 0.0f, 0.01);
    EXPECT_NEAR(L.header.w, static_cast<float>(kW), 0.01);
    EXPECT_NEAR(L.header.h, kHudHeaderHeight, 0.01);
    EXPECT_FALSE(Overlaps(L.header, L.panel));
}

TEST(HudHeaderLayout, ResourcesOnTheLeftTimeInTheMiddleButtonsOnTheRight) {
    GameState g = MakeGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const HudButton* stats = FindHeaderButton(L, HudAction::ToggleStats);
    const HudButton* settings = FindHeaderButton(L, HudAction::ToggleSettings);
    ASSERT_TRUE(L.hasResourceBar);
    ASSERT_TRUE(stats != nullptr);
    ASSERT_TRUE(settings != nullptr);
    const float mid = static_cast<float>(kW) * 0.5f;
    EXPECT_LT(L.resourceBar.x + L.resourceBar.w, L.timeBox.x);          // tài nguyên bên trái đồng hồ
    EXPECT_NEAR(L.timeBox.x + L.timeBox.w * 0.5f, mid, 0.5);            // đồng hồ chính giữa
    EXPECT_LT(L.timeBox.x + L.timeBox.w, stats->rect.x);                // hai nút bên phải đồng hồ
    EXPECT_LT(stats->rect.x + stats->rect.w, settings->rect.x);         // Stats rồi tới Settings
    EXPECT_LE(settings->rect.x + settings->rect.w, static_cast<float>(kW));
    EXPECT_GT(settings->rect.x, mid);
}

TEST(HudHeaderLayout, EverythingStaysInsideTheHeaderAtEveryWindowSize) {
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 } }) {
        GameState g = EconomyGame(99999);
        g.Wood(Team::Player) = 99999;
        g.Food(Team::Player) = 99999;
        g.Stone(Team::Player) = 99999;
        g.tickCount = static_cast<std::uint64_t>(kTickRate) * 3600u * 2u;     // đồng hồ ở dạng H:MM:SS (rộng nhất)
        const HudLayout L = BuildHudLayout(g, sz.w, sz.h);
        ASSERT_TRUE(L.hasResourceBar);
        EXPECT_TRUE(InsideRect(L.header, L.resourceBar)) << sz.w;
        EXPECT_TRUE(InsideRect(L.header, L.timeBox)) << sz.w;
        EXPECT_FALSE(Overlaps(L.resourceBar, L.timeBox)) << sz.w;
        EXPECT_EQ(L.headerButtons.size(), 2u);
        for (const auto& b : L.headerButtons) {
            EXPECT_TRUE(InsideRect(L.header, b.rect)) << sz.w;
            EXPECT_FALSE(Overlaps(b.rect, L.timeBox)) << sz.w;
            EXPECT_FALSE(Overlaps(b.rect, L.resourceBar)) << sz.w;
        }
        EXPECT_FALSE(Overlaps(L.headerButtons[0].rect, L.headerButtons[1].rect)) << sz.w;
    }
}

TEST(HudHeaderLayout, TheResourceGroupExistsOnlyWhenTheMatchHasAnEconomy) {
    GameState g = MakeGame();
    EXPECT_TRUE(BuildHudLayout(g, kW, kH).hasResourceBar);
    g.economyActive = false;
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_FALSE(L.hasResourceBar);
    EXPECT_EQ(L.headerButtons.size(), 2u);              // đồng hồ và nút vẫn có
    EXPECT_TRUE(L.timeBox.w > 0.0f);
}

TEST(HudHeaderLayout, HeaderButtonsDoNotLeakIntoTheBottomPanelButtons) {
    GameState g = MakeGame();
    EXPECT_TRUE(BuildHudLayout(g, kW, kH).buttons.empty());
}

TEST(HudHeaderLayout, StatsAndSettingsDropDownBelowTheHeaderAndNeverOverlapThePanel) {
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 } }) {
        const SDL_FRect window = { 0.0f, 0.0f, static_cast<float>(sz.w), static_cast<float>(sz.h) };
        GameState g = EconomyGame(100);
        HudLayout none = BuildHudLayout(g, sz.w, sz.h);
        EXPECT_FALSE(none.hasStatsPanel);
        EXPECT_FALSE(none.hasSettingsPanel);

        g.statsOpen = true;
        const HudLayout s = BuildHudLayout(g, sz.w, sz.h);
        ASSERT_TRUE(s.hasStatsPanel);
        EXPECT_FALSE(s.hasSettingsPanel);
        EXPECT_TRUE(InsideRect(window, s.statsPanel)) << sz.w;
        EXPECT_GE(s.statsPanel.y, kHudHeaderHeight) << sz.w;
        EXPECT_FALSE(Overlaps(s.statsPanel, s.panel)) << sz.w;

        g.statsOpen = false;
        g.settingsOpen = true;
        const HudLayout t = BuildHudLayout(g, sz.w, sz.h);
        ASSERT_TRUE(t.hasSettingsPanel);
        EXPECT_FALSE(t.hasStatsPanel);
        EXPECT_TRUE(InsideRect(window, t.settingsPanel)) << sz.w;
        EXPECT_GE(t.settingsPanel.y, kHudHeaderHeight) << sz.w;
        EXPECT_FALSE(Overlaps(t.settingsPanel, t.panel)) << sz.w;
        int toggles = 0;
        for (size_t i = 0; i < t.headerButtons.size(); ++i) {
            if (t.headerButtons[i].kind != HudButtonKind::SettingToggle) continue;
            ++toggles;
            EXPECT_TRUE(InsideRect(t.settingsPanel, t.headerButtons[i].rect)) << sz.w;
            for (size_t j = i + 1; j < t.headerButtons.size(); ++j) EXPECT_FALSE(Overlaps(t.headerButtons[i].rect, t.headerButtons[j].rect)) << sz.w;
        }
        EXPECT_EQ(toggles, 3);
    }
}

// ---------------------------------------------------------------------------
// Chặn chuột
// ---------------------------------------------------------------------------
TEST(HudHeaderBlocking, TheOpenPanelsBlockTheWorldBelowThemAndOnlyWhileOpen) {
    GameState g = MakeGame();
    const float x = static_cast<float>(kW) - 40.0f, y = kHudHeaderHeight + 60.0f;
    EXPECT_FALSE(IsOverHud(g, kW, kH, x, y));
    g.statsOpen = true;
    EXPECT_TRUE(IsOverHud(g, kW, kH, x, y));
    g.statsOpen = false;
    g.settingsOpen = true;
    EXPECT_TRUE(IsOverHud(g, kW, kH, x, y));
    g.settingsOpen = false;
    EXPECT_FALSE(IsOverHud(g, kW, kH, x, y));
}

TEST(HudHeaderBlocking, ClicksOnTheHeaderNeverReachTheWorld) {
    GameState g = MakeGame();
    const EntityId a = SpawnAt(g, 100, 100);
    SelectOnly(g, { a });
    EXPECT_TRUE(HandleHudClick(g, kW, kH, 300, 10, false));            // chỗ trống của header
    EXPECT_TRUE(HandleHudClick(g, kW, kH, 640, 10, false));            // đồng hồ
    EXPECT_TRUE(Sel(g, a));
    EXPECT_FALSE(g.statsOpen);
    EXPECT_FALSE(g.settingsOpen);
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    const bool hadGoal = U(g, a).hasMoveGoal;
    EXPECT_TRUE(HandleHudRightClick(g, kW, kH, 300, 10));              // chuột phải trên header chỉ bị nuốt
    EXPECT_EQ(U(g, a).hasMoveGoal, hadGoal);
}

TEST(HudHeaderBlocking, JustBelowTheHeaderTheWorldStillGetsTheClick) {
    GameState g = MakeGame();
    EXPECT_FALSE(HandleHudClick(g, kW, kH, 640, kHudHeaderHeight + 5.0f, false));
}

// ---------------------------------------------------------------------------
// Bấm nút
// ---------------------------------------------------------------------------
TEST(HudHeaderClick, StatsButtonTogglesTheStatsPanel) {
    GameState g = MakeGame();
    EXPECT_FALSE(g.statsOpen);
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleStats));
    EXPECT_TRUE(g.statsOpen);
    EXPECT_TRUE(FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleStats)->active);   // nút sáng khi bảng đang mở
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleStats));
    EXPECT_FALSE(g.statsOpen);
    EXPECT_FALSE(FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleStats)->active);
}

TEST(HudHeaderClick, SettingsButtonTogglesTheSettingsPanel) {
    GameState g = MakeGame();
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleSettings));
    EXPECT_TRUE(g.settingsOpen);
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleSettings));
    EXPECT_FALSE(g.settingsOpen);
}

TEST(HudHeaderClick, OnlyOnePanelIsOpenAtATime) {
    GameState g = MakeGame();
    ClickHeaderButton(g, HudAction::ToggleStats);
    ClickHeaderButton(g, HudAction::ToggleSettings);
    EXPECT_TRUE(g.settingsOpen);
    EXPECT_FALSE(g.statsOpen);
    ClickHeaderButton(g, HudAction::ToggleStats);
    EXPECT_TRUE(g.statsOpen);
    EXPECT_FALSE(g.settingsOpen);
}

TEST(HudHeaderClick, ButtonsStillWorkWithoutAnEconomy) {
    GameState g = MakeGame();
    g.economyActive = false;
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleStats));
    EXPECT_TRUE(g.statsOpen);
}

TEST(HudHeaderClick, ClickingTheHeaderLeavesTheSelectionAndTheBottomPanelAlone) {
    GameState g = EconomyGame(100);
    const EntityId a = SpawnAt(g, 400, 400);
    SelectOnly(g, { a });
    ClickHeaderButton(g, HudAction::ToggleStats);
    EXPECT_TRUE(Sel(g, a));
    EXPECT_TRUE(FindButton(BuildHudLayout(g, kW, kH), HudAction::AttackMove) != nullptr);
}

TEST(HudHeaderClick, ANewMatchClosesSettingsButKeepsStatsAndTheChosenSettings) {
    GameState g = MakeGame();
    g.statsOpen = true;
    g.edgeScroll = false;
    InitializeWorld(g);
    EXPECT_TRUE(g.statsOpen);
    EXPECT_FALSE(g.edgeScroll);
    g.statsOpen = false;
    g.settingsOpen = true;
    InitializeWorld(g);
    EXPECT_FALSE(g.settingsOpen);
}

// ---------------------------------------------------------------------------
// Bảng cài đặt
// ---------------------------------------------------------------------------
TEST(HudSettings, EdgeScrollingToggleFlipsTheFlagAndItsLabel) {
    GameState g = MakeGame();
    g.settingsOpen = true;
    const HudButton* row = FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleEdgeScroll);
    ASSERT_TRUE(row != nullptr);
    EXPECT_EQ(row->sub, "On");
    EXPECT_TRUE(row->active);
    EXPECT_TRUE(ClickHeaderButton(g, HudAction::ToggleEdgeScroll));
    EXPECT_FALSE(g.edgeScroll);
    row = FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleEdgeScroll);
    EXPECT_EQ(row->sub, "Off");
    EXPECT_FALSE(row->active);
    EXPECT_TRUE(g.settingsOpen);                         // bật / tắt một dòng không đóng bảng
}

TEST(HudSettings, FogToggleSwitchesTheFogOfWar) {
    GameState g = MakeGame();
    g.settingsOpen = true;
    EXPECT_FALSE(g.fog.enabled);
    EXPECT_EQ(FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleFog)->sub, "Off");
    ClickHeaderButton(g, HudAction::ToggleFog);
    EXPECT_TRUE(g.fog.enabled);
    EXPECT_EQ(FindHeaderButton(BuildHudLayout(g, kW, kH), HudAction::ToggleFog)->sub, "On");
    ClickHeaderButton(g, HudAction::ToggleFog);
    EXPECT_FALSE(g.fog.enabled);
}

TEST(HudSettings, DebugToggleSwitchesTheDebugOverlay) {
    GameState g = MakeGame();
    g.settingsOpen = true;
    EXPECT_FALSE(g.debugMode);
    ClickHeaderButton(g, HudAction::ToggleDebug);
    EXPECT_TRUE(g.debugMode);
    ClickHeaderButton(g, HudAction::ToggleDebug);
    EXPECT_FALSE(g.debugMode);
}

TEST(HudSettings, ClickingTheEmptyPartOfThePanelIsConsumedAndChangesNothing) {
    GameState g = MakeGame();
    g.settingsOpen = true;
    const HudLayout L = BuildHudLayout(g, kW, kH);
    EXPECT_TRUE(HandleHudClick(g, kW, kH, L.settingsPanel.x + 2.0f, L.settingsPanel.y + 2.0f, false));   // góc bảng: không có dòng nào ở đó
    EXPECT_TRUE(g.edgeScroll);
    EXPECT_FALSE(g.fog.enabled);
    EXPECT_FALSE(g.debugMode);
    EXPECT_TRUE(g.settingsOpen);
}

// ---------------------------------------------------------------------------
// Bảng thống kê
// ---------------------------------------------------------------------------
TEST(HudStats, ShowsTimeUnitsWorkersArmyBuildingsAndSupply) {
    GameState g = EconomyGame(100);
    SpawnAt(g, 300, 300, Team::Player, "Worker");
    SpawnAt(g, 400, 300, Team::Player, "Worker");
    SpawnAt(g, 500, 300, Team::Player, "Soldier");
    SpawnAt(g, 900, 700, Team::Enemy, "Soldier");
    g.startCount[static_cast<int>(Team::Player)] = 3;
    g.startCount[static_cast<int>(Team::Enemy)] = 2;
    g.tickCount = static_cast<std::uint64_t>(kTickRate) * 65u;

    EXPECT_EQ(StatsValue(g, "Time"), "01:05");
    EXPECT_EQ(StatsValue(g, "Your units"), "3/3");
    EXPECT_EQ(StatsValue(g, "  Workers"), "2");
    EXPECT_EQ(StatsValue(g, "  Army"), "1");
    EXPECT_EQ(StatsValue(g, "Enemy units"), "1/2");
    EXPECT_EQ(StatsValue(g, "Buildings"), "1");
    EXPECT_EQ(StatsValue(g, "Supply"), std::to_string(SupplyUsed(g, Team::Player)) + "/" + std::to_string(SupplyCap(g, Team::Player)));
    EXPECT_EQ(StatsValue(g, "Map"), "24 x 16");
}

TEST(HudStats, DeadUnitsDropOutAndFoundationsAreCountedSeparately) {
    GameState g = EconomyGame(500);
    const EntityId w = SpawnAt(g, 300, 300, Team::Player, "Worker");
    SpawnAt(g, 400, 300, Team::Player, "Soldier");
    Foundation(g, "House", 8, 8);
    EXPECT_EQ(StatsValue(g, "  Workers"), "1");
    EXPECT_EQ(StatsValue(g, "Buildings"), "1 (+1 building)");
    U(g, w).TakeDamage(10000);
    EXPECT_EQ(StatsValue(g, "  Workers"), "0");
    EXPECT_EQ(StatsValue(g, "  Army"), "1");
}

TEST(HudStats, HasTheSameRowsWhateverTheMatchState) {
    GameState empty = MakeGame();
    GameState busy = EconomyGame(500);
    for (int i = 0; i < 20; ++i) SpawnAt(busy, 100.0f + 40.0f * static_cast<float>(i), 600);
    EXPECT_EQ(HudStatsRows(empty).size(), HudStatsRows(busy).size());     // bảng luôn cao như nhau: không nhảy khi quân đổi
}

// ---------------------------------------------------------------------------
// Tài nguyên
// ---------------------------------------------------------------------------
TEST(GameStateStone, DefaultsToZeroAndResetsWithANewMatch) {
    GameState g = MakeGame();
    EXPECT_EQ(g.Stone(Team::Player), 0);
    g.Stone(Team::Player) = 40;
    EXPECT_EQ(g.Stone(Team::Player), 40);
    EXPECT_EQ(g.Stone(Team::Enemy), 0);
    InitializeWorld(g);
    EXPECT_EQ(g.Stone(Team::Player), 0);
}

// ---------------------------------------------------------------------------
// Camera chừa chỗ cho header
// ---------------------------------------------------------------------------
TEST(HeaderCamera, TopInsetLetsTheCameraScrollAboveTheTopEdge) {
    Camera cam(0, 0);
    cam.ClampCamera(0, -999, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, 0.0f, 0.01);                       // mặc định như cũ
    cam.topInset = kHudHeaderHeight;
    cam.ClampCamera(0, -999, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, -kHudHeaderHeight, 0.01);          // hàng ô đầu tiên nằm ngay dưới header
    cam.ClampCamera(0, 0, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, 0.0f, 0.01);                       // 0 vẫn là vị trí hợp lệ
}

TEST(HeaderCamera, TheBottomEdgeIsUnchangedByTheTopInset) {
    Camera cam(0, 0);
    cam.bottomInset = kHudPanelHeight;
    cam.ClampCamera(0, 99999, 1280, 720, 2048, 1088);
    const float without = cam.y;
    cam.topInset = kHudHeaderHeight;
    cam.ClampCamera(0, 99999, 1280, 720, 2048, 1088);
    EXPECT_NEAR(cam.y, without, 0.01);
}

TEST(HeaderCamera, AMapSmallerThanTheWindowSitsJustBelowTheHeader) {
    Camera cam(0, 0);
    cam.bottomInset = kHudPanelHeight;
    cam.topInset = kHudHeaderHeight;
    cam.ClampCamera(500, 500, 1280, 720, 800, 500);
    EXPECT_NEAR(cam.x, 0.0f, 0.01);
    EXPECT_NEAR(cam.y, -kHudHeaderHeight, 0.01);
}

TEST(HeaderCamera, UpdateGameFrameReservesTheHeaderStrip) {
    GameState g = MakeGame();
    Input in = NoInput();
    UpdateGameFrame(g, in, 0.016f, kW, kH);
    EXPECT_NEAR(g.camera.topInset, kHudHeaderHeight, 0.01);
}

TEST(HeaderCamera, ANewMatchStartsWithTheFirstRowBelowTheHeader) {
    GameState g = MakeGame();
    g.camera.topInset = kHudHeaderHeight;
    InitializeWorld(g);
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, -kHudHeaderHeight, 0.01);
    GameState plain = MakeGame();                         // chưa có header (test cũ, topInset = 0): vẫn bắt đầu ở (0, 0)
    InitializeWorld(plain);
    EXPECT_EQ(plain.camera.y, 0.0f);
}

TEST(HeaderCamera, CenteringNearTheTopCornerStopsJustBelowTheHeader) {
    GameState g = BigViewGame();
    g.camera.topInset = kHudHeaderHeight;
    CenterCameraOn(g, 100, 100, kW, kH);
    EXPECT_NEAR(g.camera.x, 0.0f, 0.01);
    EXPECT_NEAR(g.camera.y, -kHudHeaderHeight, 0.01);
}

TEST(HeaderCamera, CenteringUsesTheMiddleOfTheStripBetweenHeaderAndPanel) {
    GameState g = BigViewGame();
    g.camera.topInset = kHudHeaderHeight;
    CenterCameraOn(g, 1500, 1200, kW, kH);
    EXPECT_NEAR(g.camera.y, 1200.0f - (kHudHeaderHeight + static_cast<float>(kH) - kHudPanelHeight) * 0.5f, 0.01);
}

TEST(HeaderCamera, TheMinimapFrameCoversExactlyTheStripBetweenHeaderAndPanel) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    g.camera.topInset = kHudHeaderHeight;
    g.camera.x = 0.0f;
    g.camera.y = -kHudHeaderHeight;                       // đỉnh bản đồ nằm ngay dưới header
    const MinimapView v = HudMinimapView(g, kW, kH);
    const SDL_FRect got = MinimapCameraRect(g, v, kW, kH);
    const SDL_FRect want = WorldRectToMinimap(v, 0.0f, 0.0f, static_cast<float>(kW), static_cast<float>(kH) - kHudPanelHeight - kHudHeaderHeight);
    EXPECT_NEAR(got.x, want.x, 0.01);
    EXPECT_NEAR(got.y, want.y, 0.01);
    EXPECT_NEAR(got.w, want.w, 0.01);
    EXPECT_NEAR(got.h, want.h, 0.01);
}

// ---------------------------------------------------------------------------
// Cuộn bằng mép cửa sổ
// ---------------------------------------------------------------------------
TEST(HeaderCamera, TheMouseScrollsAtTheEdgeUnlessEdgeScrollingIsOff) {
    GameState g = BigViewGame();
    Input in = NoInput();
    in.mouseInWindow = true;
    in.mouseX = 5.0f;
    in.mouseY = 360.0f;
    g.camera.x = 500.0f;
    g.camera.y = 500.0f;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_LT(g.camera.x, 500.0f);                        // chuột sát mép trái: cuộn sang trái
    g.camera.x = 500.0f;
    g.edgeScroll = false;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_NEAR(g.camera.x, 500.0f, 0.01);                // tắt "Edge scrolling": đứng yên
}

TEST(HeaderCamera, ArrowKeysStillScrollWhenEdgeScrollingIsOff) {
    GameState g = BigViewGame();
    g.edgeScroll = false;
    static bool keys[512] = {};
    keys[SDL_SCANCODE_RIGHT] = true;
    Input in;
    in.keys = keys;
    in.mouseInWindow = true;
    in.mouseX = 640.0f;
    in.mouseY = 360.0f;
    g.camera.x = 500.0f;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    keys[SDL_SCANCODE_RIGHT] = false;
    EXPECT_GT(g.camera.x, 500.0f);
}

TEST(HeaderCamera, TheMouseOverTheHeaderButtonsDoesNotScrollTheMap) {
    GameState g = BigViewGame();
    const HudLayout L = BuildHudLayout(g, kW, kH);
    const HudButton* stats = FindHeaderButton(L, HudAction::ToggleStats);
    ASSERT_TRUE(stats != nullptr);
    Input in = NoInput();
    in.mouseInWindow = true;
    in.mouseX = stats->rect.x + stats->rect.w * 0.5f;
    in.mouseY = stats->rect.y + stats->rect.h * 0.5f;      // trong dải 20px ở mép trên
    g.camera.x = 500.0f;
    g.camera.y = 500.0f;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_NEAR(g.camera.y, 500.0f, 0.01);

    in.mouseX = 300.0f;                                    // phần còn lại của header: mép trên vẫn cuộn lên như thường
    in.mouseY = 5.0f;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_LT(g.camera.y, 500.0f);
}

TEST(HeaderCamera, TheMouseOverAnOpenPanelDoesNotScrollTheMap) {
    GameState g = BigViewGame();
    g.statsOpen = true;
    Input in = NoInput();
    in.mouseInWindow = true;
    in.mouseX = static_cast<float>(kW) - 12.0f;            // trong bảng và trong dải 20px ở mép phải
    in.mouseY = kHudHeaderHeight + 60.0f;
    ASSERT_TRUE(IsOverHeaderControls(g, kW, kH, in.mouseX, in.mouseY));
    g.camera.x = 500.0f;
    g.camera.y = 500.0f;
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_NEAR(g.camera.x, 500.0f, 0.01);
    g.statsOpen = false;
    ASSERT_FALSE(IsOverHeaderControls(g, kW, kH, in.mouseX, in.mouseY));
    UpdateGameFrame(g, in, 0.1f, kW, kH);
    EXPECT_GT(g.camera.x, 500.0f);                         // đóng bảng rồi thì mép phải lại cuộn
}

// ---------------------------------------------------------------------------
// Vẽ
// ---------------------------------------------------------------------------
TEST(HudHeaderRender, DrawsEveryPanelStateAtEveryWindowSizeWithoutCrashing) {
    struct Size { int w, h; };
    for (const Size sz : { Size{ 1280, 720 }, Size{ 1024, 600 }, Size{ 800, 600 }, Size{ 640, 480 }, Size{ 320, 240 } }) {
        for (int state = 0; state < 3; ++state) {
            GameState g = EconomyGame(99999);
            SpawnAt(g, 300, 300, Team::Player, "Worker");
            SpawnAt(g, 400, 300);
            g.startCount[static_cast<int>(Team::Player)] = 2;
            g.statsOpen = state == 1;
            g.settingsOpen = state == 2;
            g.debugMode = true;
            g.attackMoveArmed = state == 0;
            g.Notify("hello");
            g.tickCount = static_cast<std::uint64_t>(kTickRate) * 7300u;
            RenderGame(nullptr, g, sz.w, sz.h);
        }
    }
    SUCCEED();
}

// ===========================================================================
// Phím huấn luyện B / A / C (thay cho phím số 1 / 2)
// ===========================================================================
namespace {
    int QueueSize(const GameState& g, EntityId building) { return static_cast<int>(g.FindBuilding(building)->queue.size()); }
    int QueuedType(const GameState& g, EntityId building, size_t i = 0) { return g.FindBuilding(building)->queue[i].unitType; }
    // Townhall (kho 500 vàng) + Barracks xong, chưa chọn gì.
    GameState TrainGame(EntityId* barracksOut = nullptr) {
        GameState g = EconomyGame(500);
        const EntityId barracks = Prebuilt(g, "Barracks", 8, 14).id;
        DeselectAll(g);
        if (barracksOut) *barracksOut = barracks;
        return g;
    }
}

TEST(TrainHotkeys, TheRoleComesFromTheUnitStatsNotTheName) {
    GameState g = TrainGame();
    EXPECT_TRUE(TrainRoleOf(g.unitTypes.Get(UnitIdx(g, "Worker"))) == TrainRole::Worker);
    EXPECT_TRUE(TrainRoleOf(g.unitTypes.Get(UnitIdx(g, "Soldier"))) == TrainRole::Melee);
    EXPECT_TRUE(TrainRoleOf(g.unitTypes.Get(UnitIdx(g, "Archer"))) == TrainRole::Ranged);
    EXPECT_EQ(TrainHotkeyOf(g.unitTypes.Get(UnitIdx(g, "Worker"))), 'c');
    EXPECT_EQ(TrainHotkeyOf(g.unitTypes.Get(UnitIdx(g, "Soldier"))), 'b');
    EXPECT_EQ(TrainHotkeyOf(g.unitTypes.Get(UnitIdx(g, "Archer"))), 'a');
    UnitType t = g.unitTypes.Get(UnitIdx(g, "Soldier"));          // đổi chỉ số là đổi vai trò, tên không quan trọng
    t.projectileSpeed = 300.0f;
    EXPECT_TRUE(TrainRoleOf(t) == TrainRole::Ranged);
    t.projectileSpeed = 0.0f;
    t.buildSpeed = 100;
    EXPECT_TRUE(TrainRoleOf(t) == TrainRole::Worker);
}

TEST(TrainHotkeys, CTrainsAWorkerAtTheTownhall) {
    GameState g = TrainGame();
    SelectOnlyBuilding(g, TownhallId(g));
    const int gold = g.Gold(Team::Player);
    EXPECT_TRUE(HandleTrainHotkey(g, 'c'));
    ASSERT_EQ(QueueSize(g, TownhallId(g)), 1);
    EXPECT_EQ(QueuedType(g, TownhallId(g)), UnitIdx(g, "Worker"));
    EXPECT_EQ(g.Gold(Team::Player), gold - g.unitTypes.Get(UnitIdx(g, "Worker")).cost);
}

TEST(TrainHotkeys, BTrainsTheMeleeSoldierAtTheBarracks) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    const int gold = g.Gold(Team::Player);
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));
    ASSERT_EQ(QueueSize(g, barracks), 1);
    EXPECT_EQ(QueuedType(g, barracks), UnitIdx(g, "Soldier"));
    EXPECT_EQ(g.Gold(Team::Player), gold - g.unitTypes.Get(UnitIdx(g, "Soldier")).cost);
}

TEST(TrainHotkeys, ATrainsTheRangedArcherAtTheBarracks) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    EXPECT_TRUE(HandleTrainHotkey(g, 'a'));
    ASSERT_EQ(QueueSize(g, barracks), 1);
    EXPECT_EQ(QueuedType(g, barracks), UnitIdx(g, "Archer"));
}

TEST(TrainHotkeys, UpperCaseWorksToo) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    EXPECT_TRUE(HandleTrainHotkey(g, 'B'));
    EXPECT_TRUE(HandleTrainHotkey(g, 'A'));
    ASSERT_EQ(QueueSize(g, barracks), 2);
    EXPECT_EQ(QueuedType(g, barracks, 0), UnitIdx(g, "Soldier"));
    EXPECT_EQ(QueuedType(g, barracks, 1), UnitIdx(g, "Archer"));
}

TEST(TrainHotkeys, NumberKeysNoLongerTrain) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    const int gold = g.Gold(Team::Player);
    for (int n = 1; n <= 9; ++n) HandleNumberKey(g, n);
    EXPECT_EQ(QueueSize(g, barracks), 0);
    EXPECT_EQ(g.Gold(Team::Player), gold);
}

TEST(TrainHotkeys, TheTrainKeysFallThroughWhenNoTrainingBuildingIsSelected) {
    GameState g = TrainGame();
    const EntityId w = SpawnAt(g, 100, 600, Team::Player, "Worker");
    SelectOnly(g, { w });
    EXPECT_FALSE(HandleTrainHotkey(g, 'b'));      // thợ đang chọn: B vẫn là Build
    EXPECT_FALSE(HandleTrainHotkey(g, 'a'));      // và A vẫn là Attack-move
    EXPECT_FALSE(HandleTrainHotkey(g, 'c'));
    DeselectAll(g);
    EXPECT_FALSE(HandleTrainHotkey(g, 'b'));      // không chọn gì
    EXPECT_FALSE(HandleTrainHotkey(g, 'c'));
    EXPECT_EQ(g.Gold(Team::Player), 500);
}

TEST(TrainHotkeys, BStillStartsPlacementForAWorkerAndAStillArmsAttackMove) {
    GameState g = TrainGame();
    const EntityId w = SpawnAt(g, 100, 600, Team::Player, "Worker");
    SelectOnly(g, { w });
    ASSERT_FALSE(HandleTrainHotkey(g, 'b'));      // main.cpp rơi xuống HandleBuildKey
    HandleBuildKey(g);
    EXPECT_TRUE(g.placement.active);
    CancelPlacement(g);
    ASSERT_FALSE(HandleTrainHotkey(g, 'a'));      // rơi xuống HandleAttackMoveKey
    HandleAttackMoveKey(g);
    EXPECT_TRUE(g.attackMoveArmed);
}

TEST(TrainHotkeys, ABuildingThatCannotTrainThatKindOnlyNotifies) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    const int gold = g.Gold(Team::Player);
    SelectOnlyBuilding(g, TownhallId(g));
    g.noticeTimer = 0.0f;
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));       // Townhall chỉ huấn luyện thợ
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(HandleTrainHotkey(g, 'a'));
    EXPECT_EQ(QueueSize(g, TownhallId(g)), 0);
    SelectOnlyBuilding(g, barracks);
    g.noticeTimer = 0.0f;
    EXPECT_TRUE(HandleTrainHotkey(g, 'c'));       // Barracks không huấn luyện thợ
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_EQ(QueueSize(g, barracks), 0);
    EXPECT_EQ(g.Gold(Team::Player), gold);
}

TEST(TrainHotkeys, OtherKeysAreNotTrainKeys) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    EXPECT_FALSE(HandleTrainHotkey(g, 's'));
    EXPECT_FALSE(HandleTrainHotkey(g, 'd'));
    EXPECT_FALSE(HandleTrainHotkey(g, '1'));
    EXPECT_FALSE(HandleTrainHotkey(g, ' '));
    EXPECT_EQ(QueueSize(g, barracks), 0);
}

TEST(TrainHotkeys, IgnoredWhilePlacingSoABStillPickTheBuildingType) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    g.placement.active = true;                    // (thực tế đang đặt nhà thì có thợ được chọn; ở đây chỉ kiểm tra HandleTrainHotkey nhường chỗ)
    EXPECT_FALSE(HandleTrainHotkey(g, 'b'));
    EXPECT_FALSE(HandleTrainHotkey(g, 'a'));
    EXPECT_EQ(QueueSize(g, barracks), 0);
    EXPECT_TRUE(HandleBuildingHotkey(g, 'b'));
    EXPECT_EQ(g.placement.buildingType, 2);       // B = loại công trình thứ 3 (Barracks)
}

TEST(TrainHotkeys, AnUnfinishedBuildingDoesNotTrain) {
    GameState g = TrainGame();
    const EntityId f = Foundation(g, "Barracks", 8, 20).id;
    SelectOnlyBuilding(g, f);
    EXPECT_FALSE(HandleTrainHotkey(g, 'b'));
    EXPECT_TRUE(g.FindBuilding(f)->queue.empty());
}

TEST(TrainHotkeys, ASelectionOfSeveralBuildingsTrainsEachKindWhereItBelongs) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    g.FindBuilding(TownhallId(g))->selected = true;
    g.FindBuilding(barracks)->selected = true;
    EXPECT_TRUE(HandleTrainHotkey(g, 'c'));
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));
    EXPECT_TRUE(HandleTrainHotkey(g, 'a'));
    EXPECT_EQ(QueueSize(g, TownhallId(g)), 1);
    EXPECT_EQ(QueueSize(g, barracks), 2);
    EXPECT_EQ(QueuedType(g, TownhallId(g)), UnitIdx(g, "Worker"));
    EXPECT_EQ(QueuedType(g, barracks, 0), UnitIdx(g, "Soldier"));
    EXPECT_EQ(QueuedType(g, barracks, 1), UnitIdx(g, "Archer"));
}

TEST(TrainHotkeys, TwoBarracksShareTheWorkByShortestQueue) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    const EntityId second = Prebuilt(g, "Barracks", 8, 20).id;
    DeselectAll(g);
    g.FindBuilding(barracks)->selected = true;
    g.FindBuilding(second)->selected = true;
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));
    EXPECT_EQ(QueueSize(g, barracks), 1);
    EXPECT_EQ(QueueSize(g, second), 1);
}

TEST(TrainHotkeys, NotEnoughGoldJustNotifiesAndQueuesNothing) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    g.Gold(Team::Player) = 2;
    SelectOnlyBuilding(g, barracks);
    g.noticeTimer = 0.0f;
    EXPECT_TRUE(HandleTrainHotkey(g, 'b'));
    EXPECT_EQ(QueueSize(g, barracks), 0);
    EXPECT_EQ(g.Gold(Team::Player), 2);
    EXPECT_GT(g.noticeTimer, 0.0f);
}

TEST(TrainHotkeys, TheTrainButtonsShowTheRealKeys) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    HudLayout L = BuildHudLayout(g, kW, kH);
    const HudButton* soldier = FindButton(L, HudAction::Train, 0);
    const HudButton* archer = FindButton(L, HudAction::Train, 1);
    ASSERT_TRUE(soldier != nullptr && archer != nullptr);
    EXPECT_EQ(soldier->label, std::string("Soldier [B]"));
    EXPECT_EQ(soldier->sub, std::string("3g 30f 30w"));
    EXPECT_EQ(archer->label, std::string("Archer [A]"));
    EXPECT_EQ(archer->sub, std::string("3g 30f 30w"));

    SelectOnlyBuilding(g, TownhallId(g));
    L = BuildHudLayout(g, kW, kH);
    const HudButton* worker = FindButton(L, HudAction::Train, 0);
    ASSERT_TRUE(worker != nullptr);
    EXPECT_EQ(worker->label, std::string("Worker [C]"));
    EXPECT_EQ(worker->sub, std::string("3g 30f"));
}

TEST(TrainHotkeys, TheTrainButtonsStillWorkByClick) {
    EntityId barracks = kNoEntity;
    GameState g = TrainGame(&barracks);
    SelectOnlyBuilding(g, barracks);
    ASSERT_TRUE(ClickHud(g, HudAction::Train, 1));
    ASSERT_EQ(QueueSize(g, barracks), 1);
    EXPECT_EQ(QueuedType(g, barracks), UnitIdx(g, "Archer"));
}
