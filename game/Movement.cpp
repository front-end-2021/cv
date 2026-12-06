#include "game/Movement.h"
#include <algorithm>
#include <cmath>
#include "Pathfinder.h"
#include "game/PathService.h"

namespace {
    // ---- Phát hiện kẹt ----
    constexpr float kStuckWindow = 0.5f;          // giây: cửa sổ đo tiến độ
    constexpr float kStuckProgressRatio = 0.3f;   // nhích được >= 30% quãng đường đáng lẽ đi thì coi là đang tiến
    constexpr float kHardStuckDist = 4.0f;        // nhích dưới mức này (px) trong cả cửa sổ = đứng yên hoàn toàn
    constexpr int kHardStuckWindowsToAct = 3;     // đứng yên ngần cửa sổ liên tiếp (1,5 giây) thì ra tay
    constexpr int kNearGoalPoorWindows = 2;       // gần đích mà tiến độ kém ngần cửa sổ liên tiếp (1 giây) = coi như đã tới
    constexpr int kPoorWindowsToAct = 6;          // tiến độ kém (dù vẫn nhích) ngần cửa sổ liên tiếp (3 giây) thì ra tay
    constexpr float kArriveSlack = 2.0f * kSquareSize; // kẹt trong bán kính này quanh đích thì coi như đã tới
    constexpr int kMaxUnstick = 2;                // số lần tính lại đường vì kẹt trước khi bỏ lệnh
    constexpr int kBlockedTicksToRepath = 4;      // bị tường chặn ngần tick liên tiếp (~0,13 giây) thì tính lại đường
    // Qua mốc TRUNG GIAN khi cách nó dưới ngần này và nhìn thấy mốc kế tiếp. Nhiều lính dồn về cùng một mốc (góc tường, khe hẹp) không thể cùng đứng đúng điểm đó: bắt buộc chạm đúng sẽ khiến họ xoay vòng quanh mốc.
    constexpr float kWaypointReach = kSquareSize;

    // ---- Chạm lính khác ----
    // Lính KHÔNG đẩy nhau. Hit box không được chồng lên hit box của lính khác: bước đi bị cắt lại đúng chỗ hai hit box chạm nhau.
    // Bị chặn (gần như không nhích nổi) vài tick liên tiếp thì lính xin đường mới tránh lính chặn đường (game/PathService.cpp).
    constexpr float kBumpFraction = 0.25f;        // bước đi chỉ đi được dưới 25% vì lính khác = đang bị chặn
    constexpr int kUnitBlockTicksToRepath = 3;    // bị chặn ngần tick liên tiếp (0,1 giây) thì tìm đường vòng (chờ chút: lính kia có thể tự đi khỏi)
    constexpr float kAvoidCooldown = 0.4f;        // giãn cách tối thiểu giữa hai lần tìm đường vòng (giây)
    constexpr int kMaxAvoid = 6;                  // số lần tìm đường vòng liên tiếp trước khi chuyển sang chờ rồi xuyên qua
    constexpr float kAvoidMemory = 2.5f;          // sau lần chạm gần nhất, ngần này giây mọi yêu cầu đường đều tránh lính khác
    constexpr float kGhostAfterInCombat = 0.8f;   // lính đang đuổi / đánh nhau (đám đông quanh mục tiêu, đồng đội chặn nhau) chờ ngắn hơn: trận đánh không được đứng hình
    constexpr float kGhostAfter = 5.0f;           // bị lính khác chặn liên tục ngần giây mà không có đường vòng (lối hẹp đối đầu)...
    constexpr float kJobBlockedGiveUp = 1.0f;     // thợ đang đi tới chỗ làm việc mà bị lính khác chặn liên tục ngần giây: dừng, để logic làm việc thử điểm khác (không xuyên qua lính, không bỏ việc)
    constexpr int kJobSoftFailuresBeforeGhost = 2; // thợ đã dừng để thử điểm khác ngần lần liên tiếp mà vẫn bị chặn: lần sau được tạm xuyên qua
    constexpr float kSqueezeTime = kAvoidSqueezeTime;
    constexpr float kAvoidEpisodeLimit = 6.0f;    // tránh lính khác liên tục ngần giây mà chưa thoát: xem Unit::avoidEpisode
    constexpr float kGhostTime = 0.8f;            // ...thì được tạm xuyên qua lính khác ngần giây: không bao giờ kẹt cứng, và vẫn không ai đẩy ai
    constexpr float kCrowdedGoalRadius = 4.0f * kSquareSize; // đích đã bị lính đứng yên vây kín (bị chặn ở đây mà không có đường vào) và mình ở trong bán kính này: coi như đã tới
    constexpr float kTouchSlop = 0.25f;           // hit box chồng nhau sâu hơn mức này (px) mới tính là chồng

