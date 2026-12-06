// Kiểm thử các lệnh chiến đấu của người chơi (bước 2): Stop (S), Hold position (H), Attack-move (A + chuột trái).
// Không cần cửa sổ / SDL thật. Gồm:
//   - Unit: OrderStop / OrderHold / EnterAttackMove, chế độ chiến đấu bị lệnh mới của người chơi hủy ra sao
//   - OrderAttackMoveTo (game/PathService.*) và IssueStopOrder / IssueHoldOrder / IssueAttackMoveOrder (game/Orders.*)
//   - phím S / H / A và chế độ chờ chọn điểm Attack-move (game/Commands.*)
//   - va chạm: lính giữ vị trí không bị đẩy lệch hẳn (game/Movement.cpp)
//   - kịch bản mô phỏng: Stop giữa đường / lúc đào mỏ, Hold không đuổi theo, Attack-move đánh dọc đường rồi tới đích
//     (kể cả khi gặp địch không với tới được), nhóm nhỏ và nhóm dùng FlowField
//   - stress ngẫu nhiên: lệnh bừa trên bản đồ bừa, kiểm các bất biến (không ai trong tường, lính Hold không bao giờ tự đi...)
//   - kẻ địch gọi đồng bọn khi bị đánh (CallForHelp) và đường nhìn của kẻ địch bị tường che, chạy bằng mô phỏng thật
//   - đơn vị đánh xa (Archer, khóa projectile): bắn đạn bay, sát thương khi đạn tới, đạn rơi khi mục tiêu chết, lùi lại giữ khoảng cách khi bị áp sát (cuối file)
// Chạy: CombatTests (thêm --gtest_filter=... để chọn). Số ván stress: biến môi trường COMBAT_STRESS_SCENARIOS (mặc định 40).
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "Pathfinder.h"
#include "TileMap.h"
#include "entity/UnitType.h"
#include "game/Ai.h"
#include "game/Commands.h"
#include "game/Construction.h"
#include "game/GameState.h"
#include "game/Movement.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Render.h"
#include "game/Selection.h"
#include "game/Simulation.h"
#include "game/Work.h"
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

    // '.' cỏ, ',' đất, '~' nước, '#' đá.
    TileMap MakeMap(const std::vector<std::string>& rows) {
        TileMap m;
        m.rows = static_cast<int>(rows.size());
        m.cols = static_cast<int>(rows[0].size());
        m.tileSize = 64.0f;
        for (const auto& line : rows) {
            for (char c : line) m.data.push_back(c == '#' ? Tile::Rock : c == '~' ? Tile::Water : c == ',' ? Tile::Dirt : Tile::Grass);
        }
        return m;
    }

    std::vector<std::string> Blank(int rows, int cols, char fill = '.') {
        return std::vector<std::string>(static_cast<size_t>(rows), std::string(static_cast<size_t>(cols), fill));
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

    GameState MakeGame(const TileMap& map, int gold = 0) {
        GameState g;
        g.map = map;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.economyActive = true;
        g.Gold(Team::Player) = gold;
        return g;
    }

    GameState OpenGame(int rows = 16, int cols = 24) { return MakeGame(MakeMap(Blank(rows, cols))); }

    int UnitIdx(const GameState& g, const char* name) { return g.unitTypes.IndexOf(name); }
    int BuildIdx(const GameState& g, const char* name) { return g.buildingTypes.IndexOf(name); }

    // Thêm lính và trả về ID (tham chiếu Unit mất hiệu lực ở lần AddUnit kế tiếp).
    EntityId Spawn(GameState& g, Team team, Waypoint p, const char* type) {
        return g.AddUnit(p.x, p.y, team, UnitIdx(g, type)).id;
    }
    Unit& U(GameState& g, EntityId id) { return *g.FindUnit(id); }
    bool Alive(const GameState& g, EntityId id) { const Unit* u = g.FindUnit(id); return u && u->IsAlive(); }
    float DistTo(const Unit& u, Waypoint p) { return std::hypot(u.x - p.x, u.y - p.y); }
    float Dist(const Unit& a, const Unit& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    // Bản "an toàn" cho các kịch bản mô phỏng: lính có thể đã chết / bị gỡ (khi code sai), test vẫn phải thất bại gọn gàng chứ không crash.
    float DistToId(const GameState& g, EntityId id, Waypoint p) { const Unit* u = g.FindUnit(id); return u ? DistTo(*u, p) : 1e9f; }
    bool Untouched(const GameState& g, EntityId id) { const Unit* u = g.FindUnit(id); return u && u->IsAlive() && u->HpValue == u->HpMax; }

    Building& Prebuilt(GameState& g, const char* type, int row, int col, Team team = Team::Player) {
        PlaceResult r = PlaceResult::Ok;
        Building* b = PlaceBuilding(g, BuildIdx(g, type), row, col, team, true, &r);
        EXPECT_TRUE(b != nullptr) << "prebuilt " << type << " failed, result " << static_cast<int>(r);
        return *g.FindBuilding(b ? b->id : g.buildings.back().id);
    }

    void Run(GameState& g, int ticks) { for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt); }
    void RunSeconds(GameState& g, float seconds) { Run(g, static_cast<int>(seconds * static_cast<float>(kTickRate))); }

    // Chạy tới khi pred() đúng. Trả về số giây đã chạy, hoặc -1 nếu hết maxSeconds mà vẫn chưa đúng.
    float RunUntil(GameState& g, float maxSeconds, const std::function<bool()>& pred) {
        const int maxTicks = static_cast<int>(maxSeconds * static_cast<float>(kTickRate));
        for (int t = 0; t < maxTicks; ++t) {
            if (pred()) return static_cast<float>(t) * kTickDt;
            StepSimulation(g, kTickDt);
        }
        return pred() ? maxSeconds : -1.0f;
    }

    int UnitsInsideWalls(const GameState& g) {
        int n = 0;
        for (const auto& u : g.units) if (u.IsAlive() && !g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++n;
        return n;
    }

    bool IdsUniqueAndSorted(const GameState& g) {
        EntityId prev = 0;
        for (const auto& u : g.units) {
            if (u.id == kNoEntity || u.id <= prev) return false;
            prev = u.id;
        }
        return true;
    }

    // Lính đứng yên hẳn: không đường đi, không lệnh đi, không chờ đường.
    bool IsStationary(const Unit& u) { return u.path.empty() && !u.hasMoveGoal && !u.pathPending; }

    int CountAlive(const GameState& g, Team team) { return g.CountUnits(team, true); }
}

// ===========================================================================
// 1. Unit: OrderStop / OrderHold / EnterAttackMove và việc chế độ chiến đấu bị hủy
// ===========================================================================
TEST(UnitStop, CancelsMoveOrderAndPendingPathRequest) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    OrderMoveTo(g, U(g, id), 900.0f, 300.0f);
    ASSERT_TRUE(U(g, id).hasMoveGoal);
    ASSERT_TRUE(U(g, id).pathPending);
    U(g, id).OrderStop();
    EXPECT_TRUE(IsStationary(U(g, id)));
    ProcessPathRequests(g);                        // yêu cầu đã xếp hàng giờ lỗi thời: bị bỏ qua
    EXPECT_TRUE(U(g, id).path.empty());
    EXPECT_TRUE(!U(g, id).hasMoveGoal);
}

TEST(UnitStop, CancelsFollowedPath) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    OrderMoveTo(g, U(g, id), 900.0f, 300.0f);
    ::Run(g, 2);                                     // đã có đường đi và đang đi
    ASSERT_TRUE(!U(g, id).path.empty());
    U(g, id).OrderStop();
    EXPECT_TRUE(IsStationary(U(g, id)));
    EXPECT_EQ(U(g, id).unstickCount, 0);
}

TEST(UnitStop, CancelsAttackOrder) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId foe = Spawn(g, Team::Enemy, Center(5, 12), "Worker");
    U(g, id).OrderAttack(foe, false);
    U(g, id).OrderStop();
    EXPECT_TRUE(!U(g, id).HasTarget());
    EXPECT_TRUE(!U(g, id).autoTarget);
}

TEST(UnitStop, InterruptsSwingInProgress_ButKeepsCooldown) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    U(g, id).state = UnitState::Attack;
    U(g, id).cooldownLeft = 0.7f;
    U(g, id).OrderStop();
    EXPECT_EQ(U(g, id).state, UnitState::Idle);
    EXPECT_FLOAT_EQ(U(g, id).cooldownLeft, 0.7f);  // bấm Stop liên tục không giúp đánh nhanh hơn
}

TEST(UnitStop, CancelsWorkerJob) {
    GameState g = OpenGame();
    Prebuilt(g, "Townhall", 2, 2);
    g.AddResource(2, 8, 500);
    const EntityId w = Spawn(g, Team::Player, Center(6, 5), "Worker");
    OrderGather(U(g, w), g.resources[0].id);
    ASSERT_EQ(U(g, w).job.kind, JobKind::Gather);
    U(g, w).OrderStop();
    EXPECT_EQ(U(g, w).job.kind, JobKind::None);
}

TEST(UnitStop, ResetsHoldAndAttackMove) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId b = Spawn(g, Team::Player, Center(6, 5), "Soldier");
    U(g, a).OrderHold();
    U(g, b).EnterAttackMove(500, 500);
    U(g, b).attackMoveEngaged = true;
    U(g, a).OrderStop();
    U(g, b).OrderStop();
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
    EXPECT_EQ(U(g, b).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, b).attackMoveEngaged);
}

TEST(UnitHold, ClearsMovementAndJobAndEntersHold) {
    GameState g = OpenGame();
    Prebuilt(g, "Townhall", 2, 2);
    g.AddResource(2, 8, 500);
    const EntityId w = Spawn(g, Team::Player, Center(6, 5), "Worker");
    OrderGather(U(g, w), g.resources[0].id);
    OrderMoveTo(g, U(g, w), 900.0f, 300.0f);       // (đổi lệnh: việc đang làm không bị xóa bởi OrderMoveTo)
    ASSERT_TRUE(U(g, w).pathPending);
    U(g, w).OrderHold();
    EXPECT_TRUE(U(g, w).IsHolding());
    EXPECT_TRUE(IsStationary(U(g, w)));
    EXPECT_EQ(U(g, w).job.kind, JobKind::None);
    ProcessPathRequests(g);
    EXPECT_TRUE(U(g, w).path.empty());             // yêu cầu tìm đường cũ không còn hiệu lực
}

TEST(UnitHold, KeepsCurrentTargetAsAutomaticOne) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId foe = Spawn(g, Team::Enemy, Center(5, 6), "Worker");
    U(g, id).OrderAttack(foe, false);
    U(g, id).OrderHold();
    EXPECT_EQ(U(g, id).attackTargetId, foe);
    EXPECT_TRUE(U(g, id).autoTarget);
}

TEST(UnitHold, WithoutTargetStaysWithoutTarget) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    U(g, id).OrderHold();
    EXPECT_TRUE(!U(g, id).HasTarget());
    EXPECT_TRUE(!U(g, id).autoTarget);
}

TEST(UnitHold, DoesNotInterruptSwingInProgress) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    U(g, id).state = UnitState::Attack;
    U(g, id).OrderHold();
    EXPECT_EQ(U(g, id).state, UnitState::Attack);
}

TEST(UnitAttackMove, EnterAttackMoveOnlySetsModeAndGoal) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    OrderMoveTo(g, U(g, id), 700.0f, 400.0f);
    U(g, id).EnterAttackMove(700.0f, 400.0f);
    const Unit& u = U(g, id);
    EXPECT_TRUE(u.IsAttackMoving());
    EXPECT_TRUE(u.attackMoveGoal.x == 700.0f && u.attackMoveGoal.y == 400.0f);
    EXPECT_TRUE(!u.attackMoveEngaged);
    EXPECT_TRUE(u.hasMoveGoal);                    // không đụng tới lệnh đi đã ra
    EXPECT_TRUE(u.pathPending);
}

