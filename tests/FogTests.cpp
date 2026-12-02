// Kiểm thử "Fog of war" (bước 5, game/Fog.*, cùng chỗ nối vào Orders / Ai / Render / Minimap / Simulation / World). Không cần cửa sổ / SDL thật. Gồm:
//   - tắt (mặc định) thì mọi truy vấn coi như thấy hết; bật mà lưới chưa dựng hoặc lệch bản đồ thì cũng coi như tắt, rồi tự dựng lại
//   - ResetFog dựng lưới toàn ô chưa khám phá; UpdateFog mở hình tròn quanh lính / công trình (kể cả móng) phe ta, bán kính tối thiểu một ô, lính chết và phe địch không cho tầm nhìn
//   - ô đã khám phá không bao giờ quay về chưa khám phá; ô hết được nhìn thì thành "đã khám phá"
//   - lính địch chỉ thấy khi đứng trên ô đang nhìn; công trình địch nhớ "đã từng thấy" (còn vẽ khi khuất); mỏ theo ô đã khám phá
//   - bấm chuột / lệnh phải chuột và tự chọn mục tiêu của lính phe ta không thấy kẻ địch khuất (AI địch không có sương mù nhưng bị vật che chặn đường nhìn: xem AiTests)
//   - StepSimulation tự cập nhật sương mù khi lính đi; InitializeWorld dựng lưới và mở sẵn tầm nhìn xuất phát; bật / tắt giữ phần đã khám phá
//   - minimap: BuildMinimapFog khít với từng ô, bản đồ lớn (ô nhỏ hơn 1 pixel) vẫn phủ đúng; vẽ không crash
//   - đường nhìn (FogSight): đá / cây / công trình che, nước và mỏ vàng không che, chặt cây thì mở tầm nhìn, công trình nhìn ra từ trong lòng nó
//   - luật đặt nhà xét sương mù (FogPlacement): không đặt lên ô chưa khám phá, lính địch khuất không chặn, phe địch và công trình dựng sẵn không bị ràng buộc
//   - stress ngẫu nhiên so với bản tính vét cạn độc lập (hình tròn bị đá / cây / công trình che, trí nhớ, công trình địch đã thấy)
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
#include "game/Commands.h"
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

    // Bản tính vét cạn độc lập với Fog.cpp và Sight.cpp: ô (row, col) nằm trong hình tròn của nguồn nào đó VÀ đường nhìn tới tâm ô không bị ô che nào chặn (tính bằng double).
    // Trả về 1 = thấy, 0 = không thấy, -1 = quá sát biên (hai cách làm tròn float có thể khác nhau, hoặc đường nhìn chỉ sượt qua cạnh / góc vật che: bỏ qua không so).
    struct Source {
        double x, y, r;
        bool hasRect;                   // công trình: các ô của chính nó không che nó
        int row, col, w, h;
    };
    struct BlockerTile { int row, col; };
    std::vector<Source> Sources(const GameState& g) {
        std::vector<Source> out;
        for (const auto& u : g.units) {
            if (u.team == Team::Player && u.IsAlive()) out.push_back({ u.x, u.y, std::max<double>(u.Vision, kTile), false, 0, 0, 0, 0 });
        }
        for (const auto& b : g.buildings) {
            if (b.team == Team::Player) out.push_back({ b.x, b.y, std::max<double>(b.Vision, kTile), true, b.fp.row, b.fp.col, b.fp.w, b.fp.h });
        }
        return out;
    }
    // Mọi ô che tầm nhìn, dựng thẳng từ dữ liệu ván (đá, công trình của cả hai phe, cây gỗ / cây quả; mỏ vàng và nước thì không), không qua TileMap::BlocksSight.
    std::vector<BlockerTile> Blockers(const GameState& g) {
        std::vector<BlockerTile> out;
        for (int r = 0; r < g.map.rows; ++r) {
            for (int c = 0; c < g.map.cols; ++c) {
                if (g.map.data[static_cast<size_t>(r) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(c)] == Tile::Rock) out.push_back({ r, c });
            }
        }
        for (const auto& b : g.buildings) {
            for (int r = b.fp.row; r < b.fp.row + b.fp.h; ++r) for (int c = b.fp.col; c < b.fp.col + b.fp.w; ++c) out.push_back({ r, c });
        }
        for (const auto& n : g.resources) {
            if (n.kind == ResourceKind::Gold) continue;
            for (int r = n.fp.row; r < n.fp.row + n.fp.h; ++r) for (int c = n.fp.col; c < n.fp.col + n.fp.w; ++c) out.push_back({ r, c });
        }
        return out;
    }
    // Đoạn từ (sx, sy) tới tâm ô (tr, tc) cắt các hình vuông ô che (trừ ô đứng, ô đích, ô của chính công trình): cắt xuyên qua -> 0; chỉ chạm cạnh / góc -> -1; không chạm -> 1.
    int OracleSight(const std::vector<BlockerTile>& blockers, const Source& s, int tr, int tc) {
        const double p0[2] = { s.x / kTile, s.y / kTile };
        const double p1[2] = { tc + 0.5, tr + 0.5 };
        const double d[2] = { p1[0] - p0[0], p1[1] - p0[1] };
        const double length = std::hypot(d[0], d[1]);
        const int sc = static_cast<int>(std::floor(p0[0])), sr = static_cast<int>(std::floor(p0[1]));
        int verdict = 1;
        for (const auto& b : blockers) {
            if ((b.row == sr && b.col == sc) || (b.row == tr && b.col == tc)) continue;
            if (s.hasRect && b.row >= s.row && b.row < s.row + s.h && b.col >= s.col && b.col < s.col + s.w) continue;
            const double lo[2] = { static_cast<double>(b.col), static_cast<double>(b.row) };
            double tMin = 0.0, tMax = 1.0;
            bool hit = true;
            for (int i = 0; i < 2 && hit; ++i) {
                if (std::abs(d[i]) < 1e-12) {
                    if (p0[i] < lo[i] || p0[i] > lo[i] + 1.0) hit = false;
                }
                else {
                    double t1 = (lo[i] - p0[i]) / d[i], t2 = (lo[i] + 1.0 - p0[i]) / d[i];
                    if (t1 > t2) std::swap(t1, t2);
                    tMin = std::max(tMin, t1);
                    tMax = std::min(tMax, t2);
                    if (tMin > tMax + 1e-9) hit = false;
                }
            }
            if (!hit) continue;
            if ((tMax - tMin) * length > 2e-3) return 0;   // đi xuyên qua hình vuông
            verdict = -1;                                   // chỉ sượt qua
        }
        return verdict;
    }
    int OracleVisible(const std::vector<Source>& src, const std::vector<BlockerTile>& blockers, int row, int col) {
        const double cx = (col + 0.5) * kTile, cy = (row + 0.5) * kTile;
        int verdict = 0;
        for (const auto& s : src) {
            const double d2 = (cx - s.x) * (cx - s.x) + (cy - s.y) * (cy - s.y);
            const double gap = d2 - s.r * s.r;
            if (std::abs(gap) < 1.0) { verdict = -1; continue; }
            if (gap > 0.0) continue;
            const int sight = OracleSight(blockers, s, row, col);
            if (sight == 1) return 1;
            if (sight == -1) verdict = -1;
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
    const EntityId scout = SpawnAt(g, Center(12, 20), Team::Player);   // móng chỉ đặt được lên ô đã khám phá, nên cho lính ghé qua đó trước
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 3, 3));
    Teleport(U(g, scout), Center(3, 8));                                // lính quay về: chỗ định xây còn "đã khám phá" chứ không còn đang nhìn
    UpdateFog(g);
    EXPECT_FALSE(IsTileVisible(g, 12, 20));
    EXPECT_TRUE(IsTileExplored(g, 12, 20));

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
// Đường nhìn: đá, cây, công trình che tầm nhìn (Sight.h)
// ---------------------------------------------------------------------------
namespace {
    void SetRock(GameState& g, int row, int col) { g.map.data[static_cast<size_t>(row) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(col)] = Tile::Rock; }
    void SetFog(GameState& g, int row, int col, FogState s) { g.fog.cells[static_cast<size_t>(row) * static_cast<size_t>(g.fog.cols) + static_cast<size_t>(col)] = s; }