    enum class StepResult { Full, Partial, None };

    // Đưa lính tới (nx, ny). Đứng được ở đó thì đi thẳng; không thì trượt dọc tường theo từng trục.
    StepResult StepTo(const TileMap& map, Unit& u, float nx, float ny) {
        // Đang bị kẹt TRONG tường (ví dụ chỗ xuất phát quá chật) thì cho đi tự do để thoát ra.
        if (!map.CanBoxStandAt(u.x, u.y, kSquareSize)) { u.x = nx; u.y = ny; return StepResult::Full; }
        if (map.CanBoxStandAt(nx, ny, kSquareSize)) { u.x = nx; u.y = ny; return StepResult::Full; }
        bool moved = false;
        if (nx != u.x && map.CanBoxStandAt(nx, u.y, kSquareSize)) { u.x = nx; moved = true; }
        if (ny != u.y && map.CanBoxStandAt(u.x, ny, kSquareSize)) { u.y = ny; moved = true; }
        return moved ? StepResult::Partial : StepResult::None;
    }

    // Phần (0..1) của bước (dx, dy) mà `u` đi được trước khi hit box của nó chạm hit box một lính khác (1 = đi hết bước).
    // Lính đã chồng sẵn (xuất hiện chồng nhau) thì được đi ra xa / đi ngang, chỉ không được tiến sâu thêm.
    // `blocker` = lính chặn gần nhất (nullptr nếu không ai chặn).
    float UnitClearFraction(const GameState& g, const Unit& u, float dx, float dy, const Unit*& blocker) {
        blocker = nullptr;
        const float a = dx * dx + dy * dy;
        if (a < 1e-9f) return 1.0f;
        const float cx = u.HitCenterX(), cy = u.HitCenterY();
        float best = 1.0f;
        for (const Unit& o : g.units) {
            if (&o == &u || !o.IsAlive()) continue;
            const float minDist = (u.hitSize + o.hitSize) * 0.5f;
            const float px = cx - o.HitCenterX();
            const float py = cy - o.HitCenterY();
            if (std::abs(px) > minDist + std::abs(dx) + 1.0f || std::abs(py) > minDist + std::abs(dy) + 1.0f) continue; // xa, khỏi tính căn
            const float b = px * dx + py * dy; // < 0: đang tiến lại gần lính kia
            if (b >= 0.0f) continue;
            const float c = px * px + py * py - minDist * minDist;
            float t = 0.0f;
            if (c > 0.0f) {
                const float disc = b * b - a * c;
                if (disc < 0.0f) continue;                  // đường đi không chạm
                t = std::max(0.0f, (-b - std::sqrt(disc)) / a);
                if (t >= 1.0f) continue;                    // chưa chạm trong bước này
            }
            if (t < best) { best = t; blocker = &o; }
        }
        return best;
    }

    // Sau khi đã đi (kể cả trượt dọc tường): có đang chồng sâu lên hit box của ai mà còn TIẾN LẠI GẦN so với chỗ cũ (ox, oy) không?
    const Unit* NewlyOverlapping(const GameState& g, const Unit& u, float ox, float oy) {
        const float cx = u.HitCenterX(), cy = u.HitCenterY();
        const float shiftX = u.x - ox, shiftY = u.y - oy; // tâm hit box dịch đúng bằng độ dịch của lính
        for (const Unit& o : g.units) {
            if (&o == &u || !o.IsAlive()) continue;
            const float minDist = (u.hitSize + o.hitSize) * 0.5f;
            const float qx = o.HitCenterX(), qy = o.HitCenterY();
            const float nowD = std::hypot(cx - qx, cy - qy);
            if (nowD >= minDist - kTouchSlop) continue;
            const float beforeD = std::hypot(cx - shiftX - qx, cy - shiftY - qy);
            if (nowD < beforeD - 1e-3f) return &o; // chồng và đang lại gần hơn
        }
        return nullptr;
    }

