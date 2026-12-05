// Kiểm thử clip animation khai báo trong Data/units.txt (thay cho bảng kClips hard-code trước đây), không cần cửa sổ / SDL thật:
//   - ClipSet: giá trị mặc định giữ đúng như bảng cũ; UnitType, bảng dự phòng và Unit chưa gán loại đều dùng mặc định
//   - đọc các khóa idle|walk|attack|dead .frames / .fps và attack.hit: mặc định, ghi đè từng loại, thứ tự khóa tùy ý
//   - từ chối giá trị sai kèm số dòng; kiểm tra chéo attack.hit < attack.frames; bảng cũ giữ nguyên khi lỗi
//   - Unit::ApplyType chép clip; thời điểm trúng đòn / hết đòn / xác tan theo clip của TỪNG loại (cả khi chạy mô phỏng thật)
//   - Data/units.txt đi kèm hợp lệ và khớp bảng dự phòng
// Chạy: AnimationTests (thêm --gtest_filter=... để chọn).
#include <gtest/gtest.h>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "Common.h"
#include "TileMap.h"
#include "entity/Animation.h"
#include "entity/Unit.h"
#include "entity/UnitType.h"
#include "game/GameState.h"
#include "game/Simulation.h"

namespace {
    bool SameClip(const AnimClip& a, const AnimClip& b) {
        return a.frameCount == b.frameCount && a.fps == b.fps && a.loop == b.loop && a.hitFrame == b.hitFrame;
    }

    bool SameClips(const ClipSet& a, const ClipSet& b) {
        for (int i = 0; i < kUnitStateCount; ++i) {
            if (!SameClip(a.clips[i], b.clips[i])) return false;
        }
        return true;
    }

    // Đọc một đoạn văn bản bảng loại đơn vị; true nếu hợp lệ.
    bool Load(UnitTypeTable& t, const std::string& text, std::string* err = nullptr) {
        std::istringstream in(text);
        return t.LoadFromStream(in, err);
    }

    const UnitType& Type(const UnitTypeTable& t, const char* name) { return t.Get(t.IndexOf(name)); }

    std::string FindDataFile(const std::string& relative) {
        const char* prefixes[] = { "", "../", "../../", "../../../" };
        for (const char* pre : prefixes) {
            const std::string path = std::string(pre) + relative;
            if (std::ifstream(path).good()) return path;
        }
        return "";
    }

    // Ba loại chỉ khác nhau ở clip (Quick: mặc định, trúng đòn lúc 0,3 giây; Slow: clip đánh dài 2 giây, trúng đòn lúc 1,5 giây,
    // clip chết dài 2 giây) cộng một bia tập không đánh trả.
    constexpr const char* kTypesText =
        "[Quick]\naggro = 0\n"
        "[Slow]\naggro = 0\nattack.frames = 20\nattack.fps = 10\nattack.hit = 15\ndead.frames = 12\ndead.fps = 6\n"
        "[Dummy]\nhp = 1000\narmor = 0\ndamage = 0\naggro = 0\n";

    TileMap OpenMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = 64.0f;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }

    // Sự kiện animation chỉ được xét theo từng tick nên không bao giờ SỚM hơn lý thuyết (earliest), nhưng có thể trễ vài tick:
    // hết đòn / hết clip chết được xét ở đầu lần cập nhật kế tiếp, cộng sai số tích lũy của float.
    void ExpectOnTime(float measured, float earliest, int maxLateTicks, const std::string& label) {
        EXPECT_GE(measured, earliest - 1e-3f) << label;
        EXPECT_LE(measured, earliest + static_cast<float>(maxLateTicks) * kTickDt + 1e-3f) << label;
    }
}

// ===========================================================================
// 1. Giá trị mặc định
// ===========================================================================
TEST(ClipDefaults, MatchTheOldHardCodedTable) {
    struct Row { UnitState s; int frames; float fps; bool loop; int hit; };
    const Row rows[] = {
        { UnitState::Idle,   4,  4.0f, true,  -1 },
        { UnitState::Walk,   6, 10.0f, true,  -1 },
        { UnitState::Attack, 5, 10.0f, false,  3 },
        { UnitState::Dead,   4,  6.0f, false, -1 },
    };
    const ClipSet c;
    for (const Row& r : rows) {
        const int i = static_cast<int>(r.s);
        EXPECT_EQ(c[r.s].frameCount, r.frames) << i;
        EXPECT_FLOAT_EQ(c[r.s].fps, r.fps);
        EXPECT_EQ(c[r.s].loop, r.loop) << i;
        EXPECT_EQ(c[r.s].hitFrame, r.hit) << i;
    }
}

