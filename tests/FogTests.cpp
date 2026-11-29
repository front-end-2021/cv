// Kiểm thử "Fog of war" (bước 5, game/Fog.*, cùng chỗ nối vào Orders / Ai / Render / Minimap / Simulation / World). Không cần cửa sổ / SDL thật. Gồm:
//   - tắt (mặc định) thì mọi truy vấn coi như thấy hết; bật mà lưới chưa dựng hoặc lệch bản đồ thì cũng coi như tắt, rồi tự dựng lại
//   - ResetFog dựng lưới toàn ô chưa khám phá; UpdateFog mở hình tròn quanh lính / công trình (kể cả móng) phe ta, bán kính tối thiểu một ô, lính chết và phe địch không cho tầm nhìn
//   - ô đã khám phá không bao giờ quay về chưa khám phá; ô hết được nhìn thì thành "đã khám phá"
//   - lính địch chỉ thấy khi đứng trên ô đang nhìn; công trình địch nhớ "đã từng thấy" (còn vẽ khi khuất); mỏ theo ô đã khám phá
//   - bấm chuột / lệnh phải chuột và tự chọn mục tiêu của lính phe ta không thấy kẻ địch khuất (AI địch vẫn thấy hết)
//   - StepSimulation tự cập nhật sương mù khi lính đi; InitializeWorld dựng lưới và mở sẵn tầm nhìn xuất phát; bật / tắt giữ phần đã khám phá
//   - minimap: BuildMinimapFog khít với từng ô, bản đồ lớn (ô nhỏ hơn 1 pixel) vẫn phủ đúng; vẽ không crash
//   - stress ngẫu nhiên so với bản tính vét cạn độc lập (hình tròn, trí nhớ, công trình địch đã thấy)
// Chạy: FogTests (thêm --gtest_filter=... để chọn). Số ván stress: biến môi trường FOG_STRESS_SCENARIOS (mặc định 40).
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "TileMap.h"
#include "game/Ai.h"
#include "game/Alerts.h"
#include "game/Construction.h"
#include "game/Fog.h"
#include "game/GameState.h"
#include "game/Hud.h"
#include "game/Minimap.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Render.h"
#include "game/Simulation.h"
#include "game/World.h"

namespace {
    struct Rng {
        std::uint32_t s;
        explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
        std::uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int Int(int lo, int hi) { return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1)); }
        float Float(float lo, float hi) { return lo + (hi - lo) * static_cast<float>(Next() % 100000u) / 100000.0f; }
        bool Chance(int percent) { return Int(1, 100) <= percent; }
    };

    constexpr float kTile = 64.0f;

    TileMap MakeOpenMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = kTile;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * kTile, (static_cast<float>(row) + 0.5f) * kTile }; }

    GameState MakeGame(int rows = 16, int cols = 24) {
        GameState g;
        g.map = MakeOpenMap(rows, cols);   // mặc định 1536 x 1024 px
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.economyActive = true;
        g.Gold(Team::Player) = 1000;
        return g;
    }

    EntityId SpawnAt(GameState& g, Waypoint p, Team team) {
        return g.AddUnit(p.x, p.y, team, g.unitTypes.DefaultIndexFor(team)).id;
    }
    Unit& U(GameState& g, EntityId id) { return *g.FindUnit(id); }

    void EnableFog(GameState& g) {
        g.fog.enabled = true;
        ResetFog(g);
    }

    // Trả về ID (không phải tham chiếu): AddBuilding kế tiếp làm tham chiếu Building cũ mất hiệu lực, nên lấy lại bằng B() khi cần dùng.
    EntityId PlaceNow(GameState& g, const char* type, int row, int col, Team team, bool prebuilt = true) {
        PlaceResult r = PlaceResult::Ok;
        Building* b = PlaceBuilding(g, g.buildingTypes.IndexOf(type), row, col, team, prebuilt, &r);
        EXPECT_TRUE(b != nullptr) << "place " << type << " at " << row << "," << col << ": " << DescribePlaceResult(r);
        return b ? b->id : kNoEntity;
    }
    Building& B(GameState& g, EntityId id) { return *g.FindBuilding(id); }

    void Teleport(Unit& u, Waypoint p) { u.x = p.x; u.y = p.y; }

    // Bản tính vét cạn độc lập với Fog.cpp: ô (row, col) nằm trong hình tròn của nguồn nào đó không (tính bằng double).
    // Trả về 1 = trong, 0 = ngoài, -1 = quá sát biên (hai cách làm tròn float có thể khác nhau: bỏ qua không so).
    struct Source { double x, y, r; };
    std::vector<Source> Sources(const GameState& g) {
        std::vector<Source> out;
        for (const auto& u : g.units) {
            if (u.team == Team::Player && u.IsAlive()) out.push_back({ u.x, u.y, std::max<double>(u.Vision, kTile) });
        }
        for (const auto& b : g.buildings) {
            if (b.team == Team::Player) out.push_back({ b.x, b.y, std::max<double>(b.Vision, kTile) });
        }
        return out;
    }
    int OracleVisible(const std::vector<Source>& src, int row, int col) {
        const double cx = (col + 0.5) * kTile, cy = (row + 0.5) * kTile;
        int verdict = 0;
        for (const auto& s : src) {
            const double d2 = (cx - s.x) * (cx - s.x) + (cy - s.y) * (cy - s.y);
            const double gap = d2 - s.r * s.r;
            if (std::abs(gap) < 1.0) { verdict = -1; continue; }
            if (gap < 0.0) return 1;
        }
        return verdict;
    }

    int Rank(FogState s) { return static_cast<int>(s); }
}