    // Một lính phe ta đứng ở Center(8, 4), tầm nhìn 400 px (6,25 ô): nhìn tới hết cột 10 trên cùng hàng nếu không bị che.
    EntityId Watcher(GameState& g) {
        const EntityId id = SpawnAt(g, Center(8, 4), Team::Player);
        U(g, id).Vision = 400.0f;
        return id;
    }
}

TEST(FogSight, ARockWallHidesWhatIsBehindItButShowsItsOwnFace) {
    GameState g = MakeGame();
    for (int r = 0; r < g.map.rows; ++r) SetRock(g, r, 8);
    Watcher(g);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 8, 7));
    EXPECT_TRUE(IsTileVisible(g, 8, 8));                  // mặt tường thấy được
    EXPECT_FALSE(IsTileVisible(g, 8, 9));                 // sau tường thì không dù còn trong bán kính
    EXPECT_FALSE(IsTileVisible(g, 8, 10));
    EXPECT_FALSE(IsTileVisible(g, 7, 9));                 // (ô chéo này nằm trong bán kính nếu không có tường: xem test kế)
    EXPECT_EQ(FogAtTile(g, 8, 10), FogState::Unexplored); // và chưa khám phá được
    EXPECT_TRUE(IsTileVisible(g, 8, 0));                  // phía sau lưng lính vẫn thấy
}