TEST(UnitAttackMove, EnterAttackMoveAlwaysStartsFresh) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    U(g, id).EnterAttackMove(100.0f, 100.0f);
    U(g, id).attackMoveEngaged = true;                // đang bận đánh giữa đường của lệnh cũ
    U(g, id).EnterAttackMove(700.0f, 400.0f);         // lệnh Attack-move mới: không thừa hưởng việc "đang bận" của lệnh cũ
    EXPECT_TRUE(!U(g, id).attackMoveEngaged);
    EXPECT_TRUE(U(g, id).attackMoveGoal.x == 700.0f && U(g, id).attackMoveGoal.y == 400.0f);
}

TEST(UnitCombatMode, MoveOrdersAndPlayerAttackOrdersResetIt) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId foe = Spawn(g, Team::Enemy, Center(5, 12), "Worker");
    auto armed = [&](bool hold) {
        U(g, id).ResetCombatMode();
        if (hold) U(g, id).OrderHold(); else { U(g, id).EnterAttackMove(500, 500); U(g, id).attackMoveEngaged = true; }
    };
    for (bool hold : { true, false }) {
        armed(hold);
        U(g, id).StartMoveOrder(100, 100);
        EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal) << "StartMoveOrder, hold=" << hold;
        EXPECT_TRUE(!U(g, id).attackMoveEngaged);

        armed(hold);
        U(g, id).OrderMove({ Waypoint{ 100, 100 } });
        EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal) << "OrderMove, hold=" << hold;

        armed(hold);
        U(g, id).OrderMove({});                    // như khi thợ nhận việc mới
        EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal) << "OrderMove(empty), hold=" << hold;

        armed(hold);
        U(g, id).OrderAttack(foe, false);
        EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal) << "OrderAttack(player), hold=" << hold;
        EXPECT_TRUE(!U(g, id).attackMoveEngaged);
    }
}

TEST(UnitCombatMode, AutomaticAttackAndClearTargetKeepIt) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId foe = Spawn(g, Team::Enemy, Center(5, 12), "Worker");
    U(g, id).OrderHold();
    U(g, id).OrderAttack(foe, true);
    EXPECT_TRUE(U(g, id).IsHolding());
    U(g, id).ClearTarget();
    EXPECT_TRUE(U(g, id).IsHolding());

    U(g, id).EnterAttackMove(500, 500);
    U(g, id).attackMoveEngaged = true;
    U(g, id).OrderAttack(foe, true);
    EXPECT_TRUE(U(g, id).IsAttackMoving());
    EXPECT_TRUE(U(g, id).attackMoveEngaged);
    U(g, id).ClearTarget();
    EXPECT_TRUE(U(g, id).IsAttackMoving());
    EXPECT_TRUE(U(g, id).attackMoveEngaged);
}

TEST(UnitCombatMode, DeathResetsIt) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    const EntityId b = Spawn(g, Team::Player, Center(6, 5), "Soldier");
    U(g, a).OrderHold();
    U(g, b).EnterAttackMove(500, 500);
    U(g, b).attackMoveEngaged = true;
    U(g, a).HpValue = 0;
    U(g, b).HpValue = 0;
    U(g, a).UpdateState(kTickDt, nullptr, false);
    U(g, b).UpdateState(kTickDt, nullptr, false);
    EXPECT_EQ(U(g, a).state, UnitState::Dead);
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
    EXPECT_EQ(U(g, b).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, b).attackMoveEngaged);
}

TEST(UnitCombatMode, DefaultsToNormal) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, id).IsHolding());
    EXPECT_TRUE(!U(g, id).IsAttackMoving());
    EXPECT_TRUE(!U(g, id).attackMoveEngaged);
}

// ===========================================================================
// 2. OrderAttackMoveTo
// ===========================================================================
TEST(OrderAttackMoveTo, QueuesPathRequestAndEntersMode) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 2), "Soldier");
    OrderAttackMoveTo(g, U(g, id), 900.0f, 400.0f);
    const Unit& u = U(g, id);
    EXPECT_TRUE(u.IsAttackMoving());
    EXPECT_TRUE(u.attackMoveGoal.x == 900.0f && u.attackMoveGoal.y == 400.0f);
    EXPECT_TRUE(u.hasMoveGoal);
    EXPECT_TRUE(u.moveGoal.x == 900.0f && u.moveGoal.y == 400.0f);
    EXPECT_TRUE(u.pathPending);
    ASSERT_EQ(g.pathQueue.size(), 1u);
    EXPECT_EQ(g.pathQueue.front().purpose, PathPurpose::Move);
    EXPECT_EQ(g.pathQueue.front().unit, id);
}

TEST(OrderAttackMoveTo, PathIsServedAndLeadsToGoal) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 2), "Soldier");
    OrderAttackMoveTo(g, U(g, id), 900.0f, 400.0f);
    ProcessPathRequests(g);
    ASSERT_TRUE(!U(g, id).path.empty());
    EXPECT_TRUE(U(g, id).IsAttackMoving());        // nhận đường đi không làm mất chế độ
    const Waypoint last = U(g, id).path.back();
    EXPECT_NEAR(last.x, 900.0f, 1.0f);
    EXPECT_NEAR(last.y, 400.0f, 1.0f);
}

TEST(OrderAttackMoveTo, ReplacesHoldAndPreviousAttackMove) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 2), "Soldier");
    U(g, id).OrderHold();
    OrderAttackMoveTo(g, U(g, id), 900.0f, 400.0f);
    EXPECT_TRUE(U(g, id).IsAttackMoving());
    EXPECT_TRUE(!U(g, id).IsHolding());
    U(g, id).attackMoveEngaged = true;
    OrderAttackMoveTo(g, U(g, id), 300.0f, 800.0f);
    EXPECT_TRUE(U(g, id).attackMoveGoal.x == 300.0f && U(g, id).attackMoveGoal.y == 800.0f);
    EXPECT_TRUE(!U(g, id).attackMoveEngaged);
    EXPECT_EQ(g.pathQueue.size(), 2u);             // OrderHold không xin đường; 2 lệnh Attack-move xếp 2 yêu cầu, chỉ cái mới nhất còn hiệu lực
    ProcessPathRequests(g);
    ASSERT_TRUE(!U(g, id).path.empty());
    EXPECT_NEAR(U(g, id).path.back().x, 300.0f, 1.0f);
}

TEST(OrderAttackMoveTo, PlainMoveAfterwardsReturnsToNormal) {
    GameState g = OpenGame();
    const EntityId id = Spawn(g, Team::Player, Center(5, 2), "Soldier");
    OrderAttackMoveTo(g, U(g, id), 900.0f, 400.0f);
    OrderMoveTo(g, U(g, id), 300.0f, 300.0f);
    EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal);
}

// ===========================================================================
// 3. IssueStopOrder / IssueHoldOrder / IssueAttackMoveOrder
// ===========================================================================
namespace {
    EntityId SpawnSelected(GameState& g, Waypoint p, const char* type = "Soldier", Team team = Team::Player) {
        const EntityId id = Spawn(g, team, p, type);
        U(g, id).selected = true;
        return id;
    }
}

TEST(IssueStop, OnlySelectedLivePlayerUnitsAreStopped) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId b = SpawnSelected(g, Center(5, 2));
    const EntityId unselected = Spawn(g, Team::Player, Center(6, 2), "Soldier");
    const EntityId enemy = SpawnSelected(g, Center(7, 2), "Grunt", Team::Enemy); // chọn nhầm lính địch cũng không bị điều khiển
    const EntityId dead = SpawnSelected(g, Center(8, 2));
    U(g, dead).HpValue = 0;
    for (EntityId id : { a, b, unselected, enemy }) OrderMoveTo(g, U(g, id), 900.0f, 500.0f);

    EXPECT_EQ(IssueStopOrder(g), 2);
    EXPECT_TRUE(IsStationary(U(g, a)));
    EXPECT_TRUE(IsStationary(U(g, b)));
    EXPECT_TRUE(U(g, unselected).hasMoveGoal);
    EXPECT_TRUE(U(g, enemy).hasMoveGoal);
}

TEST(IssueStop, NothingSelected_ReturnsZero) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(4, 2), "Soldier");
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    EXPECT_EQ(IssueStopOrder(g), 0);
    EXPECT_TRUE(U(g, a).hasMoveGoal);
}

TEST(IssueStop, SelectedBuildingIsIgnored) {
    GameState g = OpenGame();
    Prebuilt(g, "Barracks", 2, 2).selected = true;
    EXPECT_EQ(IssueStopOrder(g), 0);
}

TEST(IssueHold, OnlySelectedLivePlayerUnitsHold) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId unselected = Spawn(g, Team::Player, Center(6, 2), "Soldier");
    const EntityId enemy = SpawnSelected(g, Center(7, 2), "Grunt", Team::Enemy);
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    EXPECT_EQ(IssueHoldOrder(g), 1);
    EXPECT_TRUE(U(g, a).IsHolding());
    EXPECT_TRUE(IsStationary(U(g, a)));
    EXPECT_TRUE(!U(g, unselected).IsHolding());
    EXPECT_TRUE(!U(g, enemy).IsHolding());
}

TEST(IssueHold, NothingSelected_ReturnsZero) {
    GameState g = OpenGame();
    Spawn(g, Team::Player, Center(4, 2), "Soldier");
    EXPECT_EQ(IssueHoldOrder(g), 0);
}

TEST(IssueAttackMove, SmallGroup_EachUnitGetsOwnSlotAsGoal) {
    GameState g = OpenGame();
    std::vector<EntityId> ids;
    for (int i = 0; i < 3; ++i) ids.push_back(SpawnSelected(g, Center(4 + i, 2)));
    const EntityId bystander = Spawn(g, Team::Player, Center(10, 2), "Soldier");
    const Waypoint click = Center(8, 15);

    EXPECT_EQ(IssueAttackMoveOrder(g, click.x, click.y), 3);
    for (size_t i = 0; i < ids.size(); ++i) {
        const Unit& u = U(g, ids[i]);
        EXPECT_TRUE(u.IsAttackMoving());
        EXPECT_TRUE(u.hasMoveGoal);
        EXPECT_TRUE(u.pathPending);
        EXPECT_TRUE(!u.attackMoveEngaged);
        EXPECT_TRUE(u.attackMoveGoal.x == u.moveGoal.x && u.attackMoveGoal.y == u.moveGoal.y); // đi tới đúng chỗ đội hình của mình
        EXPECT_LE(std::hypot(u.attackMoveGoal.x - click.x, u.attackMoveGoal.y - click.y), 200.0f);
        for (size_t j = i + 1; j < ids.size(); ++j) {
            const Unit& o = U(g, ids[j]);
            EXPECT_GT(std::hypot(u.attackMoveGoal.x - o.attackMoveGoal.x, u.attackMoveGoal.y - o.attackMoveGoal.y), 20.0f);
        }
    }
    EXPECT_EQ(U(g, bystander).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, bystander).hasMoveGoal);
}

TEST(IssueAttackMove, LargeGroupUsesFlowFieldAndStillMarksEveryone) {
    GameState g = OpenGame(20, 40);
    std::vector<EntityId> ids;
    const int n = kGroupSearchMinUnits + 4;
    for (int i = 0; i < n; ++i) ids.push_back(SpawnSelected(g, Center(4 + i % 7, 2 + i / 7)));
    const Waypoint click = Center(12, 30);

    EXPECT_EQ(IssueAttackMoveOrder(g, click.x, click.y), n);
    std::set<std::pair<int, int>> goals;
    for (EntityId id : ids) {
        const Unit& u = U(g, id);
        EXPECT_TRUE(u.IsAttackMoving());
        EXPECT_TRUE(u.hasMoveGoal);
        EXPECT_LE(std::hypot(u.attackMoveGoal.x - click.x, u.attackMoveGoal.y - click.y), 320.0f);
        goals.insert({ static_cast<int>(u.attackMoveGoal.x), static_cast<int>(u.attackMoveGoal.y) });
    }
    EXPECT_EQ(goals.size(), static_cast<size_t>(n));   // mỗi lính một vị trí riêng
}

TEST(IssueAttackMove, FoeUnderCursor_AttacksItDirectly) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId b = SpawnSelected(g, Center(5, 2));
    const EntityId foe = Spawn(g, Team::Enemy, Center(8, 12), "Grunt");
    const Waypoint at = Center(8, 12);
    EXPECT_EQ(IssueAttackMoveOrder(g, at.x + 3.0f, at.y - 2.0f), 2);
    for (EntityId id : { a, b }) {
        EXPECT_EQ(U(g, id).attackTargetId, foe);
        EXPECT_TRUE(!U(g, id).autoTarget);            // lệnh của người chơi: đuổi tới cùng
        EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal);
    }
}

