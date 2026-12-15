#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "TileMap.h"
#include "camera/camera.h"
#include "game/Alerts.h"
#include "game/GameState.h"
#include "game/Hud.h"
#include "game/Minimap.h"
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

    TileMap MakeOpenMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = 64.0f;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }

    GameState MakeGame() {
        GameState g;
        g.map = MakeOpenMap(16, 24);        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        return g;
    }

    EntityId SpawnAt(GameState& g, float x, float y, Team team, const char* type = nullptr) {
        const int idx = type ? g.unitTypes.IndexOf(type) : g.unitTypes.DefaultIndexFor(team);
        return g.AddUnit(x, y, team, idx).id;
    }
    Unit& U(GameState& g, EntityId id) { return *g.FindUnit(id); }

    void Steps(GameState& g, int ticks) {
        for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt);
    }

    struct Duel { EntityId player; EntityId enemy; };
    Duel MakeDuel(GameState& g, float x = 400.0f, float y = 400.0f) {
        Duel d;
        d.player = SpawnAt(g, x, y, Team::Player);
        d.enemy = SpawnAt(g, x + 40.0f, y, Team::Enemy);
        return d;
    }

    constexpr int kW = 1280;
    constexpr int kH = 720;
}


TEST(Alerts, StartsEmpty) {
    GameState g = MakeGame();
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_FALSE(g.hasLastAlert);
    EXPECT_TRUE(g.alertText.empty());
    EXPECT_EQ(g.alertTextTimer, 0.0f);
}

TEST(Alerts, RegisterCreatesAlertAndBanner) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 200.0f, false);
    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_EQ(g.alerts[0].x, 100.0f);
    EXPECT_EQ(g.alerts[0].y, 200.0f);
    EXPECT_EQ(g.alerts[0].age, 0.0f);
    EXPECT_EQ(g.alerts[0].hits, 1);
    EXPECT_FALSE(g.alerts[0].building);
    EXPECT_TRUE(g.hasLastAlert);
    EXPECT_EQ(g.lastAlertPos.x, 100.0f);
    EXPECT_EQ(g.lastAlertPos.y, 200.0f);
    EXPECT_EQ(g.alertText, std::string("Your units are under attack!"));
    EXPECT_EQ(g.alertTextTimer, kAlertBannerTime);
}

TEST(Alerts, BuildingHitHasItsOwnText) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 300.0f, 300.0f, true);
    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_TRUE(g.alerts[0].building);
    EXPECT_EQ(g.alertText, std::string("Your building is under attack!"));
}

TEST(Alerts, NearbyHitsMergeIntoOneAlertAndRefreshIt) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    UpdateAlerts(g, 2.0f);
    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_NEAR(g.alerts[0].age, 2.0f, 1e-4f);

    RegisterAttackAlert(g, 100.0f + kAlertMergeRadius - 1.0f, 100.0f, false);    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_EQ(g.alerts[0].age, 0.0f);    EXPECT_EQ(g.alerts[0].hits, 2);
    EXPECT_EQ(g.alerts[0].x, 100.0f + kAlertMergeRadius - 1.0f);    EXPECT_EQ(g.lastAlertPos.x, 100.0f + kAlertMergeRadius - 1.0f);
}

TEST(Alerts, FarHitsMakeSeparateAlerts) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    RegisterAttackAlert(g, 100.0f + kAlertMergeRadius + 1.0f, 100.0f, false);    EXPECT_EQ(g.alerts.size(), 2u);
}

TEST(Alerts, BannerOnlyForNewAlerts) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    UpdateAlerts(g, kAlertBannerTime + 0.1f);    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_EQ(g.alertTextTimer, 0.0f);

    RegisterAttackAlert(g, 150.0f, 100.0f, false);    EXPECT_EQ(g.alertTextTimer, 0.0f);

    RegisterAttackAlert(g, 1200.0f, 900.0f, false);    EXPECT_EQ(g.alerts.size(), 2u);
    EXPECT_EQ(g.alertTextTimer, kAlertBannerTime);
}