// ---------------------------------------------------------------------------
// Tắt / chưa dựng lưới: coi như thấy hết
// ---------------------------------------------------------------------------

TEST(Fog, DisabledByDefaultEverythingIsSeen) {
    GameState g = MakeGame();
    const EntityId enemy = SpawnAt(g, Center(8, 20), Team::Enemy);
    const EntityId ebId = PlaceNow(g, "House", 10, 10, Team::Enemy);
    const Building& eb = B(g, ebId);
    EXPECT_FALSE(g.fog.enabled);
    EXPECT_FALSE(FogActive(g));
    EXPECT_EQ(FogAtTile(g, 0, 0), FogState::Visible);
    EXPECT_EQ(FogAtTile(g, -5, 99), FogState::Visible);
    EXPECT_TRUE(IsTileVisible(g, 3, 3));
    EXPECT_TRUE(IsTileExplored(g, 3, 3));
    EXPECT_TRUE(IsPointVisible(g, 1.0f, 1.0f));
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, enemy)));
    EXPECT_TRUE(IsBuildingVisibleToPlayer(g, eb));
    EXPECT_TRUE(IsFootprintExplored(g, eb.fp));
    EXPECT_TRUE(IsFootprintVisible(g, eb.fp));
    UpdateFog(g);                                   // không làm gì
    EXPECT_TRUE(g.fog.cells.empty());
    MinimapView v = MakeMinimapView(g.map, 0.0f, 0.0f, 176.0f, 116.0f);
    EXPECT_TRUE(BuildMinimapFog(g, v).empty());
}

TEST(Fog, EnabledButGridMissingBehavesAsOffUntilUpdated) {
    GameState g = MakeGame();
    const EntityId enemy = SpawnAt(g, Center(8, 20), Team::Enemy);
    SpawnAt(g, Center(8, 2), Team::Player);
    g.fog.enabled = true;                            // chưa ResetFog: chưa có lưới
    EXPECT_FALSE(FogActive(g));
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, enemy)));
    UpdateFog(g);                                    // tự dựng lưới
    EXPECT_TRUE(FogActive(g));
    EXPECT_EQ(g.fog.rows, 16);
    EXPECT_EQ(g.fog.cols, 24);
    EXPECT_FALSE(IsUnitVisibleToPlayer(g, U(g, enemy)));
}

TEST(Fog, ResetBuildsAnUnexploredGridMatchingTheMap) {
    GameState g = MakeGame();
    EnableFog(g);                                    // không có lính nào: không ô nào được mở
    ASSERT_TRUE(FogActive(g));
    EXPECT_EQ(g.fog.cells.size(), static_cast<size_t>(16 * 24));
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) EXPECT_EQ(FogAtTile(g, row, col), FogState::Unexplored);
    }
    EXPECT_FALSE(IsTileExplored(g, 0, 0));
    EXPECT_EQ(FogAtTile(g, -1, 0), FogState::Unexplored);        // ngoài bản đồ
    EXPECT_EQ(FogAtTile(g, 0, 24), FogState::Unexplored);
    EXPECT_FALSE(IsPointVisible(g, -10.0f, 10.0f));
    EXPECT_FALSE(IsPointVisible(g, 99999.0f, 10.0f));
}

TEST(Fog, EmptyMapIsHandled) {
    GameState g;
    g.fog.enabled = true;
    ResetFog(g);
    UpdateFog(g);
    EXPECT_FALSE(FogActive(g));
    EXPECT_TRUE(g.fog.cells.empty());
    EXPECT_EQ(FogAtTile(g, 0, 0), FogState::Visible);
}

// ---------------------------------------------------------------------------
// Tầm nhìn
// ---------------------------------------------------------------------------

TEST(FogVision, AUnitOpensADiscOfItsVisionRadius) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, Center(8, 12), Team::Player);
    EnableFog(g);
    const float r = U(g, id).Vision / kTile;         // bán kính tính bằng ô; lính đứng đúng tâm ô nên phép thử chính xác
    ASSERT_GT(r, 1.0f);
    int visible = 0;
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) {
            const float d2 = static_cast<float>((row - 8) * (row - 8) + (col - 12) * (col - 12));
            const bool inside = d2 <= r * r;
            EXPECT_EQ(IsTileVisible(g, row, col), inside) << "tile " << row << "," << col;
            if (!inside) { EXPECT_EQ(FogAtTile(g, row, col), FogState::Unexplored); }
            visible += inside ? 1 : 0;
        }
    }
    EXPECT_GT(visible, 20);
}

TEST(FogVision, TheTileUnderAUnitIsAlwaysVisibleEvenWithZeroVision) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, { 12.0f * kTile + 1.0f, 8.0f * kTile + 1.0f }, Team::Player);   // sát góc ô
    U(g, id).Vision = 0.0f;
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 8, 12));
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, id)));
    EXPECT_FALSE(IsTileVisible(g, 8, 14));           // cách hai ô: ngoài bán kính tối thiểu (một ô)
    EXPECT_FALSE(IsTileVisible(g, 10, 12));
}

TEST(FogVision, AHugeVisionRadiusRevealsTheWholeMapWithoutOverflow) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, Center(8, 12), Team::Player);
    U(g, id).Vision = 1e30f;
    EnableFog(g);
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) EXPECT_TRUE(IsTileVisible(g, row, col));
    }
}