TEST(IssueAttackMove, NothingSelected_ReturnsZeroAndChangesNothing) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(4, 2), "Soldier");
    EXPECT_EQ(IssueAttackMoveOrder(g, 700.0f, 500.0f), 0);
    EXPECT_TRUE(!U(g, a).hasMoveGoal);
    EXPECT_TRUE(g.pathQueue.empty());
}

TEST(IssueAttackMove, DeadSelectedUnitsAreSkipped) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId dead = SpawnSelected(g, Center(5, 2));
    U(g, dead).HpValue = 0;
    EXPECT_EQ(IssueAttackMoveOrder(g, 700.0f, 500.0f), 1);
    EXPECT_TRUE(U(g, a).IsAttackMoving());
    EXPECT_TRUE(!U(g, dead).IsAttackMoving());
}

TEST(IssueAttackMove, WorkersLoseTheirJobAndAreMovedToo) {
    GameState g = OpenGame();
    Prebuilt(g, "Townhall", 2, 2);
    g.AddResource(2, 8, 500);
    const EntityId w = SpawnSelected(g, Center(6, 5), "Worker");
    const EntityId s = SpawnSelected(g, Center(7, 5));
    OrderGather(U(g, w), g.resources[0].id);
    EXPECT_EQ(IssueAttackMoveOrder(g, 900.0f, 700.0f), 2);
    EXPECT_EQ(U(g, w).job.kind, JobKind::None);
    EXPECT_TRUE(U(g, w).IsAttackMoving());
    EXPECT_TRUE(U(g, s).IsAttackMoving());
}

TEST(IssueAttackMove, ReplacesHoldAndNewGoalReplacesOld) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    IssueHoldOrder(g);
    ASSERT_TRUE(U(g, a).IsHolding());
    IssueAttackMoveOrder(g, 900.0f, 700.0f);
    EXPECT_TRUE(U(g, a).IsAttackMoving());
    EXPECT_TRUE(!U(g, a).IsHolding());
    const Waypoint first = U(g, a).attackMoveGoal;
    IssueAttackMoveOrder(g, 300.0f, 300.0f);
    EXPECT_TRUE(U(g, a).attackMoveGoal.x != first.x || U(g, a).attackMoveGoal.y != first.y);
    EXPECT_LE(std::hypot(U(g, a).attackMoveGoal.x - 300.0f, U(g, a).attackMoveGoal.y - 300.0f), 100.0f);
}

TEST(IssueOrders, PlainMoveAfterHoldOrAttackMoveReturnsToNormal) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    IssueHoldOrder(g);
    IssueFormationMoveOrder(g, 700.0f, 500.0f);
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
    IssueAttackMoveOrder(g, 900.0f, 700.0f);
    IssueFormationMoveOrder(g, 700.0f, 500.0f);
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, a).attackMoveEngaged);
}

TEST(IssueOrders, RightClickOnFoeAfterHold_ChasesAndReleasesHold) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(8, 3));
    const EntityId foe = Spawn(g, Team::Enemy, Center(8, 10), "Worker");
    IssueHoldOrder(g);
    IssueSmartOrder(g, Center(8, 10).x, Center(8, 10).y);
    EXPECT_EQ(U(g, a).attackTargetId, foe);
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
    ::RunSeconds(g, 1.0f);
    EXPECT_GT(U(g, a).x, Center(8, 3).x + 100.0f);    // thật sự đuổi theo
}

// ===========================================================================
// 4. Phím S / H / A và chế độ chờ chọn điểm Attack-move (game/Commands.*)
// ===========================================================================
TEST(AttackMoveKey, NothingSelected_NotArmedAndTellsPlayer) {
    GameState g = OpenGame();
    Spawn(g, Team::Player, Center(4, 2), "Soldier");
    EXPECT_FALSE(BeginAttackMoveMode(g));
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_GT(g.noticeTimer, 0.0f);
    EXPECT_TRUE(!g.notice.empty());
}

TEST(AttackMoveKey, OnlyBuildingSelected_NotArmed) {
    GameState g = OpenGame();
    Prebuilt(g, "Barracks", 2, 2).selected = true;
    HandleAttackMoveKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(AttackMoveKey, OnlyEnemyOrDeadSelected_NotArmed) {
    GameState g = OpenGame();
    SpawnSelected(g, Center(4, 2), "Grunt", Team::Enemy);
    const EntityId dead = SpawnSelected(g, Center(5, 2));
    U(g, dead).HpValue = 0;
    HandleAttackMoveKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(AttackMoveKey, TogglesWhenUnitsSelected) {
    GameState g = OpenGame();
    SpawnSelected(g, Center(4, 2));
    HandleAttackMoveKey(g);
    EXPECT_TRUE(g.attackMoveArmed);
    HandleAttackMoveKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
    BeginAttackMoveMode(g);
    EXPECT_TRUE(g.attackMoveArmed);
    CancelAttackMoveMode(g);
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(AttackMoveKey, IgnoredWhileInBuildPlacement) {
    GameState g = OpenGame();
    SpawnSelected(g, Center(4, 2), "Worker");
    ASSERT_TRUE(BeginPlacement(g, 0));
    HandleAttackMoveKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_TRUE(g.placement.active);
}

TEST(AttackMoveKey, EnteringBuildPlacementDisarms) {
    GameState g = OpenGame();
    SpawnSelected(g, Center(4, 2), "Worker");
    HandleAttackMoveKey(g);
    ASSERT_TRUE(g.attackMoveArmed);
    HandleBuildKey(g);
    EXPECT_TRUE(g.placement.active);
    EXPECT_FALSE(g.attackMoveArmed);
}

TEST(AttackMoveKey, FailedBuildKeyKeepsArmed) {
    GameState g = OpenGame();
    SpawnSelected(g, Center(4, 2), "Soldier");   // không có thợ nào được chọn
    HandleAttackMoveKey(g);
    ASSERT_TRUE(g.attackMoveArmed);
    HandleBuildKey(g);
    EXPECT_FALSE(g.placement.active);
    EXPECT_TRUE(g.attackMoveArmed);
}

TEST(ConfirmAttackMove, IssuesOrderAndLeavesMode) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId b = SpawnSelected(g, Center(5, 2));
    HandleAttackMoveKey(g);
    ASSERT_TRUE(g.attackMoveArmed);
    EXPECT_TRUE(ConfirmAttackMove(g, 900.0f, 600.0f));
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_TRUE(U(g, a).IsAttackMoving());
    EXPECT_TRUE(U(g, b).IsAttackMoving());
}

TEST(ConfirmAttackMove, NotArmed_DoesNothing) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    EXPECT_FALSE(ConfirmAttackMove(g, 900.0f, 600.0f));
    EXPECT_TRUE(!U(g, a).hasMoveGoal);
    EXPECT_EQ(U(g, a).combatMode, CombatMode::Normal);
}

TEST(ConfirmAttackMove, SelectionGoneAfterArming_FailsWithNoticeAndLeavesMode) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    HandleAttackMoveKey(g);
    ASSERT_TRUE(g.attackMoveArmed);
    U(g, a).selected = false;
    EXPECT_FALSE(ConfirmAttackMove(g, 900.0f, 600.0f));
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_GT(g.noticeTimer, 0.0f);
}

TEST(ConfirmAttackMove, ClickOnFoeAttacksIt) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId foe = Spawn(g, Team::Enemy, Center(8, 12), "Grunt");
    HandleAttackMoveKey(g);
    EXPECT_TRUE(ConfirmAttackMove(g, Center(8, 12).x, Center(8, 12).y));
    EXPECT_EQ(U(g, a).attackTargetId, foe);
}

TEST(StopHoldKeys, StopStopsSelectedUnitsAndDisarms) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    HandleAttackMoveKey(g);
    HandleStopKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_TRUE(IsStationary(U(g, a)));
}

TEST(StopHoldKeys, HoldHoldsSelectedUnitsAndDisarms) {
    GameState g = OpenGame();
    const EntityId a = SpawnSelected(g, Center(4, 2));
    const EntityId other = Spawn(g, Team::Player, Center(6, 2), "Soldier");
    HandleAttackMoveKey(g);
    HandleHoldKey(g);
    EXPECT_FALSE(g.attackMoveArmed);
    EXPECT_TRUE(U(g, a).IsHolding());
    EXPECT_TRUE(!U(g, other).IsHolding());
}

TEST(StopHoldKeys, IgnoredWhileInBuildPlacement) {
    GameState g = OpenGame();
    const EntityId w = SpawnSelected(g, Center(4, 2), "Worker");
    OrderMoveTo(g, U(g, w), 900.0f, 500.0f);
    ASSERT_TRUE(BeginPlacement(g, 0));
    HandleStopKey(g);
    HandleHoldKey(g);
    EXPECT_TRUE(U(g, w).hasMoveGoal);
    EXPECT_TRUE(!U(g, w).IsHolding());
    EXPECT_TRUE(g.placement.active);
}

TEST(StopHoldKeys, NothingSelectedIsHarmless) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(4, 2), "Soldier");
    OrderMoveTo(g, U(g, a), 900.0f, 500.0f);
    HandleStopKey(g);
    HandleHoldKey(g);
    EXPECT_TRUE(U(g, a).hasMoveGoal);
    EXPECT_TRUE(g.notice.empty());                 // S / H không báo lỗi khi chưa chọn gì
}

TEST(StopHoldKeys, RestartResetsArmedMode) {
    GameState g = OpenGame();
    g.attackMoveArmed = true;
    InitializeWorld(g);
    EXPECT_FALSE(g.attackMoveArmed);
}

// ===========================================================================
// 5. Chạm nhau: lính KHÔNG đẩy nhau; chạm lính khác giữa đường thì tìm đường mới
// ===========================================================================
namespace {
    // Chạy `seconds` giây, mỗi tick gọi perTick(). Trả về khoảng cách tâm nhỏ nhất giữa hai lính a, b trong suốt lúc chạy.
    float RunTrackingMinDistance(GameState& g, EntityId a, EntityId b, float seconds, const std::function<void()>& perTick = nullptr) {
        float minDist = 1e9f;
        const int ticks = static_cast<int>(seconds * static_cast<float>(kTickRate));
        for (int i = 0; i < ticks; ++i) {
            StepSimulation(g, kTickDt);
            minDist = std::min(minDist, Dist(U(g, a), U(g, b)));
            if (perTick) perTick();
        }
        return minDist;
    }
}

TEST(Bumping, MovingUnitNeverShovesAnIdleOrHeldUnit) {
    for (const bool held : { false, true }) {
        GameState g = OpenGame();
        const EntityId still = Spawn(g, Team::Player, { 500.0f, 500.0f }, "Soldier");
        if (held) U(g, still).OrderHold();
        const EntityId mover = Spawn(g, Team::Player, { 300.0f, 500.0f }, "Soldier");
        OrderMoveTo(g, U(g, mover), 700.0f, 500.0f);                          // đi thẳng xuyên qua chỗ lính kia đứng
        const float minDist = RunTrackingMinDistance(g, still, mover, 8.0f);
        EXPECT_EQ(U(g, still).x, 500.0f) << (held ? "held" : "idle");      // không nhích dù chỉ một pixel
        EXPECT_EQ(U(g, still).y, 500.0f) << (held ? "held" : "idle");
        EXPECT_GE(minDist, kHitBoxSize - 0.5f) << "hit box không bao giờ chồng nhau";
        EXPECT_GT(U(g, mover).x, 650.0f) << "đã vòng qua và đi tiếp tới đích";
    }
}