TEST(FogSight, WithoutTheWallTheSameSpotIsSeen) {
    GameState g = MakeGame();
    Watcher(g);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 8, 10));
    EXPECT_TRUE(IsTileVisible(g, 7, 9));
}

TEST(FogSight, WaterDoesNotHideAnything) {
    GameState g = MakeGame();
    for (int r = 0; r < g.map.rows; ++r) g.map.data[static_cast<size_t>(r) * static_cast<size_t>(g.map.cols) + 8] = Tile::Water;
    Watcher(g);
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 8, 10));
}

TEST(FogSight, ABuildingHidesTheUnitsBehindItButNotThoseBesideIt) {
    GameState g = MakeGame();
    Watcher(g);
    const EntityId houseId = PlaceNow(g, "House", 7, 8, Team::Enemy);         // chiếm hàng 7-8, cột 8-9
    const EntityId behind = SpawnAt(g, Center(8, 10), Team::Enemy);
    const EntityId beside = SpawnAt(g, Center(5, 8), Team::Enemy);
    EnableFog(g);
    EXPECT_FALSE(IsUnitVisibleToPlayer(g, U(g, behind)));                     // còn trong bán kính nhưng nằm sau nhà địch
    EXPECT_TRUE(IsUnitVisibleToPlayer(g, U(g, beside)));
    EXPECT_TRUE(IsBuildingVisibleToPlayer(g, B(g, houseId)));                 // mặt trước của nhà thì thấy
}

TEST(FogSight, APlayerBuildingBlocksVisionTooIncludingFoundations) {
    GameState g = MakeGame(16, 24);
    Watcher(g);
    const EntityId house = PlaceNow(g, "House", 7, 8, Team::Player);
    B(g, house).Vision = 0.0f;                            // để chính nhà không tự soi sáng chỗ sau lưng nó
    EnableFog(g);
    EXPECT_FALSE(IsTileVisible(g, 8, 10));
    EXPECT_TRUE(IsTileVisible(g, 8, 8));
}

TEST(FogSight, TreesHideWhatIsBehindThemButGoldMinesDoNot) {
    {
        GameState g = MakeGame();
        Watcher(g);
        g.AddResource(8, 8, 100, ResourceKind::Wood);
        EnableFog(g);
        EXPECT_TRUE(IsTileVisible(g, 8, 8));              // chính cái cây thấy được
        EXPECT_FALSE(IsTileVisible(g, 8, 10));
    }
    {
        GameState g = MakeGame();
        Watcher(g);
        g.AddResource(8, 8, 100, ResourceKind::Food);     // cây quả cũng che
        EnableFog(g);
        EXPECT_FALSE(IsTileVisible(g, 8, 10));
    }
    {
        GameState g = MakeGame();
        Watcher(g);
        g.AddResource(7, 8, 500, ResourceKind::Gold);     // mỏ 2x2 chiếm (7..8, 8..9): không che
        EnableFog(g);
        EXPECT_TRUE(IsTileVisible(g, 8, 10));
    }
}

