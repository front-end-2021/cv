// Kiểm thử đường nhìn (bước 5, Sight.*, TileMap::BlocksSight, lớp sightBlockers do GameState đánh dấu). Không cần cửa sổ / SDL thật. Gồm:
//   - sight::HasSightLine thuần thuật toán: bản đồ trống, một vật che, vật che lệch đường, ô đứng và ô đích không che, tường có khe, bản đồ rỗng / điểm ngoài bản đồ
//   - luật khe chéo: hai vật che chéo nhau chặn, một vật che đơn lẻ thì sượt qua được (kể cả dọc một đường chéo dài)
//   - đối xứng (A thấy B thì B thấy A) và so với cách duyệt từng ô độc lập trên bản đồ ngẫu nhiên
//   - công trình nhìn ra từ trong lòng nó (IgnoreRect) nhưng vẫn bị công trình khác che
//   - cái gì che, cái gì không: đá, công trình, cây gỗ, cây quả che; nước và mỏ vàng không che
//   - sổ sách lớp sightBlockers: AddBuilding / AddResource đánh dấu, RemoveBuilding / RemoveResource / ClearOccupancy bỏ dấu
// Sương mù, AI địch và luật đặt nhà dùng đường nhìn được thử trong FogTests / AiTests.
// Chạy: SightTests (thêm --gtest_filter=... để chọn).
#include <gtest/gtest.h>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Common.h"
#include "Sight.h"
#include "TileMap.h"
#include "game/GameState.h"
#include "game/Construction.h"

namespace {
    constexpr float kTile = 64.0f;

    TileMap MakeMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = kTile;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }
    void SetTile(TileMap& m, int row, int col, Tile t) { m.data[static_cast<size_t>(row) * static_cast<size_t>(m.cols) + static_cast<size_t>(col)] = t; }

    float CX(int col) { return (static_cast<float>(col) + 0.5f) * kTile; }
    float CY(int row) { return (static_cast<float>(row) + 0.5f) * kTile; }

    // Từ TÂM ô (r0, c0) có nhìn thấy TÂM ô (r1, c1) không.
    bool Sees(const TileMap& m, int r0, int c0, int r1, int c1, const sight::IgnoreRect& ignore = sight::IgnoreRect()) {
        return sight::HasSightLine(m, CX(c0), CY(r0), CX(c1), CY(r1), ignore);
    }

    GameState MakeGame(int rows = 16, int cols = 24) {
        GameState g;
        g.map = MakeMap(rows, cols);
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        return g;
    }

    struct Rng {
        std::uint32_t s;
        explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
        std::uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int Int(int lo, int hi) { return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1)); }
    };
}

// ===========================================================================
// Thuật toán thuần
// ===========================================================================
TEST(Sight, AnOpenMapIsSeenThroughEverywhere) {
    const TileMap m = MakeMap(12, 12);
    for (int r = 0; r < 12; ++r) {
        for (int c = 0; c < 12; ++c) EXPECT_TRUE(Sees(m, 0, 0, r, c)) << r << "," << c;
    }
    EXPECT_TRUE(Sees(m, 3, 3, 3, 3));                    // cùng một ô
    EXPECT_TRUE(sight::HasSightLine(m, 100.0f, 100.0f, 110.0f, 105.0f));
}

TEST(Sight, OneBlockerHidesWhatIsBehindItButNotItself) {
    TileMap m = MakeMap(9, 12);
    SetTile(m, 4, 5, Tile::Rock);
    EXPECT_TRUE(Sees(m, 4, 2, 4, 3));                    // trước vật che
    EXPECT_TRUE(Sees(m, 4, 2, 4, 5));                    // chính vật che được nhìn thấy
    EXPECT_FALSE(Sees(m, 4, 2, 4, 6));                   // sau nó thì không
    EXPECT_FALSE(Sees(m, 4, 2, 4, 10));
}

TEST(Sight, ABlockerOffTheLineDoesNotBlock) {
    TileMap m = MakeMap(9, 12);
    SetTile(m, 3, 5, Tile::Rock);                        // nằm lệch một hàng
    EXPECT_TRUE(Sees(m, 4, 2, 4, 10));
    EXPECT_TRUE(Sees(m, 4, 2, 4, 6));
}