TEST(Bumping, TouchingUnitFindsANewPathAroundTheOtherOne) {
    GameState g = OpenGame();
    const EntityId still = Spawn(g, Team::Player, { 500.0f, 500.0f }, "Soldier");
    const EntityId mover = Spawn(g, Team::Player, { 300.0f, 500.0f }, "Soldier");
    OrderMoveTo(g, U(g, mover), 700.0f, 500.0f);
    bool replanned = false;
    float maxDetour = 0.0f;
    RunTrackingMinDistance(g, still, mover, 8.0f, [&] {
        if (U(g, mover).avoidTimer > 0.0f) replanned = true;                // chạm nhau => xin đường mới tránh lính kia
        maxDetour = std::max(maxDetour, std::abs(U(g, mover).y - 500.0f));
    });
    EXPECT_TRUE(replanned);
    EXPECT_GT(maxDetour, 10.0f) << "đường mới đi vòng qua, không xuyên thẳng";
    EXPECT_NEAR(U(g, mover).x, 700.0f, 40.0f);
    EXPECT_EQ(U(g, mover).ghostTimer, 0.0f) << "ngoài đất trống có đường vòng: không cần xuyên qua nhau";
}

TEST(Bumping, TwoUnitsHeadOnPassWithoutOverlapping) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, { 300.0f, 500.0f }, "Soldier");
    const EntityId b = Spawn(g, Team::Player, { 700.0f, 500.0f }, "Soldier");
    OrderMoveTo(g, U(g, a), 700.0f, 500.0f);
    OrderMoveTo(g, U(g, b), 300.0f, 500.0f);
    bool anyGhost = false;
    const float minDist = RunTrackingMinDistance(g, a, b, 10.0f, [&] { if (U(g, a).ghostTimer > 0.0f || U(g, b).ghostTimer > 0.0f) anyGhost = true; });
    EXPECT_GE(minDist, kHitBoxSize - 0.5f);
    EXPECT_FALSE(anyGhost);
    EXPECT_NEAR(U(g, a).x, 700.0f, 40.0f);
    EXPECT_NEAR(U(g, b).x, 300.0f, 40.0f);
}

TEST(Bumping, AlreadyOverlappingUnitsCanWalkApartWithoutShoving) {
    GameState g = OpenGame();
    const EntityId still = Spawn(g, Team::Player, { 500.0f, 500.0f }, "Soldier");
    const EntityId mover = Spawn(g, Team::Player, { 510.0f, 500.0f }, "Soldier");   // hit box chồng nhau từ đầu (ví dụ vừa xuất hiện)
    OrderMoveTo(g, U(g, mover), 700.0f, 500.0f);
    ::RunSeconds(g, 4.0f);
    EXPECT_EQ(U(g, still).x, 500.0f);
    EXPECT_EQ(U(g, still).y, 500.0f);
    EXPECT_NEAR(U(g, mover).x, 700.0f, 40.0f) << "lính chồng sẵn vẫn được đi ra xa, không bị kẹt";
}

TEST(Bumping, UnitsHeadOnInAOneTileGapDoNotDeadlock) {
    // Lối rộng đúng một ô: hai lính đối đầu không có đường vòng. Họ chờ rồi tạm xuyên qua nhau, tuyệt đối không ai đẩy ai.
    GameState g = MakeGame(MakeMap({ "##########################", "##########################", "..........................", "##########################", "##########################" }));
    const EntityId a = Spawn(g, Team::Player, Center(2, 2), "Soldier");
    const EntityId b = Spawn(g, Team::Player, Center(2, 22), "Soldier");
    OrderMoveTo(g, U(g, a), Center(2, 22).x, Center(2, 22).y);
    OrderMoveTo(g, U(g, b), Center(2, 2).x, Center(2, 2).y);
    ::RunSeconds(g, 25.0f);
    EXPECT_NEAR(U(g, a).x, Center(2, 22).x, 70.0f);
    EXPECT_NEAR(U(g, b).x, Center(2, 2).x, 70.0f);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(Bumping, ChasingUnitBlockedByAnAllyStillReachesItsTarget) {
    GameState g = OpenGame();
    const EntityId foe = Spawn(g, Team::Enemy, Center(8, 12), "Grunt");
    U(g, foe).OrderHold();
    const EntityId ally = Spawn(g, Team::Player, { Center(8, 12).x - 60.0f, Center(8, 12).y }, "Soldier");   // đồng đội đang đứng chắn đường
    U(g, ally).OrderHold();
    const EntityId s = Spawn(g, Team::Player, Center(8, 8), "Soldier");
    U(g, s).OrderAttack(foe, false);
    EXPECT_GE(RunUntil(g, 10.0f, [&] { return U(g, s).state == UnitState::Attack; }), 0.0f) << "vòng qua đồng đội rồi đánh được";
    EXPECT_EQ(U(g, ally).x, Center(8, 12).x - 60.0f);
}

// ===========================================================================
// 6. Kịch bản mô phỏng: Stop
// ===========================================================================
TEST(StopSim, WalkingUnitStopsAndStaysPut) {
    GameState g = OpenGame();
    const EntityId id = SpawnSelected(g, Center(8, 2));
    OrderMoveTo(g, U(g, id), Center(8, 20).x, Center(8, 20).y);
    ::RunSeconds(g, 1.0f);
    ASSERT_GT(U(g, id).x, Center(8, 2).x + 150.0f);   // đã đi được một đoạn
    ASSERT_EQ(IssueStopOrder(g), 1);
    const Waypoint at = { U(g, id).x, U(g, id).y };
    ::RunSeconds(g, 3.0f);
    EXPECT_LT(DistToId(g, id, at), 1.0f);
    EXPECT_TRUE(IsStationary(U(g, id)));
    EXPECT_EQ(U(g, id).state, UnitState::Idle);
}

TEST(StopSim, StopRightAfterOrder_StalePathRequestDoesNotMoveUnit) {
    GameState g = OpenGame();
    const EntityId id = SpawnSelected(g, Center(8, 2));
    const Waypoint start = { U(g, id).x, U(g, id).y };
    OrderMoveTo(g, U(g, id), Center(8, 20).x, Center(8, 20).y);   // yêu cầu đường chưa kịp phục vụ
    ASSERT_EQ(IssueStopOrder(g), 1);
    ::RunSeconds(g, 2.0f);
    EXPECT_LT(DistToId(g, id, start), 1.0f);
}

TEST(StopSim, StopsExplicitChaseOfDistantFoe) {
    GameState g = OpenGame();
    const EntityId id = SpawnSelected(g, Center(8, 2));
    const EntityId foe = Spawn(g, Team::Enemy, Center(8, 21), "Worker");
    IssueAttackOrder(g, foe);
    ::RunSeconds(g, 1.0f);
    ASSERT_GT(U(g, id).x, Center(8, 2).x + 150.0f);
    ASSERT_GT(Dist(U(g, id), U(g, foe)), 192.0f + 100.0f);   // vẫn còn xa, Stop xong sẽ không tự vệ ngay
    IssueStopOrder(g);
    const Waypoint at = { U(g, id).x, U(g, id).y };
    ::RunSeconds(g, 2.0f);
    EXPECT_LT(DistToId(g, id, at), 1.0f);
    EXPECT_TRUE(!U(g, id).HasTarget());
}

TEST(StopSim, StopsWorkerThatIsMining) {
    GameState g = OpenGame();
    Prebuilt(g, "Townhall", 2, 2);
    g.AddResource(2, 9, 800);
    const EntityId w = SpawnSelected(g, Center(6, 5), "Worker");
    OrderGather(U(g, w), g.resources[0].id);
    ::RunSeconds(g, 4.0f);
    ASSERT_EQ(U(g, w).job.kind, JobKind::Gather);
    ASSERT_EQ(IssueStopOrder(g), 1);
    const Waypoint at = { U(g, w).x, U(g, w).y };
    const int carried = U(g, w).carrying;
    const int gold = g.Gold(Team::Player);
    ::RunSeconds(g, 12.0f);
    EXPECT_EQ(U(g, w).job.kind, JobKind::None);
    EXPECT_LT(DistToId(g, w, at), 1.0f);
    EXPECT_EQ(U(g, w).carrying, carried);             // không đào thêm
    EXPECT_EQ(g.Gold(Team::Player), gold);            // không đem vàng về nữa
}

TEST(StopSim, StopCancelsAttackMoveEntirely) {
    GameState g = OpenGame();
    const EntityId id = SpawnSelected(g, Center(8, 2));
    IssueAttackMoveOrder(g, Center(8, 21).x, Center(8, 21).y);
    ::RunSeconds(g, 1.0f);
    ASSERT_TRUE(U(g, id).IsAttackMoving());
    IssueStopOrder(g);
    const Waypoint at = { U(g, id).x, U(g, id).y };
    ::RunSeconds(g, 3.0f);
    EXPECT_LT(DistToId(g, id, at), 1.0f);
    EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal);
}

TEST(StopSim, StoppedIdleUnitStillDefendsItself) {
    // Stop đưa lính về trạng thái đứng yên bình thường: có kẻ địch trong tầm phát hiện thì vẫn tự vệ.
    GameState g = OpenGame();
    SpawnSelected(g, Center(8, 5));
    const EntityId foe = Spawn(g, Team::Enemy, { Center(8, 5).x + 120.0f, Center(8, 5).y }, "Worker");
    IssueHoldOrder(g);
    ::RunSeconds(g, 2.0f);
    ASSERT_TRUE(Untouched(g, foe));    // đang Hold: không đuổi theo
    IssueStopOrder(g);                                // Stop hủy Hold -> lính thường
    ::RunSeconds(g, 3.0f);
    EXPECT_TRUE(!Alive(g, foe) || U(g, foe).HpValue < U(g, foe).HpMax);
}

// ===========================================================================
// 7. Kịch bản mô phỏng: Hold position
// ===========================================================================
TEST(HoldSim, DoesNotChaseFoeThatIsInAggroRangeButOutOfReach) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = SpawnSelected(g, post);
    const EntityId foe = Spawn(g, Team::Enemy, { post.x + 150.0f, post.y }, "Worker");   // worker địch đứng yên, không đánh ai
    IssueHoldOrder(g);
    ::RunSeconds(g, 8.0f);
    EXPECT_LT(DistToId(g, id, post), 1.0f);
    EXPECT_TRUE(Untouched(g, foe));
    EXPECT_TRUE(IsStationary(U(g, id)));
    EXPECT_TRUE(U(g, id).IsHolding());
}

TEST(HoldSim, ControlWithoutHold_SameSoldierChasesAndHurtsTheFoe) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = Spawn(g, Team::Player, post, "Soldier");
    const EntityId foe = Spawn(g, Team::Enemy, { post.x + 150.0f, post.y }, "Worker");
    ::RunSeconds(g, 8.0f);
    EXPECT_TRUE(!Alive(g, foe) || U(g, foe).HpValue < U(g, foe).HpMax);
    EXPECT_GT(U(g, id).x, post.x + 50.0f);
}

TEST(HoldSim, FightsFoeInReachWithoutMoving) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = SpawnSelected(g, post);
    const EntityId foe = Spawn(g, Team::Enemy, { post.x + 40.0f, post.y }, "Worker");   // trong tầm đánh (tâm hit box cách <= Range + kHitBoxSize = 44)
    IssueHoldOrder(g);
    const float t = RunUntil(g, 20.0f, [&] { return !Alive(g, foe); });
    EXPECT_GE(t, 0.0f) << "foe in reach was never killed";
    EXPECT_LT(DistToId(g, id, post), 1.0f);
}

TEST(HoldSim, DefendsItsPostAgainstAnApproachingEnemyWithoutLeavingIt) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = SpawnSelected(g, post);
    const EntityId grunt = Spawn(g, Team::Enemy, { post.x + 150.0f, post.y }, "Grunt");   // địch tự đuổi tới
    U(g, grunt).HpMax = U(g, grunt).HpValue = 60;
    IssueHoldOrder(g);
    const float t = RunUntil(g, 30.0f, [&] { return !Alive(g, grunt); });
    EXPECT_GE(t, 0.0f) << "held soldier did not beat the grunt that came to it";
    ASSERT_TRUE(Alive(g, id));
    EXPECT_LT(DistToId(g, id, post), 2.0f);
    EXPECT_TRUE(U(g, id).IsHolding());
}