TEST(Alerts, MergesIntoTheNearestWhenSeveralAreInRange) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 0.0f, 0.0f, false);
    RegisterAttackAlert(g, 600.0f, 0.0f, false);    ASSERT_EQ(g.alerts.size(), 2u);

    RegisterAttackAlert(g, 250.0f, 0.0f, false);    ASSERT_EQ(g.alerts.size(), 2u);
    EXPECT_EQ(g.alerts[0].x, 250.0f);
    EXPECT_EQ(g.alerts[0].hits, 2);
    EXPECT_EQ(g.alerts[1].x, 600.0f);
    EXPECT_EQ(g.alerts[1].hits, 1);
}

TEST(Alerts, BuildingFlagSticksOnceSet) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    RegisterAttackAlert(g, 120.0f, 100.0f, true);
    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_TRUE(g.alerts[0].building);
    RegisterAttackAlert(g, 130.0f, 100.0f, false);
    EXPECT_TRUE(g.alerts[0].building);
}

TEST(Alerts, FullListEvictsTheOldest) {
    GameState g = MakeGame();
    for (size_t i = 0; i < kMaxAlerts; ++i) {
        RegisterAttackAlert(g, static_cast<float>(i) * 1000.0f, 0.0f, false);        UpdateAlerts(g, 0.1f);    }
    ASSERT_EQ(g.alerts.size(), kMaxAlerts);
    RegisterAttackAlert(g, 99999.0f, 0.0f, false);
    ASSERT_EQ(g.alerts.size(), kMaxAlerts);
    for (const auto& a : g.alerts) EXPECT_NE(a.x, 0.0f);    EXPECT_EQ(g.alerts.back().x, 99999.0f);
}

TEST(Alerts, NonFiniteCoordinatesAreIgnored) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, std::nanf(""), 10.0f, false);
    RegisterAttackAlert(g, 10.0f, INFINITY, false);
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_FALSE(g.hasLastAlert);
    EXPECT_TRUE(g.alertText.empty());
}

TEST(Alerts, AgeAndExpire) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    UpdateAlerts(g, kAlertLifetime - 0.1f);
    EXPECT_EQ(g.alerts.size(), 1u);
    UpdateAlerts(g, 0.2f);
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_TRUE(g.hasLastAlert);    EXPECT_EQ(g.lastAlertPos.x, 100.0f);
}

TEST(Alerts, BannerTimerCountsDownAndNeverGoesNegative) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    UpdateAlerts(g, 1.0f);
    EXPECT_NEAR(g.alertTextTimer, kAlertBannerTime - 1.0f, 1e-4f);
    UpdateAlerts(g, 10.0f);
    EXPECT_EQ(g.alertTextTimer, 0.0f);
    UpdateAlerts(g, -5.0f);    EXPECT_EQ(g.alertTextTimer, 0.0f);
}

TEST(Alerts, ClearForgetsEverything) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 100.0f, 100.0f, false);
    RegisterAttackAlert(g, 1000.0f, 800.0f, true);
    ClearAlerts(g);
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_FALSE(g.hasLastAlert);
    EXPECT_TRUE(g.alertText.empty());
    EXPECT_EQ(g.alertTextTimer, 0.0f);
}

TEST(Alerts, PhaseAndFade) {
    AttackAlert a;
    EXPECT_NEAR(AlertPhase(a), 0.0f, 1e-6f);
    EXPECT_NEAR(AlertFade(a), 1.0f, 1e-6f);
    a.age = 0.25f;
    EXPECT_NEAR(AlertPhase(a), 0.25f, 1e-5f);
    a.age = 2.5f;
    EXPECT_NEAR(AlertPhase(a), 0.5f, 1e-5f);
    a.age = 3.0f;
    EXPECT_NEAR(AlertPhase(a), 0.0f, 1e-5f);
    a.age = kAlertLifetime * 0.5f;
    EXPECT_NEAR(AlertFade(a), 0.5f, 1e-5f);
    a.age = kAlertLifetime;
    EXPECT_NEAR(AlertFade(a), 0.0f, 1e-6f);
    a.age = kAlertLifetime * 3.0f;
    EXPECT_NEAR(AlertFade(a), 0.0f, 1e-6f);    for (float age = 0.0f; age < 12.0f; age += 0.07f) {
        a.age = age;
        EXPECT_TRUE(AlertPhase(a) >= 0.0f && AlertPhase(a) < 1.0f) << "age " << age;
    }
}