TEST(Sight, TheStandingAndTargetTilesNeverBlock) {
    TileMap m = MakeMap(9, 12);
    SetTile(m, 4, 2, Tile::Rock);                        // người nhìn đứng sát mép một ô đá (hộp va chạm hơi lấn vào)
    SetTile(m, 4, 8, Tile::Rock);
    EXPECT_TRUE(Sees(m, 4, 2, 4, 5));                    // nhìn ra từ ô đá của mình
    EXPECT_TRUE(Sees(m, 4, 2, 4, 8));                    // ô đích là đá: vẫn thấy mặt nó
    EXPECT_TRUE(Sees(m, 4, 8, 4, 2));                    // và ngược lại
}

TEST(Sight, AWallBlocksButAGapLetsTheLineThrough) {
    TileMap m = MakeMap(11, 12);
    for (int r = 0; r < 11; ++r) SetTile(m, r, 6, Tile::Rock);   // tường dọc kín
    EXPECT_FALSE(Sees(m, 5, 2, 5, 9));
    EXPECT_FALSE(Sees(m, 2, 3, 8, 10));
    EXPECT_TRUE(Sees(m, 5, 2, 5, 6));                    // thấy mặt tường
    SetTile(m, 5, 6, Tile::Grass);                       // mở một khe một ô
    EXPECT_TRUE(Sees(m, 5, 2, 5, 9));                    // nhìn thẳng qua khe
    EXPECT_FALSE(Sees(m, 1, 2, 9, 9));                   // nhìn xiên qua tường thì không
}

TEST(Sight, WaterDoesNotBlock) {
    TileMap m = MakeMap(9, 12);
    for (int r = 0; r < 9; ++r) SetTile(m, r, 6, Tile::Water);
    EXPECT_TRUE(Sees(m, 4, 2, 4, 10));
    EXPECT_TRUE(Sees(m, 1, 2, 7, 10));
}

TEST(Sight, AnEmptyMapHasNothingToBlockAndPointsJustOutsideAreClamped) {
    const TileMap empty;
    EXPECT_TRUE(sight::HasSightLine(empty, -50.0f, 7.0f, 900.0f, 1000.0f));
    TileMap m = MakeMap(6, 6);
    SetTile(m, 3, 3, Tile::Rock);
    EXPECT_TRUE(sight::HasSightLine(m, -5.0f, 10.0f, 100.0f, 10.0f));       // lệch ra ngoài mép: kéo vào mép, không bị coi là mù
    EXPECT_TRUE(sight::HasSightLine(m, 10.0f, 10.0f, 6.0f * kTile + 50.0f, 10.0f));
    EXPECT_FALSE(sight::HasSightLine(m, CX(1), CY(3), CX(5), CY(3)));       // vật che vẫn chặn
    EXPECT_FALSE(sight::HasSightLine(m, std::nanf(""), 10.0f, 100.0f, 10.0f));
    EXPECT_FALSE(sight::HasSightLine(m, 10.0f, 10.0f, INFINITY, 10.0f));
}

// ===========================================================================
// Khe chéo
// ===========================================================================
TEST(SightDiagonal, TwoBlockersTouchingAtACornerBlockTheDiagonalLine) {
    TileMap m = MakeMap(8, 8);
    SetTile(m, 3, 4, Tile::Rock);
    SetTile(m, 4, 3, Tile::Rock);                        // hai ô chéo nhau, chung góc với đường chéo từ (3,3) tới (4,4)
    EXPECT_FALSE(Sees(m, 3, 3, 4, 4));
    EXPECT_FALSE(Sees(m, 4, 4, 3, 3));                   // đối xứng
}

TEST(SightDiagonal, ALoneBlockerLetsTheLineGrazeItsCorner) {
    TileMap m = MakeMap(8, 8);
    SetTile(m, 3, 4, Tile::Rock);
    EXPECT_TRUE(Sees(m, 3, 3, 4, 4));
    EXPECT_TRUE(Sees(m, 4, 4, 3, 3));
    TileMap n = MakeMap(8, 8);
    SetTile(n, 4, 3, Tile::Rock);
    EXPECT_TRUE(Sees(n, 3, 3, 4, 4));
}