TEST(FogSight, ChoppingTheTreeDownOpensTheViewAndMemoryKeepsWhatWasSeen) {
    GameState g = MakeGame();
    Watcher(g);
    const EntityId tree = g.AddResource(8, 8, 100, ResourceKind::Wood).id;
    EnableFog(g);
    EXPECT_EQ(FogAtTile(g, 8, 10), FogState::Unexplored);
    ASSERT_TRUE(g.RemoveResource(tree));                  // cây bị đốn hết gỗ
    UpdateFog(g);
    EXPECT_EQ(FogAtTile(g, 8, 10), FogState::Visible);
    g.AddResource(8, 8, 100, ResourceKind::Wood);         // (một cây mới mọc lên: chỉ để thử trí nhớ)
    UpdateFog(g);
    EXPECT_EQ(FogAtTile(g, 8, 10), FogState::Explored);   // đã thấy rồi thì không quay về chưa khám phá
}

TEST(FogSight, ABuildingSeesAllAroundItselfButNotThroughItsNeighbours) {
    GameState g = MakeGame();
    const EntityId town = PlaceNow(g, "Townhall", 6, 6, Team::Player);   // 3x3: hàng 6-8, cột 6-8; tâm ở (7,5; 7,5) theo ô
    B(g, town).Vision = 450.0f;
    EnableFog(g);
    EXPECT_TRUE(IsTileVisible(g, 7, 12));                 // nhìn ra khỏi chính các ô của nó
    EXPECT_TRUE(IsTileVisible(g, 7, 3));
    EXPECT_TRUE(IsTileVisible(g, 2, 7));
    PlaceNow(g, "House", 6, 10, Team::Enemy);             // nhà địch chắn bên phải: hàng 6-7, cột 10-11
    UpdateFog(g);
    EXPECT_TRUE(IsTileVisible(g, 7, 10));                 // thấy mặt nhà
    EXPECT_FALSE(IsTileVisible(g, 7, 13));                // nhưng không thấy sau nó
    EXPECT_TRUE(IsTileVisible(g, 2, 7));                  // hướng khác vẫn mở
}

TEST(FogSight, AnEnemyBuildingBehindAWallIsNotSeenUntilTheWallIsPassed) {
    GameState g = MakeGame();
    for (int r = 0; r < g.map.rows; ++r) SetRock(g, r, 8);
    Watcher(g);
    const EntityId house = PlaceNow(g, "House", 7, 10, Team::Enemy);
    EnableFog(g);
    EXPECT_FALSE(IsBuildingVisibleToPlayer(g, B(g, house)));
    EXPECT_FALSE(IsFootprintExplored(g, B(g, house).fp));
}

// ---------------------------------------------------------------------------
// Luật đặt nhà xét sương mù
// ---------------------------------------------------------------------------
namespace {
    // Townhall của ta ở (2,2) mở sẵn vùng quanh nó; (12,20) ở xa nên chưa khám phá.
    GameState FogPlacementGame() {
        GameState g = MakeGame();
        PlaceNow(g, "Townhall", 2, 2, Team::Player);
        EnableFog(g);
        return g;
    }
    int House(const GameState& g) { return g.buildingTypes.IndexOf("House"); }
}

TEST(FogPlacement, UnexploredGroundCannotBeBuiltOn) {
    GameState g = FogPlacementGame();
    ASSERT_EQ(FogAtTile(g, 12, 20), FogState::Unexplored);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::Unexplored);

    const int gold = g.Gold(Team::Player);
    const size_t buildings = g.buildings.size();
    PlaceResult r = PlaceResult::Ok;
    EXPECT_TRUE(PlaceBuilding(g, House(g), 12, 20, Team::Player, false, &r) == nullptr);
    EXPECT_EQ(r, PlaceResult::Unexplored);
    EXPECT_EQ(g.Gold(Team::Player), gold);                // thất bại thì không tốn vàng
    EXPECT_EQ(g.buildings.size(), buildings);
}

