#include "game/PathService.h"
#include <algorithm>
#include <cmath>
#include "Pathfinder.h"
#include "game/Ai.h"

namespace {
    // Lính đứng yên (hoặc đang bị chính lính khác chặn nên cũng chẳng đi đâu) là vật cản đáng tránh; lính đang đi trôi chảy sẽ tự dời chỗ.
    bool Stationary(const Unit& o) {
        return (o.path.empty() && !o.pathPending) || o.state == UnitState::Attack || o.unitBlockTicks > 0;
    }

    // Vật cản cho lần tìm đường tránh lính. `withSidePhantom`: thêm một vật cản "ảo" ở bên TRÁI lính chặn đường (theo hướng lính đi) để đường
    // vòng đi bên PHẢI của lính (giao thông bên phải, như ngoài đời): hai lính đối đầu thì mỗi bên lách sang phải của mình, lách qua nhau thay
    // vì cùng lách về một phía rồi lại đụng nhau.
    void CollectObstacles(const GameState& g, const Unit& u, const PathRequest& req, bool withSidePhantom, std::vector<PathObstacle>& out) {
        out.clear();
        const EntityId ignore = (req.purpose == PathPurpose::Chase) ? u.attackTargetId : kNoEntity; // mục tiêu đuổi theo chính là đích, không phải vật cản
        const Unit* bump = (u.bumpId != kNoEntity) ? g.FindUnit(u.bumpId) : nullptr;
        if (bump && !bump->IsAlive()) bump = nullptr;
        const auto radiusFor = [&](const Unit& o) { return (u.hitSize + o.hitSize) * 0.5f + kAvoidMargin; };

        // Lính chặn đường luôn là vật cản (kể cả đang đi); các lính đứng yên gần đó xếp theo khoảng cách để giữ ngần gần nhất.
        std::vector<std::pair<float, const Unit*>> near;
        for (const Unit& o : g.units) {
            if (o.id == u.id || !o.IsAlive() || o.id == ignore || &o == bump) continue;
            if (!Stationary(o)) continue;
            const float d = std::hypot(o.x - u.x, o.y - u.y);
            if (d <= kAvoidScanRadius) near.push_back({ d, &o });
        }
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second->id < b.second->id; });
        if (bump) out.push_back({ bump->x, bump->y, radiusFor(*bump) });
        for (const EntityId hid : u.bumpHistory) { // các lính từng chặn đường gần đây: luôn tránh, dù đã ra xa hay đang đi
            if (hid == kNoEntity || hid == u.id || hid == ignore || (bump && hid == bump->id)) continue;
            const Unit* h = g.FindUnit(hid);
            if (h && h->IsAlive() && Stationary(*h)) out.push_back({ h->x, h->y, radiusFor(*h) }); // lính đã đi tiếp thì vị trí cũ chẳng còn đáng tránh
        }
        for (const auto& p : near) {
            if (std::any_of(out.begin(), out.end(), [&](const PathObstacle& ob) { return ob.x == p.second->x && ob.y == p.second->y; })) continue; // đã có (lính vừa chặn đường)
            if (static_cast<int>(out.size()) >= kAvoidMaxObstacles) break;
            out.push_back({ p.second->x, p.second->y, radiusFor(*p.second) });
        }

        if (withSidePhantom && bump) {
            // Hướng đi: về phía mốc đầu tiên của đường cũ, không có thì về phía đích.
            float hx = req.goalX - u.x, hy = req.goalY - u.y;
            if (!u.path.empty()) { hx = u.path.front().x - u.x; hy = u.path.front().y - u.y; }
            const float len = std::hypot(hx, hy);
            if (len > 0.001f) {
                hx /= len; hy /= len;
                // Bên trái của hướng (hx, hy) trên màn hình (y hướng xuống) là (hy, -hx): bên phải là (-hy, hx).
                out.push_back({ bump->x + hy * kAvoidSideOffset, bump->y - hx * kAvoidSideOffset, radiusFor(*bump) });
            }
        }
    }

    // Độ dài đường đi từ (x, y) qua các mốc.
    float PathLength(float x, float y, const std::vector<Waypoint>& pts) {
        float len = 0.0f;
        for (const Waypoint& p : pts) { len += std::hypot(p.x - x, p.y - y); x = p.x; y = p.y; }
        return len;
    }

    // Áp dụng kết quả tìm đường cho lính. Yêu cầu đã được kiểm tra còn hiệu lực.
    // avoidFailed: yêu cầu tránh lính mà không có đường vòng dùng được.
    void ApplyPathResult(GameState& g, Unit& u, const PathRequest& req, PathResult& res, bool avoidFailed) {
        u.pathPending = false;

        // Tìm đường vòng mà không có đường vòng (lối hẹp bị chính lính kia chắn hết, hoặc vòng quá xa): giữ đường cũ, KHÔNG coi là đã tới /
        // không với tới. Lính sẽ chờ rồi tạm xuyên qua (game/Movement.cpp).
        if (avoidFailed) {
            u.squeezeTimer = kAvoidSqueezeTime; // không có đường vòng: lính được lách qua lính chắn đường (game/Movement.cpp)
            return;
        }

        // Bỏ các mốc trùng chỗ đang đứng để lính không bị nháy sang Walk 1 tick rồi quay lại Idle.
        std::vector<Waypoint>& pts = res.points;
        std::size_t skip = 0;
        while (skip < pts.size() && std::hypot(pts[skip].x - u.x, pts[skip].y - u.y) < 1.0f) ++skip;
        pts.erase(pts.begin(), pts.begin() + static_cast<std::ptrdiff_t>(skip));

        switch (req.purpose) {
        case PathPurpose::Move:
        case PathPurpose::Unstick:
            if (!u.hasMoveGoal) return; // lệnh đi đã bị hủy trong lúc chờ (đáng lẽ đã lỗi thời; giữ cho chắc)
            if (pts.empty()) {
                // Không có đường, hoặc chỗ đang đứng đã là điểm gần đích nhất: coi như đã tới nơi.
                u.path.clear();
                u.hasMoveGoal = false;
            }
            else {
                u.path.assign(std::move(pts));
                u.ResetProgressMonitor();
            }
            break;

        case PathPurpose::Chase: {
            const Unit* target = g.FindUnit(u.attackTargetId);
            if (!u.HasTarget() || !target || !target->IsAlive()) return;
            if (u.InAttackRange(*target)) return; // đã tới tầm đánh trong lúc chờ: không cần đi nữa
            if (pts.empty()) {
                // Không có đường tới (hoặc không thể lại gần hơn) -> bỏ lệnh, và nhớ là kẻ này không với tới được
                // để bộ tự chọn mục tiêu không chọn lại ngay rồi xin đường vô ích mỗi 0,25 giây.
                u.unreachableTargetId = u.attackTargetId;
                u.unreachableTimer = kUnreachableMemory;
                u.ClearTarget();
            }
            else {
                u.path.assign(std::move(pts));
                u.ResetProgressMonitor();
            }
            break;
        }
        }
    }
}