TEST(SightDiagonal, TheSameOnALongDiagonal) {
    TileMap m = MakeMap(12, 12);
    SetTile(m, 5, 6, Tile::Rock);                        // đường chéo (2,2) -> (9,9) đi qua góc chung của (5,6) và (6,5)
    EXPECT_TRUE(Sees(m, 2, 2, 9, 9));                    // chỉ một vật che: sượt qua
    SetTile(m, 6, 5, Tile::Rock);
    EXPECT_FALSE(Sees(m, 2, 2, 9, 9));                   // đủ cặp chéo: chặn
    EXPECT_FALSE(Sees(m, 9, 9, 2, 2));
}

TEST(SightDiagonal, ADiagonalWallOfSingleTilesIsSolid) {
    TileMap m = MakeMap(10, 10);
    for (int i = 0; i < 10; ++i) SetTile(m, i, 9 - i, Tile::Rock);   // đường chéo ngược
    EXPECT_FALSE(Sees(m, 1, 1, 8, 8));
    EXPECT_FALSE(Sees(m, 0, 0, 7, 7));
    EXPECT_TRUE(Sees(m, 1, 1, 4, 4));                    // cùng một phía của tường
}

// ===========================================================================
// Tính chất tổng quát
// ===========================================================================
TEST(SightProperty, VisibilityIsSymmetricBetweenTileCenters) {
    for (int sc = 0; sc < 60; ++sc) {
        Rng rng(static_cast<std::uint32_t>(7 + sc * 31));
        const int rows = rng.Int(5, 20), cols = rng.Int(5, 20);
        TileMap m = MakeMap(rows, cols);
        for (int i = rng.Int(0, rows * cols / 4); i > 0; --i) SetTile(m, rng.Int(0, rows - 1), rng.Int(0, cols - 1), Tile::Rock);
        for (int k = 0; k < 150; ++k) {
            const int r0 = rng.Int(0, rows - 1), c0 = rng.Int(0, cols - 1), r1 = rng.Int(0, rows - 1), c1 = rng.Int(0, cols - 1);
            EXPECT_EQ(Sees(m, r0, c0, r1, c1), Sees(m, r1, c1, r0, c0)) << "sc " << sc << " " << r0 << "," << c0 << " <-> " << r1 << "," << c1;
        }
    }
}

TEST(SightProperty, AddingBlockersNeverCreatesNewVisibility) {
    for (int sc = 0; sc < 30; ++sc) {
        Rng rng(static_cast<std::uint32_t>(99 + sc * 17));
        const int rows = rng.Int(6, 16), cols = rng.Int(6, 16);
        TileMap few = MakeMap(rows, cols);
        for (int i = rng.Int(0, 6); i > 0; --i) SetTile(few, rng.Int(0, rows - 1), rng.Int(0, cols - 1), Tile::Rock);
        TileMap many = few;
        for (int i = rng.Int(1, 12); i > 0; --i) SetTile(many, rng.Int(0, rows - 1), rng.Int(0, cols - 1), Tile::Rock);
        for (int k = 0; k < 120; ++k) {
            const int r0 = rng.Int(0, rows - 1), c0 = rng.Int(0, cols - 1), r1 = rng.Int(0, rows - 1), c1 = rng.Int(0, cols - 1);
            if (Sees(many, r0, c0, r1, c1)) EXPECT_TRUE(Sees(few, r0, c0, r1, c1)) << "sc " << sc;
        }
    }
}

TEST(SightProperty, ALineAcrossAHugeMapStillTerminatesAndIsBlockedByOneRock) {
    TileMap m = MakeMap(300, 300);
    EXPECT_TRUE(Sees(m, 2, 2, 297, 297));
    SetTile(m, 150, 150, Tile::Rock);
    EXPECT_FALSE(Sees(m, 2, 2, 297, 297));
    EXPECT_TRUE(Sees(m, 2, 2, 297, 150));
}