TEST(ClipDefaults, UnitTypeBuiltInTableAndUntypedUnitUseThem) {
    const ClipSet def;
    const UnitType plain;
    EXPECT_TRUE(SameClips(plain.clips, def));

    UnitTypeTable builtin;
    builtin.LoadBuiltInDefaults();
    for (const auto& t : builtin.All()) EXPECT_TRUE(SameClips(t.clips, def)) << t.name;

    const Unit untyped(0.0f, 0.0f, kSquareSize); // chưa ApplyType: vẫn animation được như trước
    EXPECT_TRUE(SameClips(untyped.clips, def));
}

// ===========================================================================
// 2. Đọc dữ liệu
// ===========================================================================
TEST(ClipParsing, ReadsEveryKeyAndNeverTouchesLoop) {
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(Load(t, "[Archer]\nhp = 70\n"
        "idle.frames = 8\nidle.fps = 5.5\nwalk.frames = 12\nwalk.fps = 15\n"
        "attack.frames = 9\nattack.fps = 18\nattack.hit = 6\ndead.frames = 10\ndead.fps = 8\n", &err)) << err;
    const ClipSet& c = t.Get(0).clips;
    EXPECT_EQ(c[UnitState::Idle].frameCount, 8);
    EXPECT_FLOAT_EQ(c[UnitState::Idle].fps, 5.5f);
    EXPECT_EQ(c[UnitState::Walk].frameCount, 12);
    EXPECT_FLOAT_EQ(c[UnitState::Walk].fps, 15.0f);
    EXPECT_EQ(c[UnitState::Attack].frameCount, 9);
    EXPECT_FLOAT_EQ(c[UnitState::Attack].fps, 18.0f);
    EXPECT_EQ(c[UnitState::Attack].hitFrame, 6);
    EXPECT_EQ(c[UnitState::Dead].frameCount, 10);
    EXPECT_FLOAT_EQ(c[UnitState::Dead].fps, 8.0f);
    // Lặp / không lặp là logic của trạng thái, không đổi theo dữ liệu.
    EXPECT_TRUE(c[UnitState::Idle].loop);
    EXPECT_TRUE(c[UnitState::Walk].loop);
    EXPECT_FALSE(c[UnitState::Attack].loop);
    EXPECT_FALSE(c[UnitState::Dead].loop);
    // Các clip không có khung trúng đòn.
    EXPECT_EQ(c[UnitState::Idle].hitFrame, -1);
    EXPECT_EQ(c[UnitState::Walk].hitFrame, -1);
    EXPECT_EQ(c[UnitState::Dead].hitFrame, -1);
    EXPECT_EQ(t.Get(0).hpMax, 70); // khóa thường vẫn đọc bình thường cạnh khóa clip
}

TEST(ClipParsing, UnlistedKeysKeepDefaults) {
    UnitTypeTable t;
    ASSERT_TRUE(Load(t, "[Plain]\nwalk.fps = 20\n"));
    const ClipSet def;
    const ClipSet& c = t.Get(0).clips;
    EXPECT_FLOAT_EQ(c[UnitState::Walk].fps, 20.0f);
    EXPECT_EQ(c[UnitState::Walk].frameCount, def[UnitState::Walk].frameCount);
    EXPECT_TRUE(SameClip(c[UnitState::Idle], def[UnitState::Idle]));
    EXPECT_TRUE(SameClip(c[UnitState::Attack], def[UnitState::Attack]));
    EXPECT_TRUE(SameClip(c[UnitState::Dead], def[UnitState::Dead]));
}