void RequestPath(GameState& g, Unit& u, float goalX, float goalY, PathPurpose purpose) {
    ++u.pathTicket; // yêu cầu cũ (nếu còn trong hàng đợi) trở thành lỗi thời
    u.pathPending = true;
    g.pathQueue.push_back({ u.id, goalX, goalY, u.pathTicket, purpose, u.avoidTimer > 0.0f });
}

void OrderMoveTo(GameState& g, Unit& u, float goalX, float goalY) {
    u.StartMoveOrder(goalX, goalY);
    RequestPath(g, u, goalX, goalY, PathPurpose::Move);
}

void OrderAttackMoveTo(GameState& g, Unit& u, float goalX, float goalY) {
    OrderMoveTo(g, u, goalX, goalY); // hủy lệnh cũ (kể cả chế độ cũ), ghi nhớ đích, xếp yêu cầu tìm đường
    u.EnterAttackMove(goalX, goalY);
}

void ProcessPathRequests(GameState& g) {
    int served = 0;
    int nodes = 0;
    while (!g.pathQueue.empty()) {
        // Hết ngân sách thì để tick sau; nhưng luôn phục vụ được ít nhất 1 yêu cầu mỗi tick để hàng đợi không bao giờ đứng yên.
        if (served > 0 && (served >= kMaxPathRequestsPerTick || nodes >= kPathNodeBudgetPerTick)) break;

        const PathRequest req = g.pathQueue.front();
        g.pathQueue.pop_front();

        Unit* u = g.FindUnit(req.unit);
        if (!u || !u->IsAlive() || !u->pathPending || u->pathTicket != req.ticket) continue; // lỗi thời: bỏ, không tốn ngân sách

        // Đường được tính từ chỗ lính đứng LÚC NÀY, không phải lúc xếp hàng.
        PathResult res;
        bool avoidFailed = false;
        if (req.avoidUnits) {
            std::vector<PathObstacle> obstacles;
            CollectObstacles(g, *u, req, true, obstacles);
            res = Pathfinder::Find(g.map, u->x, u->y, req.goalX, req.goalY, obstacles);
            nodes += std::max(1, res.expanded);
            if (res.partial || res.points.empty()) { // bên phải không có đường: thử cả hai bên
                CollectObstacles(g, *u, req, false, obstacles);
                res = Pathfinder::Find(g.map, u->x, u->y, req.goalX, req.goalY, obstacles);
            }
            if (res.points.empty()) {
                avoidFailed = true;
            }
            else if (res.partial) {
                // Đích bị vây kín. Đang đuổi theo mục tiêu thì chấp nhận đi tới điểm gần đích nhất nếu thật sự gần hơn chỗ đang đứng (tới nơi rồi lại
                // xin đường tiếp). Lệnh đi thì KHÔNG: đi hết đường vòng "một phần" sẽ kết thúc lệnh đi giữa chừng, thà giữ đường cũ mà chờ.
                const Waypoint& end = res.points.back();
                if (req.purpose != PathPurpose::Chase ||
                    std::hypot(end.x - req.goalX, end.y - req.goalY) > std::hypot(u->x - req.goalX, u->y - req.goalY) - kAvoidPartialGain) avoidFailed = true;
            }
            else {
                // Đường vòng quá dài so với đường thẳng thì bỏ (coi như không có đường vòng): xem kAvoidDetourRatio.
                const PathResult plain = Pathfinder::Find(g.map, u->x, u->y, req.goalX, req.goalY);
                nodes += std::max(1, plain.expanded);
                if (!plain.points.empty() &&
                    PathLength(u->x, u->y, res.points) > PathLength(u->x, u->y, plain.points) * kAvoidDetourRatio + kAvoidDetourSlack) {
                    avoidFailed = true;
                }
            }
        }
        else {
            res = Pathfinder::Find(g.map, u->x, u->y, req.goalX, req.goalY);
        }
        nodes += std::max(1, res.expanded);
        ++served;
        ApplyPathResult(g, *u, req, res, avoidFailed);
    }
}