// ===========================================================================
// Công trình nhìn ra từ trong lòng nó
// ===========================================================================
TEST(SightIgnore, ABuildingSeesOutOfItsOwnFootprint) {
    TileMap m = MakeMap(12, 12);
    m.SetFootprintBlocksSight(4, 4, 3, 3, true);
    const float cx = 5.5f * kTile, cy = 5.5f * kTile;    // tâm công trình 3x3
    EXPECT_FALSE(sight::HasSightLine(m, cx, cy, CX(9), CY(5)));                       // không ignore: tự che mình
    EXPECT_TRUE(sight::HasSightLine(m, cx, cy, CX(9), CY(5), sight::IgnoreRect{ 4, 4, 3, 3 }));
    EXPECT_TRUE(sight::HasSightLine(m, cx, cy, CX(5), CY(10), sight::IgnoreRect{ 4, 4, 3, 3 }));
}

TEST(SightIgnore, ANeighbouringBuildingStillBlocksIt) {
    TileMap m = MakeMap(12, 14);
    m.SetFootprintBlocksSight(4, 4, 3, 3, true);         // công trình đang nhìn
    m.SetFootprintBlocksSight(4, 8, 2, 2, true);         // công trình hàng xóm chắn đường sang phải
    const float cx = 5.5f * kTile, cy = 5.5f * kTile;
    const sight::IgnoreRect self{ 4, 4, 3, 3 };
    EXPECT_TRUE(sight::HasSightLine(m, cx, cy, CX(8), CY(5), self));                  // thấy mặt hàng xóm
    EXPECT_FALSE(sight::HasSightLine(m, cx, cy, CX(11), CY(5), self));                // nhưng không thấy sau nó
    EXPECT_TRUE(sight::HasSightLine(m, cx, cy, CX(11), CY(8), self));                 // lách bên dưới thì thấy
}

// ===========================================================================
// Cái gì che, cái gì không (qua GameState)
// ===========================================================================
TEST(SightBlockers, ResourceKindsThatBlock) {
    EXPECT_TRUE(ResourceBlocksSight(ResourceKind::Wood));
    EXPECT_TRUE(ResourceBlocksSight(ResourceKind::Food));
    EXPECT_FALSE(ResourceBlocksSight(ResourceKind::Gold));
}

TEST(SightBlockers, BuildingsTreesAndRocksBlockWaterAndMinesDoNot) {
    GameState g = MakeGame();
    SetTile(g.map, 2, 2, Tile::Rock);
    SetTile(g.map, 2, 3, Tile::Water);
    g.AddBuilding(g.buildingTypes.IndexOf("House"), 5, 5, Team::Player, true);        // 2x2: (5..6, 5..6)
    g.AddResource(8, 8, 100, ResourceKind::Wood);
    g.AddResource(10, 10, 100, ResourceKind::Food);
    g.AddResource(12, 12, 500, ResourceKind::Gold);                                   // mỏ vàng chiếm nhiều ô
    EXPECT_TRUE(g.map.BlocksSight(2, 2));
    EXPECT_FALSE(g.map.BlocksSight(2, 3));
    EXPECT_TRUE(g.map.BlocksSight(5, 5) && g.map.BlocksSight(6, 6));
    EXPECT_TRUE(g.map.BlocksSight(8, 8));
    EXPECT_TRUE(g.map.BlocksSight(10, 10));
    const ResourceNode* mine = &g.resources.back();
    for (int r = mine->fp.row; r < mine->fp.row + mine->fp.h; ++r) {
        for (int c = mine->fp.col; c < mine->fp.col + mine->fp.w; ++c) {
            EXPECT_TRUE(g.map.IsOccupied(r, c));                                      // mỏ chặn đường đi
            EXPECT_FALSE(g.map.BlocksSight(r, c));                                    // nhưng không che tầm nhìn
        }
    }
    EXPECT_FALSE(g.map.BlocksSight(7, 7));                                            // ô trống
    EXPECT_TRUE(g.map.BlocksSight(-1, 0));                                            // ngoài bản đồ
    EXPECT_TRUE(g.map.BlocksSight(0, 999));
}

TEST(SightBlockers, FoundationsBlockToo) {
    GameState g = MakeGame();
    g.AddBuilding(g.buildingTypes.IndexOf("House"), 5, 5, Team::Player, false);
    EXPECT_TRUE(g.map.BlocksSight(5, 5));
    EXPECT_FALSE(Sees(g.map, 5, 2, 5, 9));
}