    // Lách qua lính chắn đường khi không có đường vòng (lối hẹp, đối đầu): thay vì đứng chờ, trượt quanh hit box của lính đó (đi theo tiếp tuyến, không lại gần
    // thêm) về phía đang đi tới; đối đầu thì lách về bên PHẢI của mình (như đi xe), nên hai bên đối đầu cùng lách là qua nhau được. Không ai bị đẩy.
    bool TrySqueeze(GameState& g, Unit& u, float nx, float ny, const Unit& blocker) {
        const float mx = nx - u.x, my = ny - u.y;
        const float len = std::hypot(mx, my);
        if (len < 1e-4f) return false;
        float cx = u.HitCenterX() - blocker.HitCenterX(), cy = u.HitCenterY() - blocker.HitCenterY();
        const float cl = std::hypot(cx, cy);
        if (cl < 1e-3f) return false;
        cx /= cl; cy /= cl;
        const float ax = -cy, ay = cx;                   // một trong hai tiếp tuyến quanh lính chắn đường
        const float along = (mx * ax + my * ay) / len;   // tiếp tuyến đó có cùng chiều với hướng đang đi không
        float tx = ax, ty = ay;
        if (std::abs(along) > 0.2f) {
            if (along < 0.0f) { tx = -ax; ty = -ay; }
        }
        else {
            const float rx = -my / len, ry = mx / len;   // bên phải của hướng đi (y hướng xuống màn hình)
            if (rx * ax + ry * ay < 0.0f) { tx = -ax; ty = -ay; }
        }
        const float step = len * 0.8f;
        const Unit* other = nullptr;
        const float f = UnitClearFraction(g, u, tx * step, ty * step, other);
        if (f < 0.5f) return false;
        const float ox = u.x, oy = u.y;
        if (StepTo(g.map, u, ox + tx * step * f, oy + ty * step * f) == StepResult::None) return false;
        if (NewlyOverlapping(g, u, ox, oy)) { u.x = ox; u.y = oy; return false; }
        return std::hypot(u.x - ox, u.y - oy) > 0.2f;
    }

    // StepTo, nhưng không để hit box chồng lên lính khác: bước đi bị cắt đúng chỗ hai hit box chạm nhau.
    // `bumped` = true nếu vì lính khác mà chỉ đi được dưới kBumpFraction của bước (gần như đứng lại); `blocker` = lính chặn.
    StepResult StepToAvoidingUnits(GameState& g, Unit& u, float nx, float ny, const Unit*& blocker, bool& bumped, bool& squeezed) {
        bumped = false;
        squeezed = false;
        blocker = nullptr;
        if (u.ghostTimer > 0.0f) return StepTo(g.map, u, nx, ny); // đang tạm xuyên qua lính khác
        const float t = UnitClearFraction(g, u, nx - u.x, ny - u.y, blocker);
        bumped = (blocker != nullptr && t < kBumpFraction);
        if (bumped && u.squeezeTimer > 0.0f && TrySqueeze(g, u, nx, ny, *blocker)) { // không có đường vòng: lách qua
            bumped = false;
            squeezed = true; // vẫn tính là đang bị chặn về mặt thời gian (xem MoveUnitAlongPath): lách mãi mà không qua được thì cuối cùng cũng xuyên qua
            return StepResult::Partial;
        }
        if (t < 1e-4f) return StepResult::None;
        const float ox = u.x, oy = u.y;
        StepResult r = StepTo(g.map, u, ox + (nx - ox) * t, oy + (ny - oy) * t);
        if (r == StepResult::None) return r;
        if (const Unit* hit = NewlyOverlapping(g, u, ox, oy)) { // trượt dọc tường có thể đưa lính vào hit box người khác
            u.x = ox; u.y = oy;
            blocker = hit;
            bumped = true;
            return StepResult::None;
        }
        return (t < 1.0f && r == StepResult::Full) ? StepResult::Partial : r;
    }

    // Thợ đang đi tới chỗ làm việc (cây, mỏ, công trình, kho): đích là một ĐIỂM đứng cụ thể, "tới gần đích" không đủ để làm việc.
    bool IsWorkMove(const Unit& u) { return u.job.kind != JobKind::None && u.job.moveIssued; }