TEST(FogPlacement, OneUnexploredTileInTheFootprintIsEnoughToRefuse) {
    GameState g = FogPlacementGame();
    for (int r = 10; r < 13; ++r) for (int c = 10; c < 13; ++c) SetFog(g, r, c, FogState::Explored);
    EXPECT_EQ(CheckPlacement(g, House(g), 11, 11, Team::Player), PlaceResult::Ok);          // (11..12, 11..12) đã khám phá hết
    SetFog(g, 12, 12, FogState::Unexplored);
    EXPECT_EQ(CheckPlacement(g, House(g), 11, 11, Team::Player), PlaceResult::Unexplored);
}

TEST(FogPlacement, ExploredFoggedGroundAndVisibleGroundAreBothFine) {
    GameState g = FogPlacementGame();
    SetFog(g, 12, 20, FogState::Explored);
    SetFog(g, 12, 21, FogState::Explored);
    SetFog(g, 13, 20, FogState::Explored);
    SetFog(g, 13, 21, FogState::Explored);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::Ok);
    EXPECT_EQ(CheckPlacement(g, House(g), 6, 2, Team::Player), PlaceResult::Ok);             // gần Townhall: đang nhìn thấy
    ASSERT_TRUE(IsTileVisible(g, 6, 2));
}

TEST(FogPlacement, FogOffAndTheEnemyAndMapBuildingsAreNotBound) {
    GameState g = FogPlacementGame();
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Enemy), PlaceResult::Ok);            // AI địch không có sương mù
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player, false), PlaceResult::Ok);    // respectFog = false
    PlaceResult r = PlaceResult::Unexplored;
    EXPECT_TRUE(PlaceBuilding(g, House(g), 12, 20, Team::Player, true, &r) != nullptr);      // công trình dựng sẵn từ file map
    EXPECT_EQ(r, PlaceResult::Ok);
    g.Gold(Team::Enemy) = 1000;
    EXPECT_TRUE(PlaceBuilding(g, House(g), 12, 12, Team::Enemy, false, &r) != nullptr);          // phe địch đặt móng ở chỗ ta chưa khám phá
    g.fog.enabled = false;                                                                    // tắt sương mù: luật cũ
    EXPECT_EQ(CheckPlacement(g, House(g), 4, 20, Team::Player), PlaceResult::Ok);
}

TEST(FogPlacement, UnexploredIsReportedBeforeTerrainAndOccupancyNoLeaks) {
    GameState g = FogPlacementGame();
    g.map.data[static_cast<size_t>(12) * static_cast<size_t>(g.map.cols) + 20] = Tile::Water;
    g.AddResource(14, 20, 500, ResourceKind::Gold);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::Unexplored);   // không lộ có nước dưới lớp đen
    EXPECT_EQ(CheckPlacement(g, House(g), 14, 20, Team::Player), PlaceResult::Unexplored);   // cũng không lộ có mỏ
    SetFog(g, 12, 20, FogState::Explored);
    SetFog(g, 12, 21, FogState::Explored);
    SetFog(g, 13, 20, FogState::Explored);
    SetFog(g, 13, 21, FogState::Explored);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::BadTerrain);   // khám phá rồi thì mới báo địa hình
}

TEST(FogPlacement, AHiddenEnemyUnitDoesNotBlockButAVisibleOneDoes) {
    GameState g = FogPlacementGame();
    for (int r = 11; r < 14; ++r) for (int c = 19; c < 23; ++c) SetFog(g, r, c, FogState::Explored);
    const EntityId enemy = SpawnAt(g, Center(12, 20), Team::Enemy);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::Ok);           // khuất trong sương mù: không biết nó ở đó
    SetFog(g, 12, 20, FogState::Visible);
    EXPECT_EQ(CheckPlacement(g, House(g), 12, 20, Team::Player), PlaceResult::EnemyInWay);   // đang nhìn thấy nó: chặn như luật cũ
    SetFog(g, 12, 20, FogState::Explored);
    PlaceResult r = PlaceResult::Unexplored;
    ASSERT_TRUE(PlaceBuilding(g, House(g), 12, 20, Team::Player, false, &r) != nullptr);
    EXPECT_TRUE(g.map.CanBoxStandAt(U(g, enemy).x, U(g, enemy).y, kSquareSize));             // lính địch bị đẩy ra khỏi móng, không kẹt trong đó
}