TEST(AlertFocus, NothingToJumpToSaysSo) {
    GameState g = MakeGame();
    g.camera.x = 100.0f;
    g.camera.y = 50.0f;
    EXPECT_FALSE(FocusCameraOnLastAlert(g, kW, kH));
    EXPECT_EQ(g.camera.x, 100.0f);
    EXPECT_EQ(g.camera.y, 50.0f);
    EXPECT_EQ(g.notice, std::string("No recent attacks"));
    EXPECT_GT(g.noticeTimer, 0.0f);
}

TEST(AlertFocus, CentersOnTheLastAttackWithinTheMapAndAboveTheHud) {
    GameState g = MakeGame();    g.camera.bottomInset = kHudPanelHeight;    RegisterAttackAlert(g, 1000.0f, 600.0f, false);
    ASSERT_TRUE(FocusCameraOnLastAlert(g, kW, kH));
    EXPECT_NEAR(g.camera.x, 256.0f, 1e-3f);    EXPECT_NEAR(g.camera.y, 600.0f - (kH - kHudPanelHeight) * 0.5f, 1e-3f);}

TEST(AlertFocus, ClampsAtTheMapCorner) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    g.camera.x = 200.0f;
    g.camera.y = 200.0f;
    RegisterAttackAlert(g, 10.0f, 10.0f, false);
    ASSERT_TRUE(FocusCameraOnLastAlert(g, kW, kH));
    EXPECT_EQ(g.camera.x, 0.0f);
    EXPECT_EQ(g.camera.y, 0.0f);
}

TEST(AlertFocus, StillWorksAfterTheAlertExpired) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    RegisterAttackAlert(g, 700.0f, 500.0f, false);
    UpdateAlerts(g, kAlertLifetime + 1.0f);
    ASSERT_TRUE(g.alerts.empty());
    EXPECT_TRUE(FocusCameraOnLastAlert(g, kW, kH));
    EXPECT_NEAR(g.camera.x, 60.0f, 1e-3f);}

TEST(AlertFocus, IgnoresTheAttackOnceEveryVictimThereIsDead) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    const EntityId a = SpawnAt(g, 700.0f, 500.0f, Team::Player);
    const EntityId b = SpawnAt(g, 740.0f, 500.0f, Team::Player);
    RegisterAttackAlert(g, 700.0f, 500.0f, false, a);
    RegisterAttackAlert(g, 740.0f, 500.0f, false, b);
    U(g, a).TakeDamage(100000, kNoEntity);
    EXPECT_TRUE(FocusCameraOnLastAlert(g, kW, kH)) << "b vẫn sống: vẫn nhảy tới";
    U(g, b).TakeDamage(100000, kNoEntity);
    g.camera.x = 100.0f;
    g.camera.y = 50.0f;
    EXPECT_FALSE(FocusCameraOnLastAlert(g, kW, kH)) << "chết hết: không nhảy nữa";
    EXPECT_EQ(g.camera.x, 100.0f);
    EXPECT_EQ(g.camera.y, 50.0f);
    EXPECT_EQ(g.notice, std::string("No recent attacks"));
}

TEST(AlertFocus, AnAttackFarAwayStartsANewVictimList) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    const EntityId a = SpawnAt(g, 200.0f, 200.0f, Team::Player);
    const EntityId b = SpawnAt(g, 1400.0f, 900.0f, Team::Player);
    RegisterAttackAlert(g, 200.0f, 200.0f, false, a);
    RegisterAttackAlert(g, 1400.0f, 900.0f, false, b);
    U(g, b).TakeDamage(100000, kNoEntity);
    EXPECT_FALSE(FocusCameraOnLastAlert(g, kW, kH)) << "a còn sống nhưng ở chỗ khác, chỗ mới nhất đã chết hết";
}