TEST(ClipParsing, EachTypeHasItsOwnClips) {
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(Load(t, "[Fast]\nwalk.fps = 20\nattack.hit = 1\n[Slow]\nattack.frames = 20\nattack.fps = 10\nattack.hit = 15\n[Plain]\n", &err)) << err;
    const ClipSet def;
    const UnitType& fast = Type(t, "Fast");
    const UnitType& slow = Type(t, "Slow");
    const UnitType& plain = Type(t, "Plain");
    EXPECT_FLOAT_EQ(fast.clips[UnitState::Walk].fps, 20.0f);
    EXPECT_EQ(fast.clips[UnitState::Attack].hitFrame, 1);
    EXPECT_EQ(fast.clips[UnitState::Attack].frameCount, def[UnitState::Attack].frameCount);
    EXPECT_EQ(slow.clips[UnitState::Attack].frameCount, 20);
    EXPECT_EQ(slow.clips[UnitState::Attack].hitFrame, 15);
    EXPECT_FLOAT_EQ(slow.clips[UnitState::Walk].fps, def[UnitState::Walk].fps); // không rò từ loại trước
    EXPECT_TRUE(SameClips(plain.clips, def));                                    // loại không ghi gì: toàn mặc định
}

TEST(ClipParsing, KeyOrderDoesNotMatter) {
    UnitTypeTable a, b;
    ASSERT_TRUE(Load(a, "[T]\nattack.hit = 9\nattack.frames = 10\n"));
    ASSERT_TRUE(Load(b, "[T]\nattack.frames = 10\nattack.hit = 9\n"));
    EXPECT_TRUE(SameClips(a.Get(0).clips, b.Get(0).clips));
    EXPECT_EQ(a.Get(0).clips[UnitState::Attack].hitFrame, 9);
}

TEST(ClipParsing, AcceptsBoundaryValues) {
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(Load(t, "[Min]\nidle.frames = 1\nidle.fps = 0.25\nattack.frames = 1\nattack.hit = 0\n"
        "[Max]\nwalk.frames = 64\nwalk.fps = 120\nattack.frames = 64\nattack.hit = 63\n", &err)) << err;
    EXPECT_EQ(Type(t, "Min").clips[UnitState::Idle].frameCount, 1);
    EXPECT_FLOAT_EQ(Type(t, "Min").clips[UnitState::Idle].fps, 0.25f);
    EXPECT_EQ(Type(t, "Min").clips[UnitState::Attack].hitFrame, 0);
    EXPECT_EQ(Type(t, "Max").clips[UnitState::Walk].frameCount, kMaxClipFrames);
    EXPECT_FLOAT_EQ(Type(t, "Max").clips[UnitState::Walk].fps, kMaxClipFps);
    EXPECT_EQ(Type(t, "Max").clips[UnitState::Attack].hitFrame, 63);
}

TEST(ClipParsing, RejectsBadValuesWithLineNumberAndKeepsOldTable) {
    struct Case { const char* text; const char* expectInError; };
    const Case cases[] = {
        { "[A]\nidle.frames = 0\n", "dong 2" },
        { "[A]\nidle.frames = 65\n", "dong 2" },            // vượt kMaxClipFrames
        { "[A]\nidle.frames = 2.5\n", "dong 2" },           // phải là số nguyên
        { "[A]\nidle.frames = abc\n", "dong 2" },
        { "[A]\nwalk.fps = 0\n", "dong 2" },                // fps = 0: clip không chạy, đòn đánh không bao giờ kết thúc
        { "[A]\nwalk.fps = -1\n", "dong 2" },
        { "[A]\nwalk.fps = 121\n", "dong 2" },              // vượt kMaxClipFps
        { "[A]\nwalk.fps = fast\n", "dong 2" },
        { "[A]\nattack.hit = -1\n", "dong 2" },             // đòn đánh phải có khung trúng đòn
        { "[A]\nattack.hit = 64\n", "dong 2" },
        { "[A]\nidle.hit = 1\n", "dong 2" },                // chỉ clip đánh mới có khung trúng đòn
        { "[A]\ndead.hit = 1\n", "dong 2" },
        { "[A]\nidle.loop = false\n", "dong 2" },           // lặp hay không là logic game, không chỉnh bằng dữ liệu
        { "[A]\nattack.loop = true\n", "dong 2" },
        { "[A]\nidle.frame = 3\n", "dong 2" },              // gõ sai tên trường
        { "[A]\nsleep.frames = 3\n", "dong 2" },            // không có trạng thái này
        { "[A]\n.frames = 3\n", "dong 2" },
        { "[A]\nattack.frames =\n", "dong 2" },
        { "[A]\nwalk.fps = 5\nwalk.fps = 6\n", "dong 3" },  // khai báo trùng
        // Kiểm tra chéo: báo ở dòng [TênLoại] của loại bị lỗi.
        { "[A]\nattack.hit = 5\n", "dong 1" },              // mặc định attack.frames = 5 nên khung 5 nằm ngoài clip
        { "[A]\nattack.frames = 3\n", "dong 1" },           // attack.hit mặc định 3 nằm ngoài clip 3 khung
        { "[A]\nhp = 5\n[B]\nattack.frames = 2\n", "dong 3" },
        { "[A]\nattack.frames = 4\nattack.hit = 4\n[B]\n", "dong 1" },
    };
    UnitTypeTable t;
    t.LoadBuiltInDefaults();
    const int before = t.Count();
    for (const Case& c : cases) {
        std::string err;
        EXPECT_FALSE(Load(t, c.text, &err)) << c.text;
        EXPECT_NE(err.find(c.expectInError), std::string::npos) << c.text << " -> " << err;
        EXPECT_EQ(t.Count(), before) << "bảng cũ phải giữ nguyên";
    }
}