TEST(FogVision, AUnitAtTheMapEdgeOnlyRevealsInsideTheMap) {
    GameState g = MakeGame();
    SpawnAt(g, { 1.0f, 1.0f }, Team::Player);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 0, 0));
    EXPECT_TRUE(IsTileVisible(g, 3, 3));
    EXPECT_FALSE(IsTileVisible(g, 15, 23));
}

TEST(FogVision, DeadUnitsAndEnemiesGiveNoVision) {
    GameState g = MakeGame();
    const EntityId dead = SpawnAt(g, Center(3, 3), Team::Player);
    SpawnAt(g, Center(12, 20), Team::Enemy);
    U(g, dead).HpValue = 0;
    EnableFog(g);
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) EXPECT_EQ(FogAtTile(g, row, col), FogState::Unexplored) << row << "," << col;
    }
}

TEST(FogVision, PlayerBuildingsRevealIncludingFoundations) {
    GameState g = MakeGame();
    PlaceNow(g, "Townhall", 2, 2, Team::Player);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 3, 3));
    EXPECT_FALSE(IsTileVisible(g, 12, 20));

    const EntityId foundation = PlaceNow(g, "House", 12, 20, Team::Player, false);   // móng đang xây cũng cho tầm nhìn
    ASSERT_FALSE(B(g, foundation).complete);
    UpdateFog(g);
    EXPECT_TRUE(IsTileVisible(g, 12, 20));
    EXPECT_TRUE(IsTileVisible(g, 3, 3));
}

TEST(FogVision, EnemyBuildingsGiveNoVision) {
    GameState g = MakeGame();
    PlaceNow(g, "House", 8, 8, Team::Enemy);
    EnableFog(g);
    EXPECT_FALSE(IsTileExplored(g, 8, 8));
}

// ---------------------------------------------------------------------------
// Trí nhớ: ô đã khám phá
// ---------------------------------------------------------------------------

TEST(FogMemory, LeavingAnAreaTurnsItExploredNotUnexplored) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    std::vector<FogState> before = g.fog.cells;
    Teleport(U(g, id), Center(8, 20));
    UpdateFog(g);
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) {
            const FogState was = before[static_cast<size_t>(row) * 24 + static_cast<size_t>(col)];
            const FogState now = FogAtTile(g, row, col);
            if (was != FogState::Unexplored) { EXPECT_NE(now, FogState::Unexplored) << row << "," << col; }
            if (was == FogState::Visible && now != FogState::Visible) { EXPECT_EQ(now, FogState::Explored); }
        }
    }
    EXPECT_EQ(FogAtTile(g, 8, 2), FogState::Explored);       // chỗ cũ: nhớ nhưng không còn thấy
    EXPECT_EQ(FogAtTile(g, 8, 20), FogState::Visible);       // chỗ mới
    EXPECT_TRUE(IsTileExplored(g, 8, 2));
    EXPECT_FALSE(IsTileVisible(g, 8, 2));
}

TEST(FogMemory, ResetForgetsEverythingAndRevealsTheStartAgain) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    Teleport(U(g, id), Center(8, 20));
    UpdateFog(g);
    ASSERT_EQ(FogAtTile(g, 8, 2), FogState::Explored);
    ResetFog(g);
    EXPECT_EQ(FogAtTile(g, 8, 2), FogState::Unexplored);
    EXPECT_EQ(FogAtTile(g, 8, 20), FogState::Visible);
}

TEST(FogMemory, ToggleKeepsWhatWasExplored) {
    GameState g = MakeGame();
    const EntityId id = SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    Teleport(U(g, id), Center(8, 20));
    UpdateFog(g);
    SetFogEnabled(g, false);
    EXPECT_FALSE(FogActive(g));
    EXPECT_TRUE(IsTileVisible(g, 0, 0));                     // tắt: thấy hết
    SetFogEnabled(g, true);
    EXPECT_TRUE(FogActive(g));
    EXPECT_EQ(FogAtTile(g, 8, 2), FogState::Explored);       // phần đã khám phá còn nguyên
    EXPECT_EQ(FogAtTile(g, 8, 20), FogState::Visible);
    EXPECT_EQ(FogAtTile(g, 0, 10), FogState::Unexplored);
}

TEST(FogMemory, ChangingTheMapSizeRebuildsTheGridInsteadOfOverrunning) {
    GameState g = MakeGame();
    SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    ASSERT_TRUE(FogActive(g));
    g.map = MakeOpenMap(20, 30);                             // bản đồ đổi cỡ mà chưa ResetFog
    EXPECT_FALSE(FogActive(g));
    EXPECT_EQ(FogAtTile(g, 19, 29), FogState::Visible);      // lưới cũ không được dùng nên coi như tắt
    UpdateFog(g);
    EXPECT_TRUE(FogActive(g));
    EXPECT_EQ(g.fog.rows, 20);
    EXPECT_EQ(g.fog.cols, 30);
    EXPECT_EQ(g.fog.cells.size(), static_cast<size_t>(20 * 30));
    EXPECT_EQ(FogAtTile(g, 19, 29), FogState::Unexplored);
}

// ---------------------------------------------------------------------------
// Thấy / không thấy: lính địch, công trình địch, mỏ
// ---------------------------------------------------------------------------