    // Bị lính khác chặn liên tục ngần giây thì "quá lâu" (không có đường vòng, lách không qua được): tùy việc đang làm mà xử lý khác nhau.
    float BlockedLimit(const Unit& u) {
        return u.HasTarget() ? kGhostAfterInCombat : IsWorkMove(u) ? kJobBlockedGiveUp : kGhostAfter;
    }
    void OnBlockedTooLong(Unit& u) {
        u.unitBlockTime = 0.0f;
        u.unitBlockTicks = 0;
        if (IsWorkMove(u) && u.job.softFailures < kJobSoftFailuresBeforeGhost) {
            // Chỗ làm việc đang đông người: dừng lại và để logic làm việc (game/Work.cpp) thử điểm tiếp cận khác sau một nhịp chờ.
            // Thử vài lần mà vẫn bị chặn (thợ chen nhau trong lối hẹp, kẹt lẫn nhau) thì thôi, lần sau tạm xuyên qua.
            u.job.blockedByUnits = true;
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            u.CancelPathRequest();
        }
        else if (u.hasMoveGoal && !IsWorkMove(u) && std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y) <= kCrowdedGoalRadius) {
            // Đã gần đích mà đường vào đích bị lính đứng yên chắn kín: dừng ở đây (đừng xuyên qua rồi chồng lên họ).
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            u.CancelPathRequest();
        }
        else {
            u.ghostTimer = kGhostTime;
        }
    }

    // Lính chạm lính khác giữa đường và bị chặn: tìm đường vòng (hoặc coi như đã tới nếu đã sát đích / đích đã có người đứng).
    void HandleBump(GameState& g, Unit& u, const Unit& blocker) {
        u.avoidTimer = kAvoidMemory; // từ giờ mọi yêu cầu đường (kể cả đuổi theo) tránh lính khác
        u.bumpId = blocker.id;
        u.RememberBump(blocker.id);
        if (u.pathPending || u.avoidCooldown > 0.0f) return;

        // Hai lính chặn lẫn nhau (cả hai đang đi và cùng bị bên kia chặn): chỉ bên id lớn hơn nhường (tìm đường vòng), bên id nhỏ cứ giữ đường.
        // Nếu cả hai cùng vòng quanh vị trí hiện tại của nhau thì đường của họ đổi liên tục và họ quay vòng mãi. Bên chờ sẽ đi tiếp ngay khi bên kia
        // tránh xong (hoặc xuyên qua sau một lúc). Lính kia chỉ đang đi ngang qua thì không cần: cứ tìm đường vòng bình thường.
        const bool mutual = blocker.unitBlockTicks > 0 && blocker.bumpId == u.id && (!blocker.path.empty() || blocker.pathPending);
        if (mutual && blocker.id > u.id) return;

        // Thợ đang đi tới chỗ làm việc không được "coi như đã tới" ở gần đích (không làm việc được): xem kJobBlockedGiveUp.
        if (u.hasMoveGoal && !IsWorkMove(u)) {
            const float toGoal = std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y);
            const bool blockerStill = blocker.path.empty() && !blocker.pathPending;
            const bool goalTaken = blockerStill && toGoal <= kCrowdedGoalRadius &&
                std::hypot(blocker.x - u.moveGoal.x, blocker.y - u.moveGoal.y) <= kArriveSlack;
            if (toGoal <= kArriveSlack || goalTaken) { // sát đích rồi, hoặc đích đã có lính đứng yên: dừng ở đây, nhường chỗ
                u.path.clear();
                u.hasMoveGoal = false;
                u.unstickCount = 0;
                u.CancelPathRequest();
                return;
            }
        }
        if (u.avoidCount >= kMaxAvoid) { u.squeezeTimer = kSqueezeTime; return; } // hết cách tìm đường vòng: chờ rồi tạm xuyên qua (xem MoveUnitAlongPath)

        if (u.hasMoveGoal) {
            ++u.avoidCount;
            u.avoidCooldown = kAvoidCooldown;
            RequestPath(g, u, u.moveGoal.x, u.moveGoal.y, PathPurpose::Unstick);
        }
        else if (u.HasTarget()) {
            const Unit* target = g.FindUnit(u.attackTargetId);
            if (!target || !target->IsAlive()) return;
            ++u.avoidCount;
            u.avoidCooldown = kAvoidCooldown;
            RequestPath(g, u, target->x, target->y, PathPurpose::Chase);
            u.chaseGoalX = target->x;
            u.chaseGoalY = target->y;
            u.repathTimer = 0.25f;
        }
    }

    // Tính lại đường tới đích của lệnh đi; thử nhiều lần vẫn kẹt thì bỏ lệnh.
    void RepathOrGiveUp(GameState& g, Unit& u) {
        if (u.pathPending) return; // đang chờ đường mới, đừng xin chồng lên
        if (u.unstickCount >= kMaxUnstick) {
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            return;
        }
        ++u.unstickCount;
        RequestPath(g, u, u.moveGoal.x, u.moveGoal.y, PathPurpose::Unstick);
    }

    // Đã bị chặn (tường) hoặc đứng yên quá lâu dù còn đường đi.
    void HandleStuck(GameState& g, Unit& u, bool nearGoalCountsAsArrived) {
        if (u.hasMoveGoal) {
            const float toGoal = std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y);
            if (nearGoalCountsAsArrived && toGoal <= kArriveSlack) {
                u.path.clear();
                u.hasMoveGoal = false;
                u.unstickCount = 0;
                u.CancelPathRequest();
                return;
            }
            RepathOrGiveUp(g, u);
        }
        else {
            // Đang đuổi theo mục tiêu: bỏ đường cũ, UpdateUnit sẽ xin đường mới ngay lượt tới.
            u.path.clear();
            u.repathTimer = 0.0f;
        }
    }

    // Đo tiến độ mỗi cửa sổ kStuckWindow giây. Ba mức:
    //  - tiến bình thường (>= 30% quãng đường đáng lẽ đi): xóa mọi bộ đếm;
    //  - kém (dưới 30%) kéo dài: gần đích thì coi như đã tới (cả đám chen chúc quanh đích); xa đích thì tính lại đường;
    //  - gần như đứng yên (dưới kHardStuckDist): ra tay sớm hơn.
    void MonitorProgress(GameState& g, Unit& u, float dt) {
        if (u.path.empty() || u.state == UnitState::Attack) {
            u.ResetProgressMonitor();
            return;
        }
        u.stuckTimer += dt;
        if (u.stuckTimer < kStuckWindow) return;

        const float moved = std::hypot(u.x - u.stuckRefX, u.y - u.stuckRefY);
        const float expected = u.MoveSpeed * u.stuckTimer;
        u.stuckTimer = 0.0f;
        u.stuckRefX = u.x;
        u.stuckRefY = u.y;

        if (moved >= expected * kStuckProgressRatio) { // đang tiến bình thường
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            u.unstickCount = 0;
            u.avoidCount = 0;
            return;
        }
        // Chậm vì bị LÍNH KHÁC chặn (xếp hàng qua lối hẹp, chen chúc): đã có cách xử lý riêng (tìm đường vòng, lách, tạm xuyên qua: xem
        // MoveUnitAlongPath), không phải kẹt tường nên không tính, kẻo lính xếp hàng chờ tới lượt lại bị bỏ lệnh giữa chừng.
        if (u.unitBlockTicks > 0 || u.unitBlockTime > 0.0f || u.squeezeTimer > 0.0f || u.ghostTimer > 0.0f) {
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            return;
        }
        ++u.poorWindows;
        u.hardStuckWindows = (moved < kHardStuckDist) ? u.hardStuckWindows + 1 : 0;

        // Gần đích (còn <= 2 mốc) mà vẫn chen chúc không tiến nổi: dừng ở đây, nhường chỗ cho lính khác.
        if (u.hasMoveGoal && u.path.size() <= 2 && u.poorWindows >= kNearGoalPoorWindows &&
            std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y) <= kArriveSlack) {
            HandleStuck(g, u, true);
            return;
        }
        if (u.hardStuckWindows >= kHardStuckWindowsToAct || u.poorWindows >= kPoorWindowsToAct) {
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            HandleStuck(g, u, true);
        }
    }
}