TEST(AlertFocus, GoesToTheNewestAttack) {
    GameState g = MakeGame();
    g.camera.bottomInset = kHudPanelHeight;
    RegisterAttackAlert(g, 200.0f, 200.0f, false);
    RegisterAttackAlert(g, 1400.0f, 900.0f, false);
    ASSERT_TRUE(FocusCameraOnLastAlert(g, kW, kH));
    EXPECT_EQ(g.camera.x, 256.0f);}


namespace {
    AttackAlert At(float x, float y) { AttackAlert a; a.x = x; a.y = y; return a; }
    constexpr float kViewW = 1280.0f;
    constexpr float kViewH = 588.0f;
    constexpr float kMargin = 24.0f;
}

TEST(AlertMarker, OnScreenIsDrawnWhereItIs) {
    const AlertMarker m = ComputeAlertMarker(At(500.0f, 300.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin);
    EXPECT_TRUE(m.onScreen);
    EXPECT_EQ(m.x, 500.0f);
    EXPECT_EQ(m.y, 300.0f);
}

TEST(AlertMarker, CameraOffsetShiftsToScreenCoordinates) {
    const AlertMarker m = ComputeAlertMarker(At(700.0f, 400.0f), 500.0f, 100.0f, kViewW, kViewH, kMargin);
    EXPECT_TRUE(m.onScreen);
    EXPECT_EQ(m.x, 200.0f);
    EXPECT_EQ(m.y, 300.0f);
}

TEST(AlertMarker, ViewEdgesAreHalfOpen) {
    EXPECT_TRUE(ComputeAlertMarker(At(0.0f, 0.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin).onScreen);
    EXPECT_FALSE(ComputeAlertMarker(At(kViewW, 100.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin).onScreen);
    EXPECT_FALSE(ComputeAlertMarker(At(100.0f, kViewH), 0.0f, 0.0f, kViewW, kViewH, kMargin).onScreen);
    EXPECT_FALSE(ComputeAlertMarker(At(-0.5f, 100.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin).onScreen);
}

TEST(AlertMarker, ArrowSitsOnTheInsetEdgeFacingTheAlert) {
    const float cx = kViewW * 0.5f, cy = kViewH * 0.5f;
    {
        const AlertMarker m = ComputeAlertMarker(At(3000.0f, cy), 0.0f, 0.0f, kViewW, kViewH, kMargin);        EXPECT_FALSE(m.onScreen);
        EXPECT_NEAR(m.x, kViewW - kMargin, 1e-3f);
        EXPECT_NEAR(m.y, cy, 1e-3f);
        EXPECT_NEAR(m.dirX, 1.0f, 1e-5f);
        EXPECT_NEAR(m.dirY, 0.0f, 1e-5f);
    }
    {
        const AlertMarker m = ComputeAlertMarker(At(-1000.0f, cy), 0.0f, 0.0f, kViewW, kViewH, kMargin);        EXPECT_NEAR(m.x, kMargin, 1e-3f);
        EXPECT_NEAR(m.dirX, -1.0f, 1e-5f);
    }
    {
        const AlertMarker m = ComputeAlertMarker(At(cx, -500.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin);        EXPECT_NEAR(m.y, kMargin, 1e-3f);
        EXPECT_NEAR(m.x, cx, 1e-3f);
        EXPECT_NEAR(m.dirY, -1.0f, 1e-5f);
    }
    {
        const AlertMarker m = ComputeAlertMarker(At(cx, 2000.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin);        EXPECT_NEAR(m.y, kViewH - kMargin, 1e-3f);
        EXPECT_NEAR(m.dirY, 1.0f, 1e-5f);
    }
}

TEST(AlertMarker, DiagonalAlertProjectsOntoTheNearerEdge) {
    const AlertMarker m = ComputeAlertMarker(At(3000.0f, 3000.0f), 0.0f, 0.0f, kViewW, kViewH, kMargin);
    EXPECT_FALSE(m.onScreen);
    EXPECT_NEAR(m.y, kViewH - kMargin, 1e-2f);    EXPECT_GT(m.x, kMargin);
    EXPECT_LT(m.x, kViewW - kMargin);
}

TEST(AlertMarker, EmptyViewDrawsNothing) {
    const AlertMarker m = ComputeAlertMarker(At(50.0f, 50.0f), 0.0f, 0.0f, 0.0f, 0.0f, kMargin);
    EXPECT_FALSE(m.onScreen);
    EXPECT_EQ(m.dirX, 0.0f);
    EXPECT_EQ(m.dirY, 0.0f);
    const AlertMarker n = ComputeAlertMarker(At(50.0f, 50.0f), 0.0f, 0.0f, 800.0f, -10.0f, kMargin);    EXPECT_FALSE(n.onScreen);
    EXPECT_EQ(n.dirX, 0.0f);
}

TEST(AlertMarker, HugeMarginStillStaysInsideTheView) {
    const AlertMarker m = ComputeAlertMarker(At(5000.0f, -4000.0f), 0.0f, 0.0f, 100.0f, 60.0f, 500.0f);
    EXPECT_FALSE(m.onScreen);
    EXPECT_GE(m.x, 0.0f);
    EXPECT_LE(m.x, 100.0f);
    EXPECT_GE(m.y, 0.0f);
    EXPECT_LE(m.y, 60.0f);
}

TEST(AlertMarker, RandomOffscreenAlertsAlwaysLandOnTheInsetBorderOnTheRightRay) {
    Rng rng(777);
    for (int i = 0; i < 3000; ++i) {
        const float vw = rng.Float(200.0f, 1900.0f), vh = rng.Float(100.0f, 1000.0f);
        const float camX = rng.Float(0.0f, 500.0f), camY = rng.Float(0.0f, 500.0f);
        const AttackAlert a = At(rng.Float(-3000.0f, 4000.0f), rng.Float(-3000.0f, 4000.0f));
        const AlertMarker m = ComputeAlertMarker(a, camX, camY, vw, vh, kMargin);
        const float sx = a.x - camX, sy = a.y - camY;
        const bool inside = sx >= 0.0f && sx < vw && sy >= 0.0f && sy < vh;
        ASSERT_EQ(m.onScreen, inside);
        if (inside) continue;

        const float cx = vw * 0.5f, cy = vh * 0.5f;
        EXPECT_NEAR(std::hypot(m.dirX, m.dirY), 1.0f, 1e-4f);
        EXPECT_GE(m.x, kMargin - 1e-2f);
        EXPECT_LE(m.x, vw - kMargin + 1e-2f);
        EXPECT_GE(m.y, kMargin - 1e-2f);
        EXPECT_LE(m.y, vh - kMargin + 1e-2f);
        const bool onBorder = std::abs(m.x - kMargin) < 1e-2f || std::abs(m.x - (vw - kMargin)) < 1e-2f ||
            std::abs(m.y - kMargin) < 1e-2f || std::abs(m.y - (vh - kMargin)) < 1e-2f;
        EXPECT_TRUE(onBorder) << "marker " << m.x << "," << m.y << " in view " << vw << "x" << vh;
        const float rx = m.x - cx, ry = m.y - cy;
        EXPECT_NEAR(rx * m.dirY - ry * m.dirX, 0.0f, 0.05f);
        EXPECT_GE(rx * m.dirX + ry * m.dirY, -1e-3f);
    }
}


TEST(AlertSimulation, EnemyHittingAPlayerUnitRaisesAnAlertAtThatUnit) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    bool raised = false;
    for (int i = 0; i < 300 && !raised; ++i) {
        StepSimulation(g, kTickDt);
        raised = !g.alerts.empty();
    }
    ASSERT_TRUE(raised);
    ASSERT_EQ(g.alerts.size(), 1u);
    const Unit& soldier = U(g, d.player);
    EXPECT_LT(soldier.HpValue, soldier.HpMax);    EXPECT_NEAR(g.alerts[0].x, soldier.x, 1.0f);
    EXPECT_NEAR(g.alerts[0].y, soldier.y, 1.0f);
    EXPECT_FALSE(g.alerts[0].building);
    EXPECT_TRUE(g.hasLastAlert);
    EXPECT_EQ(g.alertText, std::string("Your units are under attack!"));
    EXPECT_GT(g.alertTextTimer, 0.0f);
}

TEST(AlertSimulation, PlayerHittingAnEnemyDoesNotAlert) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    U(g, d.enemy).Damage = 0;    U(g, d.player).OrderAttack(d.enemy);
    const int hpBefore = U(g, d.enemy).HpValue;
    Steps(g, 200);
    EXPECT_LT(U(g, d.enemy).HpValue, hpBefore);    EXPECT_TRUE(g.alerts.empty());
    EXPECT_FALSE(g.hasLastAlert);
}

TEST(AlertSimulation, ZeroDamageHitsDoNotAlert) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    U(g, d.enemy).Damage = 0;
    U(g, d.player).Damage = 0;
    Steps(g, 200);
    EXPECT_EQ(U(g, d.player).HpValue, U(g, d.player).HpMax);
    EXPECT_TRUE(g.alerts.empty());
}

TEST(AlertSimulation, EnemyFightingEnemyDoesNotAlert) {
    GameState g = MakeGame();
    SpawnAt(g, 400.0f, 400.0f, Team::Enemy);
    SpawnAt(g, 440.0f, 400.0f, Team::Enemy);    Steps(g, 200);
    EXPECT_TRUE(g.alerts.empty());
}

TEST(AlertSimulation, ContinuousFightKeepsASingleFreshAlertWithEveryHitCounted) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    Unit& soldier = U(g, d.player);
    soldier.HpMax = soldier.HpValue = 100000;    soldier.Damage = 0;    const int perHit = std::max(1, U(g, d.enemy).Damage - soldier.Armor);
    Steps(g, 300);    ASSERT_EQ(g.alerts.size(), 1u);
    const int taken = 100000 - U(g, d.player).HpValue;
    ASSERT_GT(taken, 0);
    EXPECT_EQ(taken % perHit, 0);
    EXPECT_EQ(g.alerts[0].hits, taken / perHit);    EXPECT_GE(g.alerts[0].hits, 5);
    EXPECT_LE(g.alerts[0].age, U(g, d.enemy).Cooldown + 0.2f);}

TEST(AlertSimulation, KillingBlowStillAlertsAtTheSpotWhereTheUnitFell) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    Unit& soldier = U(g, d.player);
    soldier.HpMax = soldier.HpValue = 3;    soldier.Damage = 0;
    const float x = soldier.x, y = soldier.y;
    Steps(g, 120);
    const Unit* fallen = g.FindUnit(d.player);    EXPECT_TRUE(fallen == nullptr || !fallen->IsAlive());
    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_NEAR(g.alerts[0].x, x, 1.0f);
    EXPECT_NEAR(g.alerts[0].y, y, 1.0f);
}

TEST(AlertSimulation, AlertsAgeWithTicksAndExpire) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 500.0f, 500.0f, false);
    Steps(g, kTickRate);    ASSERT_EQ(g.alerts.size(), 1u);
    EXPECT_NEAR(g.alerts[0].age, 1.0f, 0.02f);
    EXPECT_NEAR(g.alertTextTimer, kAlertBannerTime - 1.0f, 0.02f);
    Steps(g, static_cast<int>(kAlertLifetime) * kTickRate);
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_EQ(g.alertTextTimer, 0.0f);
}