TEST(HoldSim, FoeStepsOutOfReach_SoldierDoesNotFollow) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = SpawnSelected(g, post);
    const EntityId foe = Spawn(g, Team::Enemy, { post.x + 40.0f, post.y }, "Worker");
    IssueHoldOrder(g);
    ::RunSeconds(g, 0.5f);
    ASSERT_TRUE(U(g, id).HasTarget());
    U(g, foe).x = post.x + 170.0f;                    // địch lùi ra ngoài tầm đánh
    ::RunSeconds(g, 3.0f);
    EXPECT_LT(DistToId(g, id, post), 1.0f);
    EXPECT_TRUE(!U(g, id).HasTarget());
}

TEST(HoldSim, MovingOutOfHoldWorksAfterwards) {
    GameState g = OpenGame();
    const Waypoint post = Center(8, 5);
    const EntityId id = SpawnSelected(g, post);
    IssueHoldOrder(g);
    ::RunSeconds(g, 1.0f);
    IssueFormationMoveOrder(g, Center(8, 15).x, Center(8, 15).y);
    ::RunSeconds(g, 6.0f);
    EXPECT_LT(DistToId(g, id, Center(8, 15)), 30.0f);
    EXPECT_EQ(U(g, id).combatMode, CombatMode::Normal);
}