TEST(SightBlockers, RemovingTheThingReopensTheLine) {
    GameState g = MakeGame();
    const EntityId house = g.AddBuilding(g.buildingTypes.IndexOf("House"), 5, 5, Team::Player, true).id;
    const EntityId tree = g.AddResource(9, 4, 100, ResourceKind::Wood).id;
    EXPECT_FALSE(Sees(g.map, 5, 2, 5, 9));
    EXPECT_FALSE(Sees(g.map, 9, 1, 9, 9));
    ASSERT_TRUE(g.RemoveBuilding(house));
    ASSERT_TRUE(g.RemoveResource(tree));
    EXPECT_TRUE(Sees(g.map, 5, 2, 5, 9));
    EXPECT_TRUE(Sees(g.map, 9, 1, 9, 9));
    EXPECT_FALSE(g.map.BlocksSight(5, 5));
    EXPECT_FALSE(g.map.BlocksSight(9, 4));
}

TEST(SightBlockers, RemovingAMineDoesNotClearAnotherThingsMark) {
    GameState g = MakeGame();
    const EntityId mine = g.AddResource(3, 3, 500, ResourceKind::Gold).id;
    g.AddResource(8, 8, 100, ResourceKind::Wood);
    ASSERT_TRUE(g.RemoveResource(mine));
    EXPECT_TRUE(g.map.BlocksSight(8, 8));
}

TEST(SightBlockers, ClearOccupancyClearsTheLayerAndRocksStayRocks) {
    GameState g = MakeGame();
    SetTile(g.map, 1, 1, Tile::Rock);
    g.AddBuilding(g.buildingTypes.IndexOf("House"), 5, 5, Team::Player, true);
    g.AddResource(8, 8, 100, ResourceKind::Wood);
    g.map.ClearOccupancy();
    EXPECT_FALSE(g.map.BlocksSight(5, 5));
    EXPECT_FALSE(g.map.BlocksSight(8, 8));
    EXPECT_TRUE(g.map.BlocksSight(1, 1));
}

TEST(SightBlockers, AMapWithoutTheLayerOrWithADifferentSizeIsSafe) {
    TileMap m = MakeMap(5, 5);
    m.sightBlockers.assign(3, 1);                        // sai kích thước: coi như không có công trình / cây nào
    EXPECT_FALSE(m.BlocksSight(0, 0));
    EXPECT_FALSE(m.BlocksSight(4, 4));
    m.SetFootprintBlocksSight(1, 1, 2, 2, true);         // đặt lại đúng kích thước
    EXPECT_TRUE(m.BlocksSight(2, 2));
    TileMap nodata;
    nodata.rows = 3;
    nodata.cols = 3;
    nodata.tileSize = kTile;
    EXPECT_FALSE(nodata.BlocksSight(1, 1));              // dữ liệu rỗng: không crash
    nodata.SetFootprintBlocksSight(0, 0, 9, 9, false);   // bỏ dấu khi chưa có lớp: không làm gì
    EXPECT_TRUE(nodata.sightBlockers.empty());
    nodata.SetFootprintBlocksSight(0, 0, 9, 9, true);    // data rỗng mà rows / cols có: lớp vẫn đúng cỡ rows * cols, không ghi ra ngoài
    EXPECT_EQ(static_cast<int>(nodata.sightBlockers.size()), 9);
    EXPECT_TRUE(nodata.BlocksSight(2, 2));
    TileMap none;
    none.SetFootprintBlocksSight(0, 0, 3, 3, true);      // bản đồ rỗng: bỏ qua
    EXPECT_TRUE(none.sightBlockers.empty());
}

TEST(SightBlockers, FootprintMarksOutsideTheMapAreIgnored) {
    TileMap m = MakeMap(4, 4);
    m.SetFootprintBlocksSight(3, 3, 3, 3, true);         // chỉ ô (3,3) nằm trong bản đồ
    EXPECT_TRUE(m.BlocksSight(3, 3));
    EXPECT_FALSE(m.BlocksSight(2, 3));
    m.SetFootprintBlocksSight(-2, -2, 3, 3, true);       // chỉ ô (0,0)
    EXPECT_TRUE(m.BlocksSight(0, 0));
    EXPECT_FALSE(m.BlocksSight(1, 1));
}