TEST(ClipParsing, HitFrameOutsideTheClipNamesTheTypeAndKeys) {
    UnitTypeTable t;
    std::string err;
    EXPECT_FALSE(Load(t, "[Knight]\nhp = 50\nattack.frames = 3\n", &err));
    EXPECT_NE(err.find("Knight"), std::string::npos) << err;
    EXPECT_NE(err.find("attack.hit"), std::string::npos) << err;
    EXPECT_NE(err.find("attack.frames"), std::string::npos) << err;
    EXPECT_TRUE(t.Empty());
}

// ===========================================================================
// 3. Unit dùng clip của loại mình
// ===========================================================================
TEST(ClipUnit, ApplyTypeCopiesTheClipsAndReapplyReplacesThem) {
    UnitTypeTable t;
    ASSERT_TRUE(Load(t, kTypesText));
    Unit u(0.0f, 0.0f, kSquareSize);
    u.ApplyType(Type(t, "Slow"), t.IndexOf("Slow"));
    EXPECT_TRUE(SameClips(u.clips, Type(t, "Slow").clips));
    EXPECT_EQ(u.clips[UnitState::Attack].hitFrame, 15);
    u.ApplyType(Type(t, "Quick"), t.IndexOf("Quick"));
    EXPECT_TRUE(SameClips(u.clips, ClipSet{}));
}

TEST(ClipUnit, SpawnedUnitsCarryTheirTypesClips) {
    GameState g;
    ASSERT_TRUE(Load(g.unitTypes, kTypesText));
    const EntityId quick = g.AddUnit(100.0f, 100.0f, Team::Player, g.unitTypes.IndexOf("Quick")).id;
    const EntityId slow = g.AddUnit(200.0f, 100.0f, Team::Player, g.unitTypes.IndexOf("Slow")).id;
    EXPECT_EQ(g.FindUnit(quick)->clips[UnitState::Attack].hitFrame, 3);
    EXPECT_EQ(g.FindUnit(slow)->clips[UnitState::Attack].hitFrame, 15);
    EXPECT_EQ(g.FindUnit(slow)->clips[UnitState::Dead].frameCount, 12);
}

TEST(ClipUnit, HitAndEndOfSwingFollowTheUnitsOwnClip) {
    UnitTypeTable t;
    ASSERT_TRUE(Load(t, kTypesText));
    struct Row { const char* type; float hitAt; float endAt; };
    const Row rows[] = { { "Quick", 0.3f, 0.5f }, { "Slow", 1.5f, 2.0f } };
    for (const Row& r : rows) {
        Unit attacker(0.0f, 0.0f, kSquareSize);
        attacker.ApplyType(Type(t, r.type), t.IndexOf(r.type));
        attacker.Cooldown = 1000.0f; // chỉ một đòn trong cả phép thử: hết clip là về Idle chứ không vung tiếp
        const Unit target(30.0f, 0.0f, kSquareSize);

        int hits = 0;
        float hitTime = -1.0f, endTime = -1.0f;
        for (int k = 1; k <= 4 * kTickRate; ++k) {
            const bool hit = attacker.UpdateState(kTickDt, &target, true);
            const float now = static_cast<float>(k) * kTickDt;
            if (hit) {
                ++hits;
                if (hitTime < 0.0f) hitTime = now;
            }
            if (k > 1 && attacker.state != UnitState::Attack) { endTime = now; break; }
        }
        EXPECT_EQ(hits, 1) << r.type << ": mỗi đòn chỉ gây sát thương đúng một lần";
        ExpectOnTime(hitTime, r.hitAt, 2, std::string(r.type) + " hit");
        ExpectOnTime(endTime, r.endAt, 3, std::string(r.type) + " end of swing");
    }
}