TEST(FogEntities, EnemyUnitsAreSeenOnlyOnVisibleTiles) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId near = SpawnAt(g, Center(8, 4), Team::Enemy);
    const EntityId far = SpawnAt(g, Center(8, 10), Team::Enemy);
    EnableFog(g);
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, me)));
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, near)));
    EXPECT_FALSE(IsUnitVisibleToPlayer(g, U(g, far)));

    Teleport(U(g, me), Center(8, 12));                        // đi xa khỏi kẻ gần, lại gần kẻ xa
    UpdateFog(g);
    EXPECT_FALSE(IsUnitVisibleToPlayer(g, U(g, near)));       // tile nhớ nhưng không còn thấy: không thấy lính
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, far)));
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, me)));          // lính phe ta luôn thấy

    g.fog.enabled = false;
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, near)));        // tắt sương mù: thấy hết
}

TEST(FogEntities, EnemyBuildingsAreRememberedOnceSeen) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId seenId = PlaceNow(g, "House", 8, 5, Team::Enemy);
    const EntityId hiddenId = PlaceNow(g, "House", 12, 20, Team::Enemy);
    const EntityId mineId = PlaceNow(g, "House", 1, 20, Team::Player);
    const Building& seen = B(g, seenId);
    const Building& hidden = B(g, hiddenId);
    const Building& mine = B(g, mineId);
    EnableFog(g);
    EXPECT_TRUE(seen.seenByPlayer);
    EXPECT_TRUE(IsBuildingVisibleToPlayer(g, seen));
    EXPECT_FALSE(hidden.seenByPlayer);
    EXPECT_FALSE(IsBuildingVisibleToPlayer(g, hidden));
    EXPECT_TRUE(IsBuildingVisibleToPlayer(g, mine));           // công trình phe ta luôn có

    Teleport(U(g, me), Center(1, 20));                         // đi hẳn khỏi tầm nhìn của nhà địch thứ nhất
    UpdateFog(g);
    EXPECT_FALSE(IsFootprintVisible(g, seen.fp));
    EXPECT_TRUE(IsFootprintExplored(g, seen.fp));
    EXPECT_TRUE(IsBuildingVisibleToPlayer(g, seen));           // vẫn nhớ
    EXPECT_FALSE(IsBuildingVisibleToPlayer(g, hidden));        // chưa từng thấy

    ResetFog(g);                                               // ván mới: quên hết
    EXPECT_FALSE(IsBuildingVisibleToPlayer(g, seen));
}

TEST(FogEntities, AnyFootprintTileSeenCountsAsSeeing) {
    GameState g = MakeGame();
    SpawnAt(g, Center(2, 2), Team::Player);
    const EntityId bigId = PlaceNow(g, "Townhall", 2, 7, Team::Enemy);      // chỉ ô cạnh trái nằm trong tầm nhìn (5 ô từ tâm lính)
    const Building& big = B(g, bigId);
    ASSERT_GE(big.fp.w, 2);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, big.fp.row, big.fp.col));
    EXPECT_FALSE(IsTileVisible(g, big.fp.row, big.fp.col + big.fp.w - 1));
    EXPECT_TRUE(IsFootprintVisible(g, big.fp));
    EXPECT_TRUE(big.seenByPlayer);
}

TEST(FogEntities, MinesFollowExploredTiles) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(12, 20), Team::Player);
    ResourceNode& mine = g.AddResource(3, 3, 1000);
    EnableFog(g);
    EXPECT_FALSE(IsFootprintExplored(g, mine.fp));
    EXPECT_FALSE(IsFootprintVisible(g, mine.fp));

    Teleport(U(g, me), Center(4, 5));
    UpdateFog(g);
    EXPECT_TRUE(IsFootprintExplored(g, mine.fp));
    EXPECT_TRUE(IsFootprintVisible(g, mine.fp));

    Teleport(U(g, me), Center(12, 20));
    UpdateFog(g);
    EXPECT_TRUE(IsFootprintExplored(g, mine.fp));              // đã biết có mỏ ở đó
    EXPECT_FALSE(IsFootprintVisible(g, mine.fp));
}

// ---------------------------------------------------------------------------
// Lệnh và tự chọn mục tiêu
// ---------------------------------------------------------------------------

TEST(FogOrders, YouCannotClickAnEnemyYouCannotSee) {
    GameState g = MakeGame();
    SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId visible = SpawnAt(g, Center(8, 4), Team::Enemy);
    const EntityId hidden = SpawnAt(g, Center(8, 10), Team::Enemy);
    EnableFog(g);
    Unit* a = FindEnemyAt(g, U(g, visible).x, U(g, visible).y);
    ASSERT_TRUE(a != nullptr);
    EXPECT_EQ(a->id, visible);
    EXPECT_TRUE(FindEnemyAt(g, U(g, hidden).x, U(g, hidden).y) == nullptr);

    g.fog.enabled = false;                                     // tắt sương mù: bấm trúng được như cũ
    Unit* b = FindEnemyAt(g, U(g, hidden).x, U(g, hidden).y);
    ASSERT_TRUE(b != nullptr);
    EXPECT_EQ(b->id, hidden);
}