// ===========================================================================
// 8. Kịch bản mô phỏng: Attack-move
// ===========================================================================
TEST(AttackMoveSim, EngagesFoeOnTheWay_ThenArrivesAtGoal) {
    GameState g = OpenGame();
    const EntityId p = SpawnSelected(g, Center(8, 1));
    const EntityId e = Spawn(g, Team::Enemy, Center(6, 8), "Worker");        // cách đường đi 2 ô: trong tầm phát hiện
    ASSERT_EQ(IssueAttackMoveOrder(g, Center(8, 20).x, Center(8, 20).y), 1);
    const Waypoint goal = U(g, p).attackMoveGoal;
    const float t = RunUntil(g, 60.0f, [&] {
        return !Alive(g, e) && Alive(g, p) && DistToId(g, p, goal) < 8.0f && U(g, p).combatMode == CombatMode::Normal;
    });
    EXPECT_GE(t, 0.0f) << "attack-move did not (kill the foe AND arrive); soldier at " << U(g, p).x << "," << U(g, p).y;
    EXPECT_TRUE(!U(g, p).attackMoveEngaged);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(AttackMoveSim, ControlPlainMoveIgnoresTheSameFoe) {
    GameState g = OpenGame();
    const EntityId p = SpawnSelected(g, Center(8, 1));
    const EntityId e = Spawn(g, Team::Enemy, Center(6, 8), "Worker");
    IssueFormationMoveOrder(g, Center(8, 20).x, Center(8, 20).y);
    ::RunSeconds(g, 15.0f);
    EXPECT_LT(DistToId(g, p, Center(8, 20)), 8.0f);
    EXPECT_TRUE(Untouched(g, e));
}

TEST(AttackMoveSim, NoFoes_BehavesLikeMoveAndEndsInNormalMode) {
    GameState g = OpenGame();
    const EntityId p = SpawnSelected(g, Center(8, 1));
    IssueAttackMoveOrder(g, Center(8, 20).x, Center(8, 20).y);
    const Waypoint goal = U(g, p).attackMoveGoal;
    const float t = RunUntil(g, 20.0f, [&] { return DistToId(g, p, goal) < 8.0f && U(g, p).combatMode == CombatMode::Normal; });
    EXPECT_GE(t, 0.0f);
    EXPECT_LT(t, 8.0f);                               // không bị chậm lại một cách bất thường
}

TEST(AttackMoveSim, KillsSeveralFoesInTurnThenContinues) {
    GameState g = OpenGame(16, 26);
    const EntityId p = SpawnSelected(g, Center(8, 1));
    std::vector<EntityId> foes;
    // Mỗi kẻ địch nằm trong tầm phát hiện (192 px) của lính khi đi dọc đường thẳng tới đích, với dư địa (lính đánh nhau ở tầm gần hơn nên
    // dừng lại ở chỗ khác một chút, đường tới đích lệch theo): kẻ thứ hai ở hàng 9 chứ không phải hàng 10 (cách đường đi ~198 px, sát ranh).
    for (const Waypoint& w : { Center(6, 6), Center(9, 11), Center(7, 16) }) foes.push_back(Spawn(g, Team::Enemy, w, "Worker"));
    IssueAttackMoveOrder(g, Center(8, 24).x, Center(8, 24).y);
    const Waypoint goal = U(g, p).attackMoveGoal;
    const float t = RunUntil(g, 120.0f, [&] {
        bool allDead = true;
        for (EntityId f : foes) allDead = allDead && !Alive(g, f);
        return allDead && Alive(g, p) && DistToId(g, p, goal) < 8.0f && U(g, p).combatMode == CombatMode::Normal;
    });
    EXPECT_GE(t, 0.0f);
}

TEST(AttackMoveSim, FoeOnUnreachableIsland_IsGivenUpAndGoalStillReached) {
    std::vector<std::string> rows = Blank(12, 20);
    for (int c = 9; c <= 11; ++c) { rows[5][static_cast<size_t>(c)] = '~'; rows[7][static_cast<size_t>(c)] = '~'; }
    rows[6][9] = '~'; rows[6][11] = '~';              // hòn đảo một ô (6,10) bao quanh bởi nước
    GameState g = MakeGame(MakeMap(rows));
    const EntityId p = SpawnSelected(g, Center(8, 1));
    const EntityId e = Spawn(g, Team::Enemy, Center(6, 10), "Worker");
    IssueAttackMoveOrder(g, Center(8, 18).x, Center(8, 18).y);
    const Waypoint goal = U(g, p).attackMoveGoal;
    const float t = RunUntil(g, 40.0f, [&] { return DistToId(g, p, goal) < 8.0f && U(g, p).combatMode == CombatMode::Normal; });
    EXPECT_GE(t, 0.0f) << "soldier got stuck trying to reach an unreachable foe; at " << U(g, p).x << "," << U(g, p).y;
    EXPECT_TRUE(Untouched(g, e));        // địch trên đảo không bị đánh tới
}

TEST(AttackMoveSim, SmallGroupBeatsEnemiesInTheWayAndAllArrive) {
    GameState g = OpenGame(16, 26);
    std::vector<EntityId> mine;
    for (int i = 0; i < 6; ++i) mine.push_back(SpawnSelected(g, Center(5 + i, 1)));
    for (int r : { 6, 8, 10 }) Spawn(g, Team::Enemy, Center(r, 13), "Grunt");
    g.startCount[static_cast<int>(Team::Enemy)] = 3;   // (InitializeWorld làm việc này; ở đây dựng tay) -> hết địch là thắng
    IssueAttackMoveOrder(g, Center(8, 23).x, Center(8, 23).y);
    const float t = RunUntil(g, 90.0f, [&] {
        if (CountAlive(g, Team::Enemy) > 0) return false;
        for (EntityId id : mine) if (Alive(g, id) && U(g, id).IsAttackMoving()) return false;
        return true;
    });
    EXPECT_GE(t, 0.0f) << "enemies left: " << CountAlive(g, Team::Enemy);
    EXPECT_EQ(g.result, MatchResult::Victory);
    EXPECT_GE(CountAlive(g, Team::Player), 4);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(AttackMoveSim, LargeGroupUsingFlowFieldArrivesAndLeavesAttackMove) {
    GameState g = OpenGame(20, 40);
    std::vector<EntityId> ids;
    for (int i = 0; i < 14; ++i) ids.push_back(SpawnSelected(g, Center(6 + i % 7, 2 + i / 7)));
    IssueAttackMoveOrder(g, Center(10, 34).x, Center(10, 34).y);
    for (EntityId id : ids) ASSERT_TRUE(U(g, id).IsAttackMoving());
    const float t = RunUntil(g, 60.0f, [&] {
        for (EntityId id : ids) if (U(g, id).IsAttackMoving()) return false;
        return true;
    });
    EXPECT_GE(t, 0.0f);
    for (EntityId id : ids) EXPECT_LT(DistToId(g, id, Center(10, 34)), 330.0f);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(AttackMoveSim, NewMoveOrderMidFightCancelsAttackMove) {
    GameState g = OpenGame();
    const EntityId p = SpawnSelected(g, Center(8, 1));
    const EntityId e = Spawn(g, Team::Enemy, Center(6, 8), "Worker");
    IssueAttackMoveOrder(g, Center(8, 20).x, Center(8, 20).y);
    ASSERT_GE(RunUntil(g, 15.0f, [&] { return U(g, p).attackMoveEngaged; }), 0.0f);   // đã quay sang đánh con địch
    IssueFormationMoveOrder(g, Center(14, 3).x, Center(14, 3).y);
    EXPECT_EQ(U(g, p).combatMode, CombatMode::Normal);
    EXPECT_TRUE(!U(g, p).attackMoveEngaged);
    ::RunSeconds(g, 6.0f);
    EXPECT_LT(DistToId(g, p, Center(14, 3)), 30.0f);
    EXPECT_TRUE(Alive(g, e));                    // lệnh đi mới không bị "đi tiếp rồi quay lại đánh"
}

TEST(AttackMoveSim, AttackedFromBesideTheRoad_AttackMoverFightsBack) {
    GameState g = OpenGame();
    const EntityId p = SpawnSelected(g, Center(8, 2));
    const EntityId grunt = Spawn(g, Team::Enemy, Center(8, 6), "Grunt");   // 4 ô: ngoài tầm phát hiện của cả hai bên
    U(g, grunt).HpMax = U(g, grunt).HpValue = 40;
    IssueAttackMoveOrder(g, Center(8, 20).x, Center(8, 20).y);
    const float t = RunUntil(g, 40.0f, [&] { return !Alive(g, grunt); });
    EXPECT_GE(t, 0.0f);
    EXPECT_TRUE(Alive(g, p));
}

// ===========================================================================
// 9. Vẽ (chỉ kiểm tra không lỗi/crash; hình ảnh cần xem bằng mắt)
// ===========================================================================
TEST(CombatRender, DrawsHoldAttackMoveMarkersAndArmedCursorWithoutCrashing) {
    GameState g = OpenGame();
    const EntityId hold = SpawnSelected(g, Center(4, 3));
    const EntityId am = SpawnSelected(g, Center(6, 3));
    Spawn(g, Team::Enemy, Center(6, 10), "Grunt");
    U(g, hold).OrderHold();
    IssueHoldOrder(g);
    U(g, am).selected = true;
    IssueAttackMoveOrder(g, Center(10, 15).x, Center(10, 15).y);   // cả hai cùng được chọn: Attack-move thay Hold
    U(g, hold).OrderHold();
    ::Run(g, 5);
    g.attackMoveArmed = true;
    for (bool debug : { false, true }) {
        g.debugMode = debug;
        RenderGame(nullptr, g, 1280, 720);
    }
    SUCCEED();
}

// ===========================================================================
// 10. Stress ngẫu nhiên
// ===========================================================================
namespace {
    GameState BuildStressGame(Rng& rng) {
        const int rows = rng.Int(14, 22);
        const int cols = rng.Int(18, 30);
        std::vector<std::string> m = Blank(rows, cols);
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
                if (rng.Chance(10)) m[static_cast<size_t>(r)][static_cast<size_t>(c)] = rng.Chance(50) ? '~' : '#';
        for (int r = 1; r <= 5; ++r)
            for (int c = 1; c <= 9; ++c) m[static_cast<size_t>(r)][static_cast<size_t>(c)] = '.';   // vùng căn cứ luôn trống
        GameState g = MakeGame(MakeMap(m), 500);
        Prebuilt(g, "Townhall", 1, 1);
        g.AddResource(1, 6, 800);
        return g;
    }

    void SpawnRandom(GameState& g, Rng& rng, Team team, const char* type, int count) {
        for (int i = 0, tries = 0; i < count && tries < 200; ++tries) {
            const int r = rng.Int(0, g.map.rows - 1), c = rng.Int(0, g.map.cols - 1);
            const Waypoint p = Center(r, c);
            if (!g.map.CanBoxStandAt(p.x, p.y, kSquareSize)) continue;
            Spawn(g, team, p, type);
            ++i;
        }
    }

    Waypoint RandomWorldPoint(const GameState& g, Rng& rng) {
        return { static_cast<float>(rng.Int(0, static_cast<int>(g.map.cols * 64) - 1)),
                 static_cast<float>(rng.Int(0, static_cast<int>(g.map.rows * 64) - 1)) };
    }

    void RandomAction(GameState& g, Rng& rng) {
        const Waypoint p = RandomWorldPoint(g, rng);
        switch (rng.Int(0, 11)) {
        case 0: case 1:  // chọn ngẫu nhiên một số lính phe ta
            for (auto& u : g.units) u.selected = (u.team == Team::Player && u.IsAlive() && rng.Chance(55));
            break;
        case 2: IssueStopOrder(g); break;
        case 3: IssueHoldOrder(g); break;
        case 4: case 5: IssueAttackMoveOrder(g, p.x, p.y); break;
        case 6: IssueFormationMoveOrder(g, p.x, p.y); break;
        case 7: IssueSmartOrder(g, p.x, p.y); break;
        case 8: HandleAttackMoveKey(g); if (g.attackMoveArmed) ConfirmAttackMove(g, p.x, p.y); break;
        case 9: if (rng.Chance(50)) HandleStopKey(g); else HandleHoldKey(g); break;
        case 10: IssueSmartOrder(g, Center(1, 6).x + 20.0f, Center(1, 6).y + 20.0f); break;   // gửi thợ đi đào mỏ
        case 11:         // có lính chết bất ngờ
            if (!g.units.empty()) {
                Unit& victim = g.units[static_cast<size_t>(rng.Int(0, static_cast<int>(g.units.size()) - 1))];
                if (rng.Chance(30)) victim.HpValue = 0;
            }
            break;
        }
    }

    // Mọi bất biến phải đúng sau MỖI tick. Trả về mô tả lỗi, rỗng nếu ổn.
    std::string CheckInvariants(const GameState& g) {
        if (UnitsInsideWalls(g) != 0) return "unit inside walls";
        if (!IdsUniqueAndSorted(g)) return "unit ids not unique/sorted";
        const float w = static_cast<float>(g.map.cols) * 64.0f, h = static_cast<float>(g.map.rows) * 64.0f;
        for (const auto& u : g.units) {
            if (!u.IsAlive()) continue;
            if (u.IsHolding() && !IsStationary(u)) return "holding unit has a path / move goal / pending path request";
            if (u.attackMoveEngaged && !u.IsAttackMoving()) return "engaged flag without attack-move mode";
            if (u.team == Team::Enemy && u.combatMode != CombatMode::Normal) return "enemy unit in a player combat mode";
            if (u.IsAttackMoving() && !(u.attackMoveGoal.x >= 0.0f && u.attackMoveGoal.x <= w && u.attackMoveGoal.y >= 0.0f && u.attackMoveGoal.y <= h))
                return "attack-move goal outside the map";
            if (u.IsHolding() && u.job.kind != JobKind::None) return "holding unit still has a work job";
        }
        return {};
    }
}

TEST(CombatStress, RandomOrdersOnRandomMaps_InvariantsHoldEveryTick) {
    const char* env = std::getenv("COMBAT_STRESS_SCENARIOS");
    const int scenarios = env ? std::max(1, std::atoi(env)) : 40;
    // Độ phủ: để chắc là các ván ngẫu nhiên THỰC SỰ chạm tới các tính năng chứ không chạy "rỗng".
    long holdTicks = 0, attackMoveTicks = 0, engagedTicks = 0, holdFightTicks = 0, deaths = 0;
    for (int s = 0; s < scenarios; ++s) {
        Rng rng(static_cast<std::uint32_t>(s * 7919 + 13));
        GameState g = BuildStressGame(rng);
        SpawnRandom(g, rng, Team::Player, "Worker", rng.Int(0, 3));
        SpawnRandom(g, rng, Team::Player, "Soldier", rng.Int(3, 14));
        SpawnRandom(g, rng, Team::Enemy, "Grunt", rng.Int(1, 5));
        SpawnRandom(g, rng, Team::Enemy, "Worker", rng.Int(0, 2));
        const int ticks = rng.Int(500, 900);
        int untilAction = 0;
        for (int t = 0; t < ticks; ++t) {
            if (--untilAction <= 0) { RandomAction(g, rng); untilAction = rng.Int(4, 30); }
            StepSimulation(g, kTickDt);
            const std::string err = CheckInvariants(g);
            ASSERT_TRUE(err.empty()) << "scenario " << s << " tick " << t << ": " << err;
            for (const auto& u : g.units) {
                if (!u.IsAlive()) { ++deaths; continue; }
                if (u.IsHolding()) { ++holdTicks; if (u.HasTarget()) ++holdFightTicks; }
                if (u.IsAttackMoving()) { ++attackMoveTicks; if (u.attackMoveEngaged) ++engagedTicks; }
            }
        }
    }
    if (scenarios >= 20) {
        EXPECT_GT(holdTicks, 0) << "stress never had a unit on hold";
        EXPECT_GT(holdFightTicks, 0) << "stress never had a held unit fighting";
        EXPECT_GT(attackMoveTicks, 0) << "stress never had a unit attack-moving";
        EXPECT_GT(engagedTicks, 0) << "stress never had an attack-moving unit engage a foe";
    }
    if (std::getenv("COMBAT_STRESS_VERBOSE")) {
        std::printf("      coverage: holdTicks=%ld holdFight=%ld attackMoveTicks=%ld engaged=%ld deadTicks=%ld\n",
            holdTicks, holdFightTicks, attackMoveTicks, engagedTicks, deaths);
    }
}

TEST(CombatStress, AttackMoveAlwaysEndsEvenWhenGoalIsUnreachable) {
    const char* env = std::getenv("COMBAT_STRESS_SCENARIOS");
    const int scenarios = env ? std::max(1, std::atoi(env)) : 40;
    for (int s = 0; s < scenarios; ++s) {
        Rng rng(static_cast<std::uint32_t>(s * 104729 + 7));
        GameState g = BuildStressGame(rng);
        SpawnRandom(g, rng, Team::Player, "Soldier", rng.Int(1, 12));
        for (auto& u : g.units) if (u.team == Team::Player) u.selected = u.IsAlive() && !u.IsWorker();
        const Waypoint goal = RandomWorldPoint(g, rng);                // có thể rơi vào nước / đá / đảo kín
        IssueAttackMoveOrder(g, goal.x, goal.y);
        const float t = RunUntil(g, 120.0f, [&] {
            for (const auto& u : g.units) if (u.IsAlive() && (u.IsAttackMoving() || !IsStationary(u))) return false;
            return true;
        });
        ASSERT_GE(t, 0.0f) << "scenario " << s << ": a unit is still attack-moving / walking after 120 s";
    }
}


// ===========================================================================
// Kẻ địch gọi đồng bọn khi bị đánh + đường nhìn của kẻ địch (bước 5, game/Ai.*, Sight.h), chạy bằng mô phỏng thật
// ===========================================================================
namespace {
    // Một con Grunt địch đứng gác tại chỗ: có chỗ về (home) nên đánh xong tự quay lại.
    EntityId Guard(GameState& g, Waypoint p) {
        const EntityId id = Spawn(g, Team::Enemy, p, "Grunt");
        U(g, id).hasHome = true;
        U(g, id).home = p;
        return id;
    }
}

TEST(EnemyCallsForHelp, APackJoinsTheFightAlthoughOnlyOneOfThemWasHit) {
    GameState g = OpenGame();
    const EntityId first = Guard(g, Center(5, 16));
    const EntityId second = Guard(g, Center(5, 18));
    const EntityId third = Guard(g, Center(5, 20));        // cách người lính tấn công ~296 px: ngoài tầm phát hiện (192), trong bán kính gọi (384)
    const EntityId distant = Guard(g, Center(13, 2));      // ở tận đầu bên kia bản đồ: không nghe thấy gì
    const EntityId soldier = Spawn(g, Team::Player, Center(5, 12), "Soldier");
    U(g, soldier).OrderAttack(first, false);               // lính ta lao vào đánh Grunt đầu tiên

    // Đòn đầu tiên trúng Grunt đầu tiên -> hai Grunt kia (không tự thấy người lính) bỏ chỗ gác lao tới.
    const float t = RunUntil(g, 8.0f, [&] { return U(g, first).HpValue < U(g, first).HpMax; });
    ASSERT_GE(t, 0.0f) << "the soldier never landed a blow";
    EXPECT_GT(Dist(U(g, soldier), U(g, third)), U(g, third).AggroRange);     // quả thật nó không tự phát hiện ra được
    RunSeconds(g, 0.3f);
    EXPECT_EQ(U(g, second).attackTargetId, soldier);
    EXPECT_EQ(U(g, third).attackTargetId, soldier);
    EXPECT_TRUE(U(g, second).calledToHelp && U(g, third).calledToHelp);
    EXPECT_FALSE(U(g, distant).HasTarget());
    EXPECT_NEAR(U(g, distant).x, Center(13, 2).x, 1.0f);                   // con ở xa chưa hề nhúc nhích
}

TEST(EnemyCallsForHelp, TheCalledGruntsReachTheFightAndGoHomeAfterwards) {
    GameState g = OpenGame();
    const EntityId first = Guard(g, Center(5, 16));
    const EntityId third = Guard(g, Center(5, 20));
    const EntityId soldier = Spawn(g, Team::Player, Center(5, 12), "Soldier");
    U(g, soldier).OrderAttack(first, false);
    // Lính ta (100 máu) không thắng nổi hai Grunt: rồi nó chết, cả hai quay về chỗ gác.
    const float died = RunUntil(g, 40.0f, [&] { return !Alive(g, soldier); });
    ASSERT_GE(died, 0.0f);
    EXPECT_GT(Dist(U(g, first), U(g, third)), 0.0f);
    const float home = RunUntil(g, 30.0f, [&] {
        return DistToId(g, first, Center(5, 16)) < kHomeArriveDist && DistToId(g, third, Center(5, 20)) < kHomeArriveDist;
    });
    EXPECT_GE(home, 0.0f) << "the pack did not return to its posts";
    EXPECT_FALSE(U(g, third).calledToHelp);                 // hết việc thì cờ được gọi cũng hết
    EXPECT_FALSE(U(g, first).HasTarget() || U(g, third).HasTarget());
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(EnemyCallsForHelp, AGruntShieldedByAWallIsStillCalledAndFindsItsWayAround) {
    GameState g = MakeGame(MakeMap([] {
        auto rows = Blank(12, 24);
        for (int r = 3; r <= 7; ++r) rows[static_cast<size_t>(r)][17] = '#';   // một bức tường ngắn giữa Grunt thứ hai và chỗ đánh nhau
        return rows;
    }()));
    const EntityId first = Guard(g, Center(2, 14));
    const EntityId shielded = Guard(g, Center(4, 18));     // nằm sau tường, không thể thấy gì của trận đánh
    const EntityId soldier = Spawn(g, Team::Player, Center(2, 11), "Soldier");
    U(g, soldier).OrderAttack(first, false);
    const float t = RunUntil(g, 12.0f, [&] { return U(g, shielded).attackTargetId == soldier; });
    EXPECT_GE(t, 0.0f) << "the grunt behind the wall should have been called by its neighbour";
    // Rồi nó tìm đường vòng qua tường tới chỗ đánh nhau (và không bị kẹt trong tường).
    const float arrived = RunUntil(g, 15.0f, [&] { return Dist(U(g, shielded), U(g, soldier)) < 120.0f || !Alive(g, soldier); });
    EXPECT_GE(arrived, 0.0f);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(EnemySightInPlay, AGruntBehindAWallDoesNotNoticeAPassingSoldier) {
    // Cột 12 là tường kín. Lính ta đứng ở cột 11, Grunt ở cột 13: cách nhau 128 px, trong tầm phát hiện nhưng khuất sau tường.
    GameState g = MakeGame(MakeMap([] {
        auto rows = Blank(16, 24);
        for (auto& row : rows) row[12] = '#';
        return rows;
    }()));
    const EntityId grunt = Guard(g, Center(8, 13));
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 11), "Soldier");
    ASSERT_LT(Dist(U(g, soldier), U(g, grunt)), U(g, grunt).AggroRange);
    // Từng tick: nó không bao giờ có mục tiêu và cũng không từng thử đi tìm đường tới lính (tường kín nên có thử cũng chỉ ra "không với tới", mà lúc đó
    // trông giống như chưa hề thấy; kiểm từng tick mới phân biệt được).
    for (int t = 0; t < 5 * kTickRate; ++t) {
        StepSimulation(g, kTickDt);
        ASSERT_FALSE(U(g, grunt).HasTarget()) << "tick " << t;
        ASSERT_EQ(U(g, grunt).unreachableTargetId, kNoEntity) << "tick " << t;
    }
    EXPECT_NEAR(U(g, grunt).x, Center(8, 13).x, 1.0f);
    EXPECT_TRUE(Untouched(g, soldier));
}

TEST(EnemySightInPlay, TheSameGruntWithoutTheWallAttacksAtOnce) {
    GameState g = OpenGame(16, 24);
    const EntityId grunt = Guard(g, Center(8, 13));
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 11), "Soldier");
    const float t = RunUntil(g, 3.0f, [&] { return U(g, grunt).attackTargetId == soldier; });
    EXPECT_GE(t, 0.0f);
}

// ===========================================================================
// Đơn vị đánh xa (Archer): khóa `projectile`, đạn bay (game/Projectile.h)
// ===========================================================================
namespace {
    // Grunt giữ vị trí: không đuổi theo ai, chỉ làm bia.
    EntityId Dummy(GameState& g, Waypoint p) {
        const EntityId id = Spawn(g, Team::Enemy, p, "Grunt");
        U(g, id).OrderHold();
        return id;
    }
    // Khoảng hở giữa hai cạnh hit box (cùng công thức với Unit::InAttackRange).
    float Gap(const Unit& a, const Unit& b) { return a.HitGapTo(b); }
    // Chỗ cách `from` đúng 176 px theo trục x: hở giữa hai hit box 152 px, nằm trong tầm bắn mặc định của Archer (160 px).
    Waypoint InArcherRange(Waypoint from) { return { from.x + 176.0f, from.y }; }
}

TEST(RangedData, ProjectileKeyParsesDefaultsToMeleeAndRejectsNegative) {
    std::istringstream in("[Bow]\nprojectile = 450\nrange = 150\n[Club]\n");
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    EXPECT_FLOAT_EQ(t.Get(t.IndexOf("Bow")).projectileSpeed, 450.0f);
    EXPECT_FLOAT_EQ(t.Get(t.IndexOf("Club")).projectileSpeed, 0.0f);
    for (const char* bad : { "[A]\nprojectile = -1\n", "[A]\nprojectile = fast\n" }) {
        std::istringstream b(bad);
        EXPECT_FALSE(t.LoadFromStream(b, &err)) << bad;
    }
}

TEST(RangedData, ArcherIsRangedAndTrainedAtBarracks) {
    GameState g = OpenGame();
    const EntityId a = Spawn(g, Team::Player, Center(2, 2), "Archer");
    const EntityId s = Spawn(g, Team::Player, Center(4, 4), "Soldier");
    EXPECT_TRUE(U(g, a).IsRanged());
    EXPECT_FALSE(U(g, s).IsRanged());
    EXPECT_GE(U(g, a).Range, 100.0f);
    EXPECT_GE(U(g, a).AggroRange, U(g, a).Range) << "tầm phát hiện phải >= tầm bắn, không thì đứng nhìn kẻ địch trong tầm";
    const auto& produces = g.buildingTypes.Get(BuildIdx(g, "Barracks")).produces;
    EXPECT_NE(std::find(produces.begin(), produces.end(), std::string("Archer")), produces.end());
}

TEST(RangedCombat, DamageLandsOnlyWhenTheArrowArrives) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, { Center(8, 11).x + 176.0f, Center(8, 11).y });
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer"); // cách 176 px: hở giữa hai hit box 152 px, trong tầm bắn
    ASSERT_TRUE(U(g, archer).InAttackRange(U(g, target)));
    U(g, archer).OrderAttack(target, false);
    const float fired = RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); });
    ASSERT_GE(fired, 0.0f) << "the archer should have shot";
    EXPECT_TRUE(Untouched(g, target)) << "an arrow in flight must not hurt yet";
    EXPECT_EQ(g.projectiles.front().shooterId, archer);
    EXPECT_NEAR(U(g, archer).x, Center(8, 11).x, 0.5f) << "the archer shoots from where it stands";
    const float landed = RunUntil(g, 1.0f, [&] { return g.projectiles.empty(); });
    ASSERT_GE(landed, 0.0f);
    EXPECT_GT(landed, 0.1f) << "a ~130 px flight at 520 px/s takes a few ticks";
    const Unit& t = U(g, target);
    EXPECT_EQ(t.HpValue, t.HpMax - (U(g, archer).Damage - t.Armor));
    EXPECT_EQ(t.lastAttackerId, archer) << "the victim knows whom to strike back";
}