TEST(FogPlacement, TheBuildOrderRefusesUnexploredGroundAndSpendsNothing) {
    GameState g = FogPlacementGame();
    const EntityId worker = g.AddUnit(Center(5, 5).x, Center(5, 5).y, Team::Player, g.unitTypes.IndexOf("Worker")).id;
    U(g, worker).selected = true;
    const int gold = g.Gold(Team::Player);
    PlaceResult r = PlaceResult::Ok;
    EXPECT_FALSE(IssueBuildOrder(g, House(g), 12, 20, &r));
    EXPECT_EQ(r, PlaceResult::Unexplored);
    EXPECT_EQ(g.Gold(Team::Player), gold);
    ASSERT_TRUE(IsTileExplored(g, 7, 4));
    EXPECT_TRUE(IssueBuildOrder(g, House(g), 6, 3, &r));                                     // chỗ đã khám phá (sát Townhall) thì được
    EXPECT_EQ(r, PlaceResult::Ok);
    EXPECT_LT(g.Gold(Team::Player), gold);
}

TEST(FogPlacement, TheGhostShowsRedAndSaysWhy) {
    GameState g = FogPlacementGame();
    const EntityId worker = g.AddUnit(Center(5, 5).x, Center(5, 5).y, Team::Player, g.unitTypes.IndexOf("Worker")).id;
    U(g, worker).selected = true;
    ASSERT_TRUE(BeginPlacement(g, House(g)));
    g.camera.x = 0.0f;
    g.camera.y = 0.0f;
    UpdatePlacement(g, 21.0f * 64.0f, 13.0f * 64.0f);                                        // chuột trỏ vào vùng chưa khám phá: nhà 2x2 có góc trên-trái ở ô (12, 20)
    EXPECT_EQ(g.placement.row, 12);
    EXPECT_EQ(g.placement.col, 20);
    EXPECT_EQ(g.placement.status, PlaceResult::Unexplored);
    EXPECT_TRUE(std::string(DescribePlaceResult(g.placement.status)).find("unexplored") != std::string::npos);
    RenderGame(nullptr, g, 1280, 720);                                                       // bóng mờ đỏ vẽ không crash
    EXPECT_FALSE(ConfirmPlacement(g));
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(g.notice.find("unexplored") != std::string::npos);
    EXPECT_TRUE(g.placement.active);                                                         // vẫn đang đặt nhà, chọn chỗ khác được
    UpdatePlacement(g, 4.0f * 64.0f, 7.0f * 64.0f);                                          // góc trên-trái ở ô (6, 3): sát Townhall, đã khám phá
    EXPECT_EQ(g.placement.row, 6);
    EXPECT_EQ(g.placement.col, 3);
    EXPECT_EQ(g.placement.status, PlaceResult::Ok);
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
        // Vật che: đá rải rác (kể cả có khi lính đứng ngay trên), cây gỗ / cây quả, và vài mỏ vàng (mỏ vàng không che).
        for (int i = rng.Int(0, rows * cols / 14); i > 0; --i) g.map.data[static_cast<size_t>(rng.Int(0, rows - 1)) * static_cast<size_t>(cols) + static_cast<size_t>(rng.Int(0, cols - 1))] = Tile::Rock;
        for (int i = rng.Int(0, 8); i > 0; --i) g.AddResource(rng.Int(0, rows - 1), rng.Int(0, cols - 1), 100, rng.Chance(70) ? ResourceKind::Wood : ResourceKind::Food);
        for (int i = rng.Int(0, 2); i > 0; --i) g.AddResource(rng.Int(0, rows - 3), rng.Int(0, cols - 3), 500, ResourceKind::Gold);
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
            const std::vector<BlockerTile> blockers = Blockers(g);
            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < cols; ++col) {
                    const FogState st = FogAtTile(g, row, col);
                    const int want = OracleVisible(src, blockers, row, col);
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