TEST(ClipUnit, CorpseDisappearsAfterTheTypesDeadClip) {
    UnitTypeTable t;
    ASSERT_TRUE(Load(t, kTypesText));
    struct Row { const char* type; float goneAt; };
    const Row rows[] = { { "Quick", 4.0f / 6.0f }, { "Slow", 2.0f } };
    for (const Row& r : rows) {
        Unit u(0.0f, 0.0f, kSquareSize);
        u.ApplyType(Type(t, r.type), t.IndexOf(r.type));
        u.HpValue = 0;
        float goneAt = -1.0f;
        for (int k = 1; k <= 4 * kTickRate; ++k) {
            u.UpdateState(kTickDt, nullptr, false);
            EXPECT_EQ(u.state, UnitState::Dead);
            if (u.IsGone()) { goneAt = static_cast<float>(k) * kTickDt; break; }
        }
        ExpectOnTime(goneAt, r.goneAt, 2, r.type);
    }
}

TEST(ClipUnit, LoopingClipsCycleThroughTheTypesFrameCount) {
    UnitTypeTable t;
    ASSERT_TRUE(Load(t, "[Dancer]\nidle.frames = 7\nidle.fps = 14\nwalk.frames = 3\nwalk.fps = 6\n"));
    Unit idle(0.0f, 0.0f, kSquareSize);
    idle.ApplyType(t.Get(0), 0);
    Unit walker(0.0f, 0.0f, kSquareSize);
    walker.ApplyType(t.Get(0), 0);
    walker.path.assign({ Waypoint{ 5000.0f, 0.0f } }); // có đường đi: UpdateState chuyển sang Walk (không tự di chuyển)

    std::set<int> idleFrames, walkFrames;
    for (int k = 0; k < 4 * kTickRate; ++k) {
        idle.UpdateState(kTickDt, nullptr, false);
        walker.UpdateState(kTickDt, nullptr, false);
        EXPECT_EQ(idle.state, UnitState::Idle);
        EXPECT_EQ(walker.state, UnitState::Walk);
        idleFrames.insert(idle.anim.frame);
        walkFrames.insert(walker.anim.frame);
    }
    EXPECT_EQ(idleFrames, (std::set<int>{ 0, 1, 2, 3, 4, 5, 6 }));
    EXPECT_EQ(walkFrames, (std::set<int>{ 0, 1, 2 }));
}

// ===========================================================================
// 4. Mô phỏng thật: Simulation dùng clip của từng đơn vị
// ===========================================================================
TEST(ClipSimulation, DamageLandsAtEachTypesOwnHitFrame) {
    GameState g;
    g.map = OpenMap(12, 12);
    ASSERT_TRUE(Load(g.unitTypes, kTypesText));
    const auto add = [&](const char* type, Team team, float x, float y) {
        return g.AddUnit(x, y, team, g.unitTypes.IndexOf(type)).id;
    };
    // Hai cặp đánh nhau song song, cách nhau 40 px: trong tầm đánh (khoảng hở giữa hai hit box 40 - 24 = 16 px <= range 20),
    // nên không ai phải đi tới gần hơn trước khi vung đòn.
    const EntityId quick = add("Quick", Team::Player, 200.0f, 200.0f);
    const EntityId dummyQ = add("Dummy", Team::Enemy, 240.0f, 200.0f);
    const EntityId slow = add("Slow", Team::Player, 200.0f, 500.0f);
    const EntityId dummyS = add("Dummy", Team::Enemy, 240.0f, 500.0f);
    g.FindUnit(quick)->OrderAttack(dummyQ);
    g.FindUnit(slow)->OrderAttack(dummyS);

    float firstQ = -1.0f, firstS = -1.0f;
    for (int k = 1; k <= 4 * kTickRate; ++k) {
        StepSimulation(g, kTickDt);
        const float now = static_cast<float>(k) * kTickDt;
        const Unit* dq = g.FindUnit(dummyQ);
        const Unit* ds = g.FindUnit(dummyS);
        ASSERT_TRUE(dq != nullptr && ds != nullptr);
        if (firstQ < 0.0f && dq->HpValue < dq->HpMax) firstQ = now;
        if (firstS < 0.0f && ds->HpValue < ds->HpMax) firstS = now;
    }
    ExpectOnTime(firstQ, 0.3f, 2, "Quick"); // clip mặc định: khung 3 / 10 fps
    ExpectOnTime(firstS, 1.5f, 2, "Slow");  // clip riêng: khung 15 / 10 fps
}