TEST(RangedCombat, ChasesOnlyUntilInRangeThenStopsFarAway) {
    GameState g = OpenGame(16, 30);
    const EntityId target = Dummy(g, Center(8, 24));
    const EntityId archer = Spawn(g, Team::Player, Center(8, 3), "Archer");
    U(g, archer).OrderAttack(target, false);
    const float t = RunUntil(g, 10.0f, [&] { return U(g, target).HpValue < U(g, target).HpMax; });
    ASSERT_GE(t, 0.0f);
    const float gap = Gap(U(g, archer), U(g, target));
    EXPECT_LE(gap, U(g, archer).Range + 1.0f);
    EXPECT_GT(gap, U(g, archer).Range - 40.0f) << "the archer should stop near the edge of its range, not walk up to melee";
}

TEST(RangedCombat, AnArrowWhoseTargetDiedFallsWithoutHittingAnyoneElse) {
    GameState g = OpenGame();
    const Waypoint spot = InArcherRange(Center(8, 11));
    const EntityId target = Dummy(g, spot);
    const EntityId bystander = Dummy(g, { spot.x, spot.y + 64.0f });   // ngay cạnh mục tiêu
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer");
    U(g, archer).OrderAttack(target, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); }), 0.0f);
    U(g, target).HpValue = 0;                              // chết (vì lý do khác) trước khi tên tới
    U(g, archer).OrderStop();                              // không bắn thêm mũi nào
    ASSERT_GE(RunUntil(g, kProjectileMaxLife + 0.5f, [&] { return g.projectiles.empty(); }), 0.0f);
    EXPECT_TRUE(Untouched(g, bystander));
}

TEST(RangedCombat, ArrowsKeepFlyingAfterTheShooterDies) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, InArcherRange(Center(8, 11)));
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer");
    U(g, archer).OrderAttack(target, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); }), 0.0f);
    U(g, archer).HpValue = 0;
    ASSERT_GE(RunUntil(g, 1.0f, [&] { return g.projectiles.empty(); }), 0.0f);
    EXPECT_LT(U(g, target).HpValue, U(g, target).HpMax);
}

TEST(RangedCombat, AnIdleArcherShootsAnEnemyInsideItsAggroRangeWithoutMoving) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, InArcherRange(Center(8, 11)));
    const Waypoint spot = Center(8, 11);
    const EntityId archer = Spawn(g, Team::Player, spot, "Archer");
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return U(g, target).HpValue < U(g, target).HpMax; }), 0.0f);
    EXPECT_LT(DistToId(g, archer, spot), 2.0f);
}

TEST(RangedCombat, AHoldingArcherShootsButDoesNotChase) {
    GameState g = OpenGame(16, 30);
    const EntityId target = Dummy(g, Center(8, 13));
    const Waypoint spot = Center(8, 11);
    const EntityId archer = Spawn(g, Team::Player, spot, "Archer");
    U(g, archer).OrderHold();
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return U(g, target).HpValue < U(g, target).HpMax; }), 0.0f) << "in range: shoots";
    U(g, target).x = Center(8, 24).x;                      // dịch ra ngoài tầm bắn
    U(g, target).SnapPrevToCurrent();
    RunSeconds(g, 3.0f);
    EXPECT_LT(DistToId(g, archer, spot), 2.0f);
}

TEST(RangedCombat, EnemyArchersShootAndAlertThePlayer) {
    GameState g = OpenGame();
    const EntityId enemyArcher = Spawn(g, Team::Enemy, InArcherRange(Center(8, 11)), "Archer");
    U(g, enemyArcher).OrderHold();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 11), "Soldier");
    U(g, soldier).OrderHold();                              // đứng ngoài tầm đánh gần, chỉ làm bia
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return U(g, soldier).HpValue < U(g, soldier).HpMax; }), 0.0f);
    EXPECT_TRUE(g.hasLastAlert) << "being shot counts as being attacked";
}

TEST(RangedCombat, MeleeStillHitsInstantlyWithoutProjectiles) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, Center(8, 12));
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 11), "Soldier");
    U(g, soldier).OrderAttack(target, false);
    for (int i = 0; i < 2 * kTickRate && Untouched(g, target); ++i) {
        StepSimulation(g, kTickDt);
        ASSERT_TRUE(g.projectiles.empty());
    }
    EXPECT_FALSE(Untouched(g, target));
}

TEST(RangedCombat, NewGameClearsArrowsInFlight) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, InArcherRange(Center(8, 11)));
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer");
    U(g, archer).OrderAttack(target, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); }), 0.0f);
    InitializeWorld(g);
    EXPECT_TRUE(g.projectiles.empty());
}

// ===========================================================================
// Lính đánh xa lùi lại giữ khoảng cách (UpdateKiting, game/Ai.h)
// ===========================================================================
namespace {
    // Grunt lao vào đánh `victim` (lệnh của AI: đuổi tới cùng trong giới hạn leash).
    EntityId Charger(GameState& g, Waypoint p, EntityId victim) {
        const EntityId id = Spawn(g, Team::Enemy, p, "Grunt");
        U(g, id).OrderAttack(victim, true);
        return id;
    }
}

TEST(RangedKiting, AnArcherStepsBackWhenAMeleeFoeClosesInAndKeepsShooting) {
    GameState g = OpenGame(16, 40);
    const EntityId archer = Spawn(g, Team::Player, Center(8, 20), "Archer");
    const EntityId grunt = Charger(g, Center(8, 23), archer);
    U(g, archer).OrderAttack(grunt, false);
    // Grunt áp sát (trong tầm đánh gần của nó)...
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return Gap(U(g, archer), U(g, grunt)) < kKiteTriggerGap; }), 0.0f);
    // ...thì cung thủ lùi ra: khoảng hở lại vượt ngưỡng, và nó lùi về phía ngược với Grunt.
    ASSERT_GE(RunUntil(g, 2.0f, [&] { return U(g, archer).kiting; }), 0.0f);
    ASSERT_GE(RunUntil(g, 2.0f, [&] { return Gap(U(g, archer), U(g, grunt)) > kKiteTriggerGap; }), 0.0f);
    EXPECT_LT(U(g, archer).x, Center(8, 20).x);
    EXPECT_EQ(U(g, archer).attackTargetId, grunt) << "lùi lại không bỏ mục tiêu";
    const int hpBefore = U(g, grunt).HpValue;
    RunSeconds(g, 4.0f);
    ASSERT_TRUE(g.FindUnit(grunt));
    EXPECT_LT(U(g, grunt).HpValue, hpBefore) << "vừa lùi vừa bắn tiếp";
}