TEST(FogOrders, RightClickOnAHiddenEnemyJustMoves) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId visible = SpawnAt(g, Center(8, 4), Team::Enemy);
    const EntityId hidden = SpawnAt(g, Center(8, 10), Team::Enemy);
    U(g, me).selected = true;
    EnableFog(g);

    IssueSmartOrder(g, U(g, hidden).x, U(g, hidden).y);
    EXPECT_FALSE(U(g, me).HasTarget());                        // chỉ là lệnh đi tới chỗ đó, không khóa mục tiêu

    IssueSmartOrder(g, U(g, visible).x, U(g, visible).y);
    EXPECT_TRUE(U(g, me).HasTarget());
    EXPECT_EQ(U(g, me).attackTargetId, visible);
}

TEST(FogOrders, PlayerUnitsDoNotAutoTargetWhatTheyCannotSeeButEnemiesStillSeeThem) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId foe = SpawnAt(g, { Center(8, 2).x + 150.0f, Center(8, 2).y }, Team::Enemy);   // cách 150px: trong tầm phát hiện 192
    U(g, me).Vision = 0.0f;                                     // tầm nhìn bị đặt nhỏ hơn tầm phát hiện: kẻ địch ở ô thứ hai không được thấy
    EnableFog(g);
    ASSERT_FALSE(IsUnitVisibleToPlayer(g, U(g, foe)));

    EXPECT_TRUE(FindNearestFoe(g, U(g, me), 192.0f) == nullptr);
    Unit* seesMe = FindNearestFoe(g, U(g, foe), 192.0f);        // AI địch không bị sương mù
    ASSERT_TRUE(seesMe != nullptr);
    EXPECT_EQ(seesMe->id, me);

    g.fog.enabled = false;
    Unit* now = FindNearestFoe(g, U(g, me), 192.0f);
    ASSERT_TRUE(now != nullptr);
    EXPECT_EQ(now->id, foe);
}

TEST(FogOrders, FindFoeInReachAlsoRespectsTheFog) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    const EntityId foe = SpawnAt(g, { Center(8, 2).x + 300.0f, Center(8, 2).y }, Team::Enemy);
    U(g, me).Vision = 0.0f;
    U(g, me).Range = 500.0f;                                    // đánh tới được kẻ ở xa, nhưng không nhìn thấy nó
    ASSERT_TRUE(U(g, me).InAttackRange(U(g, foe)));
    EnableFog(g);
    ASSERT_FALSE(IsUnitVisibleToPlayer(g, U(g, foe)));
    EXPECT_TRUE(FindFoeInReach(g, U(g, me)) == nullptr);
    g.fog.enabled = false;
    EXPECT_TRUE(FindFoeInReach(g, U(g, me)) != nullptr);
}

// ---------------------------------------------------------------------------
// Mô phỏng và ván mới
// ---------------------------------------------------------------------------

TEST(FogSimulation, StepSimulationKeepsTheFogCurrent) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    Teleport(U(g, me), Center(8, 20));
    StepSimulation(g, kTickDt);                                 // không gọi UpdateFog bằng tay
    EXPECT_EQ(FogAtTile(g, 8, 20), FogState::Visible);
    EXPECT_EQ(FogAtTile(g, 8, 2), FogState::Explored);
}

TEST(FogSimulation, WalkingUnitExploresTheRowItCrosses) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    EnableFog(g);
    OrderMoveTo(g, U(g, me), Center(8, 20).x, Center(8, 20).y);
    for (int i = 0; i < 1500; ++i) {
        StepSimulation(g, kTickDt);
        if (std::hypot(U(g, me).x - Center(8, 20).x, U(g, me).y - Center(8, 20).y) < 12.0f) break;
    }
    ASSERT_LT(std::hypot(U(g, me).x - Center(8, 20).x, U(g, me).y - Center(8, 20).y), 12.0f);
    for (int col = 0; col <= 23; ++col) EXPECT_TRUE(IsTileExplored(g, 8, col)) << "col " << col;
    EXPECT_FALSE(IsTileExplored(g, 0, 10));                     // chưa đi qua gần
    EXPECT_TRUE(IsTileVisible(g, 8, 20));
    EXPECT_FALSE(IsTileVisible(g, 8, 4));
}

TEST(FogSimulation, ADeadUnitStopsRevealing) {
    GameState g = MakeGame();
    const EntityId me = SpawnAt(g, Center(8, 2), Team::Player);
    SpawnAt(g, Center(8, 20), Team::Player);                    // một lính khác còn sống ở chỗ xa
    EnableFog(g);
    ASSERT_TRUE(IsTileVisible(g, 8, 2));
    U(g, me).HpValue = 0;
    StepSimulation(g, kTickDt);
    EXPECT_FALSE(IsTileVisible(g, 8, 2));
    EXPECT_TRUE(IsTileExplored(g, 8, 2));
}

TEST(FogWorld, InitializeWorldBuildsTheGridAndOpensTheStartingView) {
    GameState g = MakeGame();
    g.map.spawns = { { Center(2, 2), "" } };
    g.map.enemySpawns = { { Center(12, 20), "" } };
    g.fog.enabled = true;
    InitializeWorld(g);
    ASSERT_TRUE(FogActive(g));
    EXPECT_TRUE(g.fog.enabled);                                 // cờ bật / tắt giữ nguyên
    EXPECT_TRUE(IsTileVisible(g, 2, 2));                        // khung hình đầu tiên đã thấy quanh lính xuất phát
    EXPECT_FALSE(IsTileExplored(g, 12, 20));
    for (const auto& u : g.units) {
        if (u.team == Team::Enemy) { EXPECT_FALSE(IsUnitVisibleToPlayer(g, u)); }
        else { EXPECT_TRUE(IsUnitVisibleToPlayer(g, u)); }
    }

    g.map = MakeOpenMap(10, 12);                                // ván mới trên bản đồ khác cỡ
    g.map.spawns = { { Center(5, 5), "" } };
    InitializeWorld(g);
    EXPECT_EQ(g.fog.rows, 10);
    EXPECT_EQ(g.fog.cols, 12);
    EXPECT_TRUE(IsTileVisible(g, 5, 5));
    EXPECT_EQ(FogAtTile(g, 0, 11), FogState::Unexplored);       // không còn dấu vết của ván trước
}