TEST(AlertSimulation, AlertsAlsoWorkWithFogOfWarOn) {
    GameState g = MakeGame();
    const Duel d = MakeDuel(g);
    g.fog.enabled = true;
    ResetFog(g);
    Steps(g, 300);
    EXPECT_LT(U(g, d.player).HpValue, U(g, d.player).HpMax);
    EXPECT_FALSE(g.alerts.empty());
}

TEST(AlertSimulation, NewMatchClearsAlerts) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 500.0f, 500.0f, false);
    ASSERT_FALSE(g.alerts.empty());
    InitializeWorld(g);
    EXPECT_TRUE(g.alerts.empty());
    EXPECT_FALSE(g.hasLastAlert);
    EXPECT_TRUE(g.alertText.empty());
    EXPECT_EQ(g.alertTextTimer, 0.0f);
}


TEST(AlertRender, DrawingWithAlertsNeverCrashes) {
    GameState g = MakeGame();
    SpawnAt(g, 300.0f, 300.0f, Team::Player);
    RegisterAttackAlert(g, 300.0f, 300.0f, false);    RegisterAttackAlert(g, 1500.0f, 1000.0f, true);    RegisterAttackAlert(g, 5.0f, 5.0f, false);    g.camera.bottomInset = kHudPanelHeight;
    RenderGame(nullptr, g, kW, kH);
    RenderGame(nullptr, g, 640, 480);
    RenderGame(nullptr, g, 320, 200);
    RenderGame(nullptr, g, 100, 100);    g.placement.active = true;    g.placement.buildingType = 0;
    RenderGame(nullptr, g, kW, kH);
    RenderGame(nullptr, g, 400, 300);
    g.debugMode = true;
    RenderGame(nullptr, g, kW, kH);
    DrawMinimap(nullptr, g, HudMinimapView(g, kW, kH), kW, kH);
    SUCCEED();
}