void MoveUnitAlongPath(GameState& g, Unit& u, float dt) {
    if (u.state == UnitState::Dead) return;

    u.avoidTimer = std::max(0.0f, u.avoidTimer - dt);
    if (u.avoidTimer <= 0.0f && u.bumpHistory[0] != kNoEntity) u.ClearBumpMemory(); // đã lâu không chạm ai: quên
    u.avoidCooldown = std::max(0.0f, u.avoidCooldown - dt);
    u.ghostTimer = std::max(0.0f, u.ghostTimer - dt);
    u.squeezeTimer = std::max(0.0f, u.squeezeTimer - dt);
    // Đồng hồ canh chừng: cứ lách / đi vòng rồi lại chạm suốt nhiều giây mà chưa thoát thì coi như bị chặn quá lâu (gần đích thì dừng, xa thì xuyên qua).
    if (u.avoidTimer > 0.0f && !u.path.empty()) {
        u.avoidEpisode += dt;
        if (u.avoidEpisode >= kAvoidEpisodeLimit) { u.avoidEpisode = 0.0f; OnBlockedTooLong(u); }
    }
    else {
        u.avoidEpisode = 0.0f;
    }

    if (u.state != UnitState::Attack && !u.path.empty()) {
        float budget = u.MoveSpeed * dt;
        bool refused = false; // bị tường chặn hẳn, không nhích nổi
        bool bumped = false;  // bị lính khác chặn (hit box chạm hit box), gần như không nhích nổi
        bool squeezed = false; // vừa lách quanh lính chắn đường (không phải đi trôi chảy)
        const Unit* blocker = nullptr;
        // Có thể đi qua vài mốc trong một tick (mốc đã làm mượt thường thưa): phần bước dư không bị bỏ phí.
        for (int guard = 0; guard < 8 && budget > 0.0f && !u.path.empty(); ++guard) {
            const Waypoint wp = u.path.front();
            const float dx = wp.x - u.x;
            const float dy = wp.y - u.y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            // Mốc trung gian: đủ gần và đã nhìn thấy mốc kế tiếp thì bỏ qua luôn, không cần chạm đúng điểm.
            // (Kiểm tra tầm nhìn ngay tại chỗ nên đi tắt vẫn không cắt vào tường, và không cắt qua hit box của lính khác:
            // mốc trung gian của đường vòng chính là để tránh lính đó, bỏ nó đi là đâm thẳng lại vào lính kia.)
            if (u.path.size() > 1 && dist > budget && dist <= kWaypointReach) {
                const Waypoint& next = *(u.path.begin() + 1);
                const Unit* shortcutBlocker = nullptr;
                if (Pathfinder::HasLineOfSight(g.map, u.x, u.y, next.x, next.y) &&
                    (u.ghostTimer > 0.0f || UnitClearFraction(g, u, next.x - u.x, next.y - u.y, shortcutBlocker) >= 1.0f)) {
                    u.path.pop_front();
                    continue;
                }
            }
            if (dist <= budget) {
                const StepResult r = StepToAvoidingUnits(g, u, wp.x, wp.y, blocker, bumped, squeezed);
                if (r == StepResult::Full) {
                    budget -= dist;
                    u.path.pop_front(); // tới mốc -> sang mốc kế tiếp
                    continue;
                }
                refused = (r == StepResult::None) && !bumped;
            }
            else {
                const float k = budget / dist;
                refused = (StepToAvoidingUnits(g, u, u.x + dx * k, u.y + dy * k, blocker, bumped, squeezed) == StepResult::None) && !bumped;
            }
            break;
        }

        u.blockedTicks = refused ? u.blockedTicks + 1 : 0;
        if (u.blockedTicks >= kBlockedTicksToRepath) {
            u.blockedTicks = 0;
            HandleStuck(g, u, false);
        }

        // Chạm lính khác: không đẩy nhau, mà tìm đường vòng. Không có đường vòng (lối hẹp đối đầu) thì lách, rồi chờ một lúc, rồi tạm xuyên qua.
        if (bumped && blocker) {
            ++u.unitBlockTicks;
            u.unitBlockTime += dt;
            u.bumpId = blocker->id;
            if (u.unitBlockTicks >= kUnitBlockTicksToRepath) HandleBump(g, u, *blocker);
            if (u.unitBlockTime >= BlockedLimit(u)) OnBlockedTooLong(u);
        }
        else if (squeezed && blocker) {
            u.unitBlockTicks = 0;      // đang lách: chưa cần tìm đường vòng nữa, nhưng thời gian bị chặn cứ cộng dồn (lách mãi không qua được thì xuyên qua)
            u.unitBlockTime += dt;
            if (u.unitBlockTime >= BlockedLimit(u)) OnBlockedTooLong(u);
        }
        else {
            // Đi trôi chảy: hết bị chặn. (Kiểu "lách một nhịp, đi một nhịp, lại bị chặn" lặp mãi do đồng hồ canh chừng avoidEpisode lo.)
            u.unitBlockTicks = 0;
            u.unitBlockTime = 0.0f;
        }
    }
    else {
        u.blockedTicks = 0;
        u.unitBlockTicks = 0;
        u.unitBlockTime = 0.0f;
    }

    MonitorProgress(g, u, dt);

    // Hết đường đi, không còn chờ đường mới: lệnh đi đã hoàn thành.
    if (u.hasMoveGoal && u.path.empty() && !u.pathPending && !u.HasTarget()) {
        u.hasMoveGoal = false;
        u.unstickCount = 0;
    }
}