TEST(FogWorld, InitializeWorldLeavesAFogThatIsOffAlone) {
    GameState g = MakeGame();
    g.map.spawns = { { Center(2, 2), "" } };
    g.map.enemySpawns = { { Center(12, 20), "" } };
    InitializeWorld(g);
    EXPECT_FALSE(g.fog.enabled);
    EXPECT_FALSE(FogActive(g));
    for (const auto& u : g.units) EXPECT_TRUE(IsUnitVisibleToPlayer(g, u));
}

// ---------------------------------------------------------------------------
// Minimap
// ---------------------------------------------------------------------------

namespace {
    bool Contains(const SDL_FRect& r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
}

TEST(FogMinimap, EveryNonVisibleTileIsCoveredExactlyOnceWithItsOwnState) {
    GameState g = MakeGame();
    SpawnAt(g, Center(8, 12), Team::Player);
    const EntityId wanderer = SpawnAt(g, Center(2, 2), Team::Player);
    EnableFog(g);
    Teleport(U(g, wanderer), Center(13, 20));
    UpdateFog(g);                                               // có đủ ba trạng thái
    const MinimapView v = MakeMinimapView(g.map, 10.0f, 500.0f, 240.0f, 160.0f);
    const std::vector<MinimapFogCell> cells = BuildMinimapFog(g, v);
    ASSERT_FALSE(cells.empty());
    int seen[3] = { 0, 0, 0 };
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) {
            const SDL_FPoint p = WorldToMinimap(v, Center(row, col).x, Center(row, col).y);
            int hits = 0;
            FogState state = FogState::Visible;
            for (const auto& c : cells) {
                if (Contains(c.rect, p.x, p.y)) { ++hits; state = c.state; }
            }
            const FogState expected = FogAtTile(g, row, col);
            ++seen[Rank(expected)];
            if (expected == FogState::Visible) { EXPECT_EQ(hits, 0) << row << "," << col; }
            else {
                EXPECT_EQ(hits, 1) << row << "," << col;
                EXPECT_EQ(state, expected) << row << "," << col;
            }
        }
    }
    EXPECT_GT(seen[0], 0);
    EXPECT_GT(seen[1], 0);
    EXPECT_GT(seen[2], 0);
}

TEST(FogMinimap, AllUnexploredCoversTheWholeBoxEvenWhenTilesAreTinyOnTheMinimap) {
    GameState g = MakeGame(300, 300);                           // 300 x 300 ô trên khung 176 x 116: mỗi ô nhỏ hơn 1 pixel
    EnableFog(g);
    const MinimapView v = MakeMinimapView(g.map, 4.0f, 4.0f, 176.0f, 116.0f);
    const std::vector<MinimapFogCell> cells = BuildMinimapFog(g, v);
    ASSERT_FALSE(cells.empty());
    double area = 0.0;
    for (const auto& c : cells) {
        EXPECT_EQ(c.state, FogState::Unexplored);
        EXPECT_GE(c.rect.x, v.rect.x - 1e-3f);
        EXPECT_GE(c.rect.y, v.rect.y - 1e-3f);
        EXPECT_LE(c.rect.x + c.rect.w, v.rect.x + v.rect.w + 1e-3f);
        EXPECT_LE(c.rect.y + c.rect.h, v.rect.y + v.rect.h + 1e-3f);
        area += static_cast<double>(c.rect.w) * static_cast<double>(c.rect.h);
    }
    EXPECT_NEAR(area, static_cast<double>(v.rect.w) * static_cast<double>(v.rect.h), 0.5);
    EXPECT_LE(cells.size(), static_cast<size_t>(v.rect.w * v.rect.h));
}

TEST(FogMinimap, FogCellsDoNotOverlapOnABigMap) {
    GameState g = MakeGame(120, 160);
    Rng rng(4242);
    for (int i = 0; i < 6; ++i) SpawnAt(g, Center(rng.Int(0, 119), rng.Int(0, 159)), Team::Player);
    EnableFog(g);
    const MinimapView v = MakeMinimapView(g.map, 0.0f, 0.0f, 176.0f, 116.0f);
    const std::vector<MinimapFogCell> cells = BuildMinimapFog(g, v);
    const int W = static_cast<int>(std::ceil(v.rect.w)) + 2, H = static_cast<int>(std::ceil(v.rect.h)) + 2;
    std::vector<int> cover(static_cast<size_t>(W) * static_cast<size_t>(H), 0);
    for (const auto& c : cells) {
        for (int y = static_cast<int>(std::floor(c.rect.y)); y < static_cast<int>(std::floor(c.rect.y + c.rect.h)); ++y) {
            for (int x = static_cast<int>(std::floor(c.rect.x)); x < static_cast<int>(std::floor(c.rect.x + c.rect.w)); ++x) {
                ASSERT_TRUE(x >= 0 && y >= 0 && x < W && y < H);
                ++cover[static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x)];
            }
        }
    }
    for (int n : cover) ASSERT_LE(n, 1);
}