TEST(AlertRender, EveryAgeOfAnAlertDrawsFine) {
    GameState g = MakeGame();
    RegisterAttackAlert(g, 700.0f, 500.0f, false);
    RegisterAttackAlert(g, 1500.0f, 1000.0f, false);
    for (int i = 0; i < kTickRate * 6; ++i) {
        UpdateAlerts(g, kTickDt);
        RenderGame(nullptr, g, kW, kH);
    }
    EXPECT_TRUE(g.alerts.empty());
}

TEST(AlertStress, RandomEventsKeepTheInvariants) {
    const char* env = std::getenv("ALERT_STRESS_SCENARIOS");
    const int scenarios = env ? std::max(1, std::atoi(env)) : 60;
    for (int sc = 0; sc < scenarios; ++sc) {
        Rng rng(static_cast<std::uint32_t>(9000 + sc * 31));
        GameState g = MakeGame();
        Waypoint last{ 0.0f, 0.0f };
        bool any = false;
        for (int step = 0; step < 400; ++step) {
            const int what = rng.Int(1, 100);
            if (what <= 30) {
                last = { rng.Float(0.0f, 1536.0f), rng.Float(0.0f, 1024.0f) };
                RegisterAttackAlert(g, last.x, last.y, rng.Chance(20));
                any = true;
                ASSERT_EQ(g.lastAlertPos.x, last.x);
                ASSERT_EQ(g.lastAlertPos.y, last.y);
            }
            else if (what <= 90) {
                UpdateAlerts(g, rng.Float(0.0f, 0.5f));
            }
            else if (what <= 95) {
                g.camera.bottomInset = kHudPanelHeight;
                FocusCameraOnLastAlert(g, rng.Int(200, 1900), rng.Int(200, 1100));
                ASSERT_GE(g.camera.x, 0.0f);
                ASSERT_GE(g.camera.y, 0.0f);
            }
            else if (what <= 97) {
                ClearAlerts(g);
                any = false;
            }
            else {
                RenderGame(nullptr, g, rng.Int(100, 1900), rng.Int(100, 1100));
            }

            ASSERT_LE(g.alerts.size(), kMaxAlerts);
            for (const auto& a : g.alerts) {
                ASSERT_GE(a.age, 0.0f);
                ASSERT_LT(a.age, kAlertLifetime);
                ASSERT_GE(a.hits, 1);
            }
            ASSERT_GE(g.alertTextTimer, 0.0f);
            ASSERT_LE(g.alertTextTimer, kAlertBannerTime);
            ASSERT_EQ(g.hasLastAlert, any);
        }
    }
}