TEST(RangedKiting, AFasterArcherBeatsALoneGruntOnOpenGround) {
    // Archer (270 px/s) nhanh hơn Grunt (220 px/s): thả diều trên đất trống thì hạ được nó mà không chết.
    // Phải đủ chỗ để lùi: hạ Grunt (120 máu, mỗi mũi tên 8) mất chừng 20 giây vừa lùi vừa bắn, cung thủ chạy ~150 px/s, tức ~3000 px.
    // (Bị dồn vào mép bản đồ thì cung thủ chỉ còn đứng bắn: xem ACorneredArcherStandsAndShoots.) Cho nên đấu trường dài 70 ô,
    // cung thủ xuất phát ở đầu phía đông và lùi dần về phía tây.
    GameState g = OpenGame(40, 70);
    const EntityId archer = Spawn(g, Team::Player, Center(20, 62), "Archer");
    const EntityId grunt = Charger(g, Center(20, 65), archer);
    U(g, archer).OrderAttack(grunt, false);
    ASSERT_GE(RunUntil(g, 40.0f, [&] { return !Alive(g, grunt) || !Alive(g, archer); }), 0.0f);
    EXPECT_FALSE(Alive(g, grunt));
    EXPECT_TRUE(Alive(g, archer));
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(RangedKiting, WithoutKitingTheSameDuelIsLost) {
    // Đối chứng cho test trên: cung thủ giữ vị trí (không lùi) thì thua Grunt áp sát.
    GameState g = OpenGame(40, 40);
    const EntityId archer = Spawn(g, Team::Player, Center(20, 20), "Archer");
    const EntityId grunt = Charger(g, Center(20, 22), archer);
    U(g, archer).OrderHold();
    ASSERT_GE(RunUntil(g, 40.0f, [&] { return !Alive(g, grunt) || !Alive(g, archer); }), 0.0f);
    EXPECT_FALSE(Alive(g, archer));
}

TEST(RangedKiting, AHoldingArcherNeverStepsBack) {
    GameState g = OpenGame();
    const Waypoint spot = Center(8, 10);
    const EntityId archer = Spawn(g, Team::Player, spot, "Archer");
    Charger(g, Center(8, 12), archer);
    U(g, archer).OrderHold();
    for (int t = 0; t < 3 * kTickRate && Alive(g, archer); ++t) {
        StepSimulation(g, kTickDt);
        ASSERT_FALSE(U(g, archer).kiting) << "tick " << t;
    }
    EXPECT_LT(DistToId(g, archer, spot), 12.0f) << "chỉ bị va chạm đẩy nhẹ, không tự đi";
}

TEST(RangedKiting, ACorneredArcherStandsAndShoots) {
    // Cung thủ trong hốc đá chỉ mở về phía Grunt: không lùi được đi đâu, vẫn đứng bắn.
    GameState g = MakeGame(MakeMap([] {
        auto rows = Blank(16, 24);
        for (int c = 8; c <= 10; ++c) { rows[7][static_cast<size_t>(c)] = '#'; rows[9][static_cast<size_t>(c)] = '#'; }
        rows[8][8] = '#';
        return rows;
    }()));
    const Waypoint spot = Center(8, 9);
    const EntityId archer = Spawn(g, Team::Player, spot, "Archer");
    const EntityId grunt = Charger(g, Center(8, 12), archer);
    U(g, archer).OrderAttack(grunt, false);
    RunSeconds(g, 4.0f);
    ASSERT_TRUE(g.FindUnit(grunt));
    EXPECT_LT(U(g, grunt).HpValue, U(g, grunt).HpMax);
    EXPECT_LT(DistToId(g, archer, spot), 24.0f);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(RangedKiting, MeleeUnitsNeverKite) {
    GameState g = OpenGame();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 10), "Soldier");
    const EntityId grunt = Charger(g, Center(8, 12), soldier);
    U(g, soldier).OrderAttack(grunt, false);
    for (int t = 0; t < 3 * kTickRate && Alive(g, soldier) && Alive(g, grunt); ++t) {
        StepSimulation(g, kTickDt);
        ASSERT_FALSE(U(g, soldier).kiting) << "tick " << t;
    }
}

TEST(RangedKiting, AMoveOrderCancelsTheStepBack) {
    GameState g = OpenGame(16, 40);
    const EntityId archer = Spawn(g, Team::Player, Center(8, 20), "Archer");
    const EntityId grunt = Charger(g, Center(8, 23), archer);
    U(g, archer).OrderAttack(grunt, false);
    ASSERT_GE(RunUntil(g, 6.0f, [&] { return U(g, archer).kiting; }), 0.0f);
    U(g, archer).StartMoveOrder(Center(8, 30).x, Center(8, 30).y);
    EXPECT_FALSE(U(g, archer).kiting);
    EXPECT_FALSE(U(g, archer).HasTarget());
}

TEST(RangedKiting, AMeleeSwingMissesATargetThatSteppedOutOfReach) {
    // Đòn đánh gần chỉ trúng nếu ở khung trúng đòn mục tiêu còn trong tầm (+ chút dư): lùi kịp thì né được.
    GameState g = OpenGame();
    const EntityId target = Spawn(g, Team::Enemy, Center(8, 12), "Grunt");
    U(g, target).OrderHold();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 11), "Soldier");
    U(g, soldier).OrderAttack(target, false);
    ASSERT_GE(RunUntil(g, 2.0f, [&] { return U(g, soldier).state == UnitState::Attack; }), 0.0f);
    U(g, target).x = Center(8, 15).x;                      // nhảy ra xa trước khung trúng đòn
    U(g, target).SnapPrevToCurrent();
    RunSeconds(g, 0.5f);
    EXPECT_TRUE(Untouched(g, target));
}

// ===========================================================================
// Hit box: tương tác giữa các vật thể đo bằng hit box (hình vuông nhỏ hơn ô vẽ, neo sát chân), không phải ô vẽ
// ===========================================================================
TEST(HitBox, IsSmallerThanTheDrawCellAndAnchoredAtTheFeet) {
    Unit u(100.0f, 200.0f, kSquareSize);
    EXPECT_LT(u.hitSize, u.squareSize);
    const HitBox b = u.GetHitBox();
    EXPECT_NEAR(b.bottom, u.y + u.squareSize * 0.5f, 0.001f);   // cạnh dưới trùng cạnh dưới ô vẽ: sát chân
    EXPECT_NEAR(b.right - b.left, u.hitSize, 0.001f);
    EXPECT_NEAR(b.bottom - b.top, u.hitSize, 0.001f);
    EXPECT_NEAR(b.CenterX(), u.x, 0.001f);                      // căn giữa theo chiều ngang
    EXPECT_GT(b.CenterY(), u.y);                                // tâm hit box thấp hơn tâm ô vẽ
    EXPECT_NEAR(u.HitCenterY(), b.CenterY(), 0.001f);
    EXPECT_GE(b.top, u.y - u.squareSize * 0.5f);                // nằm gọn trong ô vẽ
}

TEST(HitBox, NeverLargerThanTheDrawCell) {
    Unit tiny(0.0f, 0.0f, 10.0f);
    EXPECT_LE(tiny.hitSize, tiny.squareSize);
}

TEST(HitBoxData, KeyParsesIsValidatedAndReachesTheUnit) {
    UnitTypeTable t;
    std::string err;
    std::istringstream in("[Big]\nhitbox = 32\n[Plain]\n");
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    EXPECT_FLOAT_EQ(t.Get(t.IndexOf("Big")).hitSize, 32.0f);
    EXPECT_FLOAT_EQ(t.Get(t.IndexOf("Plain")).hitSize, kHitBoxSize);
    Unit u(0.0f, 0.0f, kSquareSize);
    u.ApplyType(t.Get(t.IndexOf("Big")), t.IndexOf("Big"));
    EXPECT_FLOAT_EQ(u.hitSize, 32.0f);
    for (const char* bad : { "[A]\nhitbox = 0\n", "[A]\nhitbox = -4\n", "[A]\nhitbox = 41\n", "[A]\nhitbox = wide\n" }) {
        std::istringstream b(bad);
        EXPECT_FALSE(t.LoadFromStream(b, &err)) << bad;   // phải > 0 và không lớn hơn ô vẽ
    }
}

TEST(HitBox, AttackRangeIsMeasuredBetweenHitBoxesNotDrawCells) {
    GameState g = OpenGame();
    const Waypoint p = Center(5, 5);
    const EntityId a = Spawn(g, Team::Player, p, "Soldier");
    const float reach = U(g, a).Range + kHitBoxSize;                       // tâm hit box cách nhau tối đa chừng này
    const EntityId in = Spawn(g, Team::Enemy, { p.x + reach - 0.5f, p.y }, "Grunt");
    const EntityId out = Spawn(g, Team::Enemy, { p.x, p.y + reach + 0.5f }, "Grunt");
    EXPECT_TRUE(U(g, a).InAttackRange(U(g, in)));
    EXPECT_FALSE(U(g, a).InAttackRange(U(g, out)));
    EXPECT_NEAR(U(g, a).HitGapTo(U(g, in)), U(g, a).Range - 0.5f, 0.01f);
    // Với cách đo cũ (cả ô vẽ) thì kẻ ở xa `out` vẫn nằm trong tầm: Range + kSquareSize > reach + 0.5.
    EXPECT_GT(U(g, a).Range + kSquareSize, reach + 0.5f);
}

TEST(HitBox, SoldiersFightCloserThanTheDrawCellsWouldAllow) {
    GameState g = OpenGame();
    const EntityId foe = Dummy(g, Center(8, 12));
    const EntityId s = Spawn(g, Team::Player, Center(8, 8), "Soldier");
    U(g, s).OrderAttack(foe, false);
    ASSERT_GE(RunUntil(g, 10.0f, [&] { return U(g, s).state == UnitState::Attack; }), 0.0f);
    const float d = Dist(U(g, s), U(g, foe));
    EXPECT_LE(d, U(g, s).Range + kHitBoxSize + 2.0f) << "đứng sát: hit box cách nhau không quá tầm đánh";
    EXPECT_LT(d, U(g, s).Range + kSquareSize - 10.0f) << "sát hơn hẳn khi còn đo bằng cả ô vẽ";
}

TEST(HitBox, WorkerHuntsADeerFromHitBoxReach) {
    GameState g = OpenGame();
    const EntityId deer = Spawn(g, Team::Neutral, Center(8, 12), "Deer");
    U(g, deer).MoveSpeed = 0.0f;                                           // đứng yên cho dễ đo
    const EntityId w = Spawn(g, Team::Player, Center(8, 8), "Worker");
    U(g, w).OrderAttack(deer, false);
    ASSERT_GE(RunUntil(g, 10.0f, [&] { return U(g, w).state == UnitState::Attack; }), 0.0f);
    const float d = Dist(U(g, w), U(g, deer));
    EXPECT_LE(d, U(g, w).Range + kHitBoxSize + 2.0f);
    EXPECT_LT(d, U(g, w).Range + kSquareSize - 10.0f);
    EXPECT_GE(RunUntil(g, 10.0f, [&] { return !Alive(g, deer) || U(g, deer).HpValue < U(g, deer).HpMax; }), 0.0f) << "đánh trúng từ tầm đó";
}

TEST(HitBox, UnitsBlockEachOtherByHitBoxNotByDrawCell) {
    // Lính cản nhau bằng hit box (24 px), không phải ô vẽ (40 px): đi sát nhau tới khi hit box chạm hit box, ô vẽ được chồng lên nhau.
    GameState g = OpenGame();
    const EntityId still = Spawn(g, Team::Player, { 500.0f, 500.0f }, "Soldier");
    U(g, still).OrderHold();
    const EntityId mover = Spawn(g, Team::Player, { 400.0f, 500.0f }, "Soldier");
    U(g, mover).path.assign({ Waypoint{ 600.0f, 500.0f } });                      // đi thẳng vào lính kia, không có đường vòng (chưa xin)
    for (int i = 0; i < 20; ++i) StepSimulation(g, kTickDt);
    EXPECT_NEAR(Dist(U(g, still), U(g, mover)), kHitBoxSize, 0.5f) << "dừng đúng chỗ hai hit box chạm nhau";
    EXPECT_LT(Dist(U(g, still), U(g, mover)), kSquareSize) << "ô vẽ vẫn được chồng lên nhau";
    EXPECT_EQ(U(g, still).x, 500.0f);
}

TEST(HitBox, ArrowsFlyBetweenHitBoxes) {
    GameState g = OpenGame();
    const EntityId target = Dummy(g, InArcherRange(Center(8, 11)));
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer");
    U(g, archer).OrderAttack(target, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); }), 0.0f);
    const Projectile& p = g.projectiles.front();
    EXPECT_NEAR(p.aimX, U(g, target).HitCenterX(), 0.01f);
    EXPECT_NEAR(p.aimY, U(g, target).HitCenterY(), 0.01f);
    EXPECT_NEAR(p.y, U(g, archer).HitCenterY(), 1.0f) << "bay dọc hàng chân, không phải hàng tâm ô vẽ";
}