TEST(FogMinimap, FogLayerFitsTheTerrainLayerEdgeForEdge) {
    GameState g = MakeGame();
    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 24; ++col) g.map.data[static_cast<size_t>(row) * 24 + static_cast<size_t>(col)] = ((row + col) % 2) ? Tile::Grass : Tile::Water;   // bàn cờ: mỗi hình địa hình đúng một ô
    }
    SpawnAt(g, Center(8, 12), Team::Player);
    EnableFog(g);
    const MinimapView v = MakeMinimapView(g.map, 0.0f, 0.0f, 176.0f, 116.0f);
    const auto terrain = BuildMinimapTerrain(g.map, v);
    ASSERT_EQ(terrain.size(), static_cast<size_t>(16 * 24));
    const auto fog = BuildMinimapFog(g, v);
    ASSERT_FALSE(fog.empty());
    // Mỗi hình sương mù là hợp của các hình địa hình liền nhau trên một hàng: cạnh trái trùng cạnh trái của một hình, cạnh phải trùng cạnh phải của một hình, cùng cạnh trên và dưới.
    for (const auto& f : fog) {
        bool leftOk = false, rightOk = false;
        for (const auto& t : terrain) {
            if (t.rect.y != f.rect.y || t.rect.h != f.rect.h) continue;
            if (t.rect.x == f.rect.x) leftOk = true;
            if (t.rect.x + t.rect.w == f.rect.x + f.rect.w) rightOk = true;
        }
        EXPECT_TRUE(leftOk && rightOk) << "fog cell at " << f.rect.x << "," << f.rect.y;
    }
}

TEST(FogMinimap, HiddenMinimapOrInactiveFogGivesNothing) {
    GameState g = MakeGame();
    EnableFog(g);
    MinimapView v = MakeMinimapView(g.map, 0.0f, 0.0f, 176.0f, 116.0f);
    EXPECT_FALSE(BuildMinimapFog(g, v).empty());
    v.visible = false;
    EXPECT_TRUE(BuildMinimapFog(g, v).empty());
    v.visible = true;
    g.fog.enabled = false;
    EXPECT_TRUE(BuildMinimapFog(g, v).empty());
}

// ---------------------------------------------------------------------------
// Vẽ không crash (renderer rỗng)
// ---------------------------------------------------------------------------

TEST(FogRender, DrawingWithFogNeverCrashes) {
    GameState g = MakeGame();
    SpawnAt(g, Center(8, 2), Team::Player);
    SpawnAt(g, Center(8, 4), Team::Enemy);
    SpawnAt(g, Center(12, 20), Team::Enemy);
    PlaceNow(g, "House", 8, 6, Team::Enemy);
    PlaceNow(g, "Barracks", 12, 10, Team::Enemy);
    g.AddResource(3, 3, 500);
    EnableFog(g);
    RegisterAttackAlert(g, Center(8, 2).x, Center(8, 2).y, false);
    g.camera.bottomInset = kHudPanelHeight;
    const int sizes[][2] = { { 1280, 720 }, { 800, 600 }, { 320, 200 }, { 100, 100 }, { 1920, 1080 }, { 64, 40 } };
    for (const auto& s : sizes) {
        for (float cx : { 0.0f, 100.0f, 300.0f, 5000.0f, -200.0f }) {
            for (float cy : { 0.0f, 80.0f, 400.0f, 5000.0f, -200.0f }) {
                g.camera.x = cx;
                g.camera.y = cy;
                RenderGame(nullptr, g, s[0], s[1]);
            }
        }
    }
    g.debugMode = true;
    RenderGame(nullptr, g, 1280, 720);
    g.attackMoveArmed = true;
    RenderGame(nullptr, g, 1280, 720);
    DrawMinimap(nullptr, g, HudMinimapView(g, 1280, 720), 1280, 720);
    SUCCEED();
}

// ---------------------------------------------------------------------------
// Stress: so với bản tính vét cạn độc lập
// ---------------------------------------------------------------------------