TEST(ClipSimulation, CorpseIsRemovedAfterTheTypesDeadClip) {
    GameState g;
    g.map = OpenMap(12, 12);
    ASSERT_TRUE(Load(g.unitTypes, kTypesText));
    const auto add = [&](const char* type, Team team, float x, float y) {
        return g.AddUnit(x, y, team, g.unitTypes.IndexOf(type)).id;
    };
    const EntityId quick = add("Quick", Team::Player, 200.0f, 200.0f);
    const EntityId slow = add("Slow", Team::Player, 200.0f, 500.0f);
    add("Dummy", Team::Player, 600.0f, 200.0f); // người đứng xem: mỗi phe còn ít nhất một người
    add("Dummy", Team::Enemy, 600.0f, 500.0f);
    g.FindUnit(quick)->HpValue = 0;
    g.FindUnit(slow)->HpValue = 0;

    float goneQ = -1.0f, goneS = -1.0f;
    for (int k = 1; k <= 4 * kTickRate; ++k) {
        StepSimulation(g, kTickDt);
        const float now = static_cast<float>(k) * kTickDt;
        if (goneQ < 0.0f && g.FindUnit(quick) == nullptr) goneQ = now;
        if (goneS < 0.0f && g.FindUnit(slow) == nullptr) goneS = now;
    }
    ExpectOnTime(goneQ, 4.0f / 6.0f, 2, "Quick"); // clip mặc định: 4 khung / 6 fps
    ExpectOnTime(goneS, 2.0f, 2, "Slow");         // clip riêng: 12 khung / 6 fps
}

// ===========================================================================
// 5. Dữ liệu đi kèm
// ===========================================================================
TEST(ClipData, ShippedUnitsFileDeclaresValidClipsAndMatchesBuiltIns) {
    const std::string path = FindDataFile("Data/units.txt");
    if (path.empty()) { std::printf("      (skip: Data/units.txt not found)\n"); return; }
    UnitTypeTable units;
    std::string err;
    ASSERT_TRUE(units.LoadFromFile(path, &err)) << err;

    const ClipSet def;
    for (const auto& u : units.All()) {
        for (int i = 0; i < kUnitStateCount; ++i) {
            const AnimClip& c = u.clips.clips[i];
            EXPECT_GE(c.frameCount, 1) << u.name << " state " << i;
            EXPECT_LE(c.frameCount, kMaxClipFrames) << u.name << " state " << i;
            EXPECT_GT(c.fps, 0.0f) << u.name << " state " << i;
            EXPECT_LE(c.fps, kMaxClipFps) << u.name << " state " << i;
            EXPECT_EQ(c.loop, def.clips[i].loop) << u.name << " state " << i;
        }
        const AnimClip& attack = u.clips[UnitState::Attack];
        EXPECT_GE(attack.hitFrame, 0) << u.name;
        EXPECT_LT(attack.hitFrame, attack.frameCount) << u.name;
    }

    // Dữ liệu dự phòng khớp với tệp (cùng tên loại, cùng clip): chạy không có file vẫn ra đúng hoạt ảnh.
    UnitTypeTable builtin;
    builtin.LoadBuiltInDefaults();
    for (const auto& b : builtin.All()) {
        const int idx = units.IndexOf(b.name);
        ASSERT_GE(idx, 0) << b.name;
        EXPECT_TRUE(SameClips(units.Get(idx).clips, b.clips)) << b.name;
    }
}