TEST(FogStress, RandomScenariosMatchTheBruteForceOracle) {
    const char* env = std::getenv("FOG_STRESS_SCENARIOS");
    const int scenarios = env ? std::max(1, std::atoi(env)) : 40;
    for (int sc = 0; sc < scenarios; ++sc) {
        Rng rng(static_cast<std::uint32_t>(1000 + sc * 97));
        const int rows = rng.Int(6, 30), cols = rng.Int(6, 30);
        GameState g = MakeGame(rows, cols);
        std::vector<EntityId> players, enemies;
        for (int i = rng.Int(1, 8); i > 0; --i) {
            const EntityId id = SpawnAt(g, { rng.Float(1.0f, cols * kTile - 1.0f), rng.Float(1.0f, rows * kTile - 1.0f) }, Team::Player);
            U(g, id).Vision = rng.Chance(25) ? rng.Float(0.0f, 200.0f) : rng.Float(100.0f, 450.0f);
            players.push_back(id);
        }
        for (int i = rng.Int(0, 8); i > 0; --i) enemies.push_back(SpawnAt(g, { rng.Float(1.0f, cols * kTile - 1.0f), rng.Float(1.0f, rows * kTile - 1.0f) }, Team::Enemy));
        for (int i = rng.Int(0, 4); i > 0; --i) {
            PlaceResult r;
            PlaceBuilding(g, g.buildingTypes.IndexOf("House"), rng.Int(0, rows - 3), rng.Int(0, cols - 3), rng.Chance(30) ? Team::Player : Team::Enemy, true, &r);
        }
        EnableFog(g);

        // Trí nhớ theo dõi từ trạng thái ngay sau EnableFog (ResetFog đã mở tầm nhìn ban đầu).
        std::vector<char> everVisible(static_cast<size_t>(rows) * static_cast<size_t>(cols), 0);
        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < cols; ++col) {
                if (IsTileVisible(g, row, col)) { everVisible[static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col)] = 1; }
            }
        }
        std::vector<char> buildingEverSeen(g.buildings.size(), 0);
        for (size_t i = 0; i < g.buildings.size(); ++i) {
            if (g.buildings[i].team != Team::Player && IsFootprintVisible(g, g.buildings[i].fp)) { buildingEverSeen[i] = 1; }
        }
        for (int step = 0; step < 60; ++step) {
            // Lính đi chỗ khác (dịch chuyển), có khi chết; lính địch cũng dịch chuyển.
            for (EntityId id : players) {
                Unit* u = g.FindUnit(id);
                if (!u) continue;
                if (rng.Chance(40)) Teleport(*u, { rng.Float(1.0f, cols * kTile - 1.0f), rng.Float(1.0f, rows * kTile - 1.0f) });
                if (rng.Chance(2)) u->HpValue = 0;
            }
            for (EntityId id : enemies) {
                Unit* u = g.FindUnit(id);
                if (u && rng.Chance(40)) Teleport(*u, { rng.Float(1.0f, cols * kTile - 1.0f), rng.Float(1.0f, rows * kTile - 1.0f) });
            }
            UpdateFog(g);
            ASSERT_TRUE(FogActive(g));

            const std::vector<Source> src = Sources(g);
            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < cols; ++col) {
                    const FogState st = FogAtTile(g, row, col);
                    const int want = OracleVisible(src, row, col);
                    if (want == 1) { ASSERT_EQ(st, FogState::Visible) << "sc " << sc << " step " << step << " tile " << row << "," << col; }
                    if (want == 0) { ASSERT_NE(st, FogState::Visible) << "sc " << sc << " step " << step << " tile " << row << "," << col; }
                    char& ever = everVisible[static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col)];
                    if (st == FogState::Visible) { ever = 1; }
                    ASSERT_EQ(st != FogState::Unexplored, ever != 0) << "memory sc " << sc << " step " << step << " tile " << row << "," << col;
                }
            }
            // Lính phe ta còn sống luôn thấy mình; lính địch thấy được khi và chỉ khi đứng trên ô đang nhìn.
            for (const auto& u : g.units) {
                if (u.team == Team::Player) {
                    ASSERT_TRUE(IsUnitVisibleToPlayer(g, u));
                    if (u.IsAlive()) { ASSERT_TRUE(IsPointVisible(g, u.x, u.y)); }
                }
                else {
                    ASSERT_EQ(IsUnitVisibleToPlayer(g, u), IsTileVisible(g, static_cast<int>(std::floor(u.y / kTile)), static_cast<int>(std::floor(u.x / kTile))));
                }
            }
            // Công trình địch: đã từng có ô nào của nó được nhìn thấy thì còn được vẽ, và ngược lại.
            for (size_t i = 0; i < g.buildings.size(); ++i) {
                const Building& b = g.buildings[i];
                if (b.team == Team::Player) { ASSERT_TRUE(IsBuildingVisibleToPlayer(g, b)); continue; }
                if (IsFootprintVisible(g, b.fp)) { buildingEverSeen[i] = 1; }
                ASSERT_EQ(IsBuildingVisibleToPlayer(g, b), buildingEverSeen[i] != 0) << "sc " << sc << " step " << step << " building " << i;
            }
        }
    }
}

TEST(FogStress, SimulationRunsKeepEveryLivingPlayerUnitVisible) {
    const char* env = std::getenv("FOG_STRESS_SCENARIOS");
    const int scenarios = env ? std::max(1, std::atoi(env)) / 4 + 1 : 10;
    for (int sc = 0; sc < scenarios; ++sc) {
        Rng rng(static_cast<std::uint32_t>(31337 + sc * 13));
        GameState g = MakeGame(20, 28);
        for (int i = 0; i < 6; ++i) SpawnAt(g, { rng.Float(100.0f, 800.0f), rng.Float(100.0f, 800.0f) }, Team::Player);
        for (int i = 0; i < 6; ++i) SpawnAt(g, { rng.Float(900.0f, 1700.0f), rng.Float(300.0f, 1200.0f) }, Team::Enemy);
        EnableFog(g);
        for (int tick = 0; tick < 450; ++tick) {
            if (tick % 90 == 0) {
                for (auto& u : g.units) {
                    if (u.team == Team::Player && u.IsAlive()) OrderMoveTo(g, u, rng.Float(50.0f, 1700.0f), rng.Float(50.0f, 1200.0f));
                }
            }
            StepSimulation(g, kTickDt);
            for (const auto& u : g.units) {
                if (u.team == Team::Player && u.IsAlive()) { ASSERT_TRUE(IsPointVisible(g, u.x, u.y)) << "sc " << sc << " tick " << tick; }
            }
            ASSERT_EQ(g.fog.cells.size(), static_cast<size_t>(g.map.rows) * static_cast<size_t>(g.map.cols));
        }
    }
}
