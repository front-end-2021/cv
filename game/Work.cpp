#include "game/Work.h"
#include <algorithm>
#include <cmath>
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/PathService.h"

namespace {
    bool IsMoving(const Unit& u) { return u.hasMoveGoal || !u.path.empty() || u.pathPending; }

    // Dừng mọi di chuyển (giữ nguyên việc đang làm).
    void StopMoving(Unit& u) {
        u.path.clear();
        u.hasMoveGoal = false;
        u.unstickCount = 0;
        u.CancelPathRequest();
    }

    // Thợ đã đủ gần: hit box của thợ (neo sát chân) cách mép hình chữ nhật của công trình/mỏ/cây không quá tầm với.
    bool WithinReach(const Unit& u, const Footprint& fp) {
        return u.HitGapToRect(fp.left, fp.top, fp.right, fp.bottom) <= WorkReach(u);
    }

    // Đổi chặng (đang đi mỏ -> đi kho, đổi mỏ, đổi kho...): bỏ chuyến đi dở và quên các lần thất bại của chặng cũ.
    void SwitchLeg(Unit& u) {
        StopMoving(u);
        u.job.moveIssued = false;
        u.job.failures = 0;
        u.job.retryTimer = 0.0f;
    }

    // Đưa thợ tới chỗ làm việc cạnh `fp`. true: đã tới nơi (thợ đứng yên, việc có thể làm tiếp).
    // Có thể bỏ việc (kind = None) nếu thất bại quá nhiều: người gọi phải kiểm tra lại u.job.kind.
    bool GoTo(GameState& g, Unit& u, const Footprint& fp, float dt) {
        WorkJob& j = u.job;
        if (WithinReach(u, fp)) {
            if (IsMoving(u)) StopMoving(u);
            j.moveIssued = false;
            j.failures = 0;
            j.softFailures = 0;
            j.blockedByUnits = false;
            j.retryTimer = 0.0f;
            return true;
        }
        if (IsMoving(u)) return false; // đang trên đường

        // Đứng yên mà chưa tới nơi. Nếu vừa đi xong một chuyến thì chuyến đó thất bại (không có đường, bị chặn...).
        if (j.moveIssued) {
            j.moveIssued = false;
            if (j.blockedByUnits) {
                // Bị lính khác chắn chỗ làm việc (đông người quanh mỏ / kho): không phải đường hỏng, chỉ cần chờ rồi thử điểm tiếp cận khác
                // (FindApproachPoint tránh ô đang đông). Chờ mãi mà vẫn không được mới tính là thất bại.
                j.blockedByUnits = false;
                if (++j.softFailures >= kJobMaxSoftFailures) { ++j.failures; j.softFailures = 0; }
            }
            else {
                ++j.failures;
            }
            j.retryTimer = kJobRetryDelay;
        }
        if (j.failures >= kJobMaxFailures) {
            u.CancelJob();
            return false;
        }
        if (j.retryTimer > 0.0f) {
            j.retryTimer -= dt;
            return false;
        }
        Waypoint p;
        if (!FindApproachPoint(g, u, fp, p)) {
            ++j.failures;
            j.retryTimer = kJobRetryDelay;
            return false;
        }
        OrderMoveTo(g, u, p.x, p.y);
        j.moveIssued = true;
        return false;
    }

    // Chuẩn bị nhận việc mới: bỏ việc cũ, bỏ lệnh đi / đánh đang có, dừng lại (kể cả đòn đang ra).
    void HaltForNewJob(Unit& u) {
        u.OrderMove({});
        u.CancelJob();
    }

    bool IsUsableDepot(const Building* d, Team team) {
        return d && d->complete && d->dropoff && d->team == team;
    }

    void UpdateGather(GameState& g, Unit& u, float dt) {
        WorkJob& j = u.job;

        // 1. Đang đi đào: mỏ/cây cạn hoặc biến mất thì tìm nguồn CÙNG LOẠI khác; đầy tay (hoặc hết nguồn mà còn hàng, hoặc đang mang hàng loại khác) thì chuyển sang đi nộp.
        if (!j.returning) {
            ResourceNode* mine = g.FindResource(j.target);
            if (mine && mine->Depleted()) mine = nullptr;
            if (mine) j.resource = mine->kind;   // nhớ loại đang đào: nguồn này cạn xong còn biết tìm tiếp đúng loại
            if (!mine) {
                mine = FindNearestResource(g, u.x, u.y, kAutoMineRadius, j.resource);
                if (mine) {
                    j.target = mine->id;
                    SwitchLeg(u);
                }
            }
            const bool wrongCargo = mine && u.carrying > 0 && u.carryKind != mine->kind; // ví dụ đang mang vàng mà được giao đi chặt cây
            if (u.carrying >= u.carryCapacity || (!mine && u.carrying > 0) || wrongCargo) {
                j.depot = kNoEntity;
                if (wrongCargo) {               // đi làm việc khác
                    j.returning = false;        // làm việc khác thì không cần trả
                    u.carrying = 0;             // tài nguyên cũ đang mang sẽ mất hết
                } else { j.returning = true; }
                SwitchLeg(u);
            }
            else if (!mine) {
                u.CancelJob(); // không còn mỏ nào để đào và tay không
                return;
            }
        }

        // 2. Đi nộp hàng.
        if (j.returning) {
            Building* depot = g.FindBuilding(j.depot);
            if (!IsUsableDepot(depot, u.team)) {
                depot = FindNearestDepot(g, u.team, u.x, u.y);
                const EntityId id = depot ? depot->id : kNoEntity;
                if (id != j.depot) { j.depot = id; SwitchLeg(u); }
            }
            if (!depot) return; // chưa có kho nào: đứng chờ, giữ hàng (có kho mới thì tự đi tiếp)
            if (GoTo(g, u, depot->fp, dt)) {
                g.Stock(u.team, u.carryKind) += u.carrying; // hàng vào kho của phe, đúng loại (vàng / gỗ / thức ăn)
                u.carrying = 0;
                j.returning = false;
                SwitchLeg(u);
            }
            return;
        }

        // 3. Đào.
        ResourceNode* mine = g.FindResource(j.target);
        if (!mine) return;
        if (GoTo(g, u, mine->fp, dt)) {
            u.gatherAccum += GatherRate(mine->kind) * static_cast<float>(u.BuildSpeed) / 100.0f * dt;
            const int want = static_cast<int>(u.gatherAccum);
            if (want > 0) {
                const int got = std::min({ want, u.carryCapacity - u.carrying, mine->amount });
                if (got > 0) u.carryKind = mine->kind; // tay đang không hoặc đang mang đúng loại này (loại khác đã bị bắt nộp ở bước 1)
                u.carrying += got;
                mine->amount -= got;
                // Phần lẻ chỉ giữ lại khi lấy đủ phần được phép; đầy tay hoặc cạn mỏ thì bỏ phần dư.
                u.gatherAccum = (got == want) ? u.gatherAccum - static_cast<float>(want) : 0.0f;
            }
        }
    }

    void UpdateBuild(GameState& g, Unit& u, float dt) {
        Building* b = g.FindBuilding(u.job.target);
        if (!b || b->team != u.team || b->complete) { // xong rồi, bị hủy rồi, hoặc không phải của mình
            u.CancelJob();
            return;
        }
        if (GoTo(g, u, b->fp, dt)) {
            if (ApplyConstructionWork(*b, u, dt)) {
                SDL_Log("Cong trinh %s da xay xong.", b->label.c_str());
            }
        }
    }
}

float WorkReach(const Unit& u) {
    return std::max(0.0f, u.squareSize - u.hitSize) + kWorkReachSlack;
}

bool OrderGather(Unit& u, EntityId mineId) {
    if (!u.IsWorker()) return false;
    HaltForNewJob(u);
    u.job.kind = JobKind::Gather;
    u.job.target = mineId;
    return true;
}

bool OrderBuild(Unit& u, EntityId buildingId) {
    if (!u.IsWorker()) return false;
    HaltForNewJob(u);
    u.job.kind = JobKind::Build;
    u.job.target = buildingId;
    return true;
}

bool OrderReturnCargo(Unit& u, EntityId depotId) {
    if (!u.IsWorker()) return false;
    const EntityId lastMine = (u.job.kind == JobKind::Gather) ? u.job.target : kNoEntity;
    // Sau khi nộp, thợ tìm tiếp nguồn cùng loại với thứ đang mang (không mang gì thì giữ loại đang đào).
    const ResourceKind lastKind = u.carrying > 0 ? u.carryKind : (u.job.kind == JobKind::Gather ? u.job.resource : ResourceKind::Gold);
    HaltForNewJob(u);
    u.job.kind = JobKind::Gather;
    u.job.target = lastMine;
    u.job.resource = lastKind;
    u.job.depot = depotId;
    u.job.returning = true;
    return true;
}

void UpdateWorkerJob(GameState& g, Unit& u, float dt) {
    if (u.job.kind == JobKind::None) return;
    if (!u.IsAlive() || u.state == UnitState::Dead) { u.CancelJob(); return; }
    if (!u.IsWorker()) { u.CancelJob(); return; }
    if (u.state == UnitState::Attack) return; // đang ra đòn (người chơi ra lệnh đánh sẽ hủy việc; phòng hờ)

    switch (u.job.kind) {
    case JobKind::Gather: UpdateGather(g, u, dt); break;
    case JobKind::Build:  UpdateBuild(g, u, dt); break;
    case JobKind::None:   break;
    }
}

bool FindApproachPoint(const GameState& g, const Unit& u, const Footprint& fp, Waypoint& out) {
    const float ts = g.map.tileSize;
    float best = 1e30f;
    bool found = false;
    // (sx, sy): hướng từ ô kề về phía hình chữ nhật (-1, 0 hoặc 1 mỗi trục). Điểm đứng được xích thêm kApproachNudge về phía đó để thợ
    // đứng sát cây / mỏ (hit box neo sát chân nên đứng sát mới "chạm" được); nếu chỗ xích vào không đứng được thì dùng tâm ô.
    auto consider = [&](int r, int c, float sx, float sy) {
        if (!g.map.IsWalkableTile(r, c)) return;
        const Waypoint p = { (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
        // Mỗi lính khác (còn sống, không phải thợ này) đang đứng quanh ô, HOẶC đang đi tới đúng ô đó (lính không đẩy nhau: hai thợ cùng nhắm một
        // ô thì một người đứng chờ), cộng thêm "phí chen chúc".
        float crowd = 0.0f;
        for (const auto& o : g.units) {
            if (o.id == u.id || !o.IsAlive()) continue;
            if (std::hypot(o.x - p.x, o.y - p.y) < ts * 0.5f || (o.hasMoveGoal && std::hypot(o.moveGoal.x - p.x, o.moveGoal.y - p.y) < ts * 0.5f)) crowd += 1.0f;
        }
        // Lính không còn đẩy nhau nên một điểm đã có thợ đứng thì thợ khác không đứng được: phạt nặng (hơn cả đi vòng sang cạnh khác của mỏ/kho).
        const float score = std::hypot(p.x - u.x, p.y - u.y) + crowd * ts * 2.0f;
        if (score < best) {
            best = score;
            out = p;
            found = true;
            const Waypoint q = { p.x + sx * kApproachNudge, p.y + sy * kApproachNudge };
            if (g.map.CanBoxStandAt(q.x, q.y, kPathClearance)) out = q;
        }
    };
    for (int c = fp.col; c < fp.col + fp.w; ++c) { consider(fp.row - 1, c, 0.0f, 1.0f); consider(fp.row + fp.h, c, 0.0f, -1.0f); }
    for (int r = fp.row; r < fp.row + fp.h; ++r) { consider(r, fp.col - 1, 1.0f, 0.0f); consider(r, fp.col + fp.w, -1.0f, 0.0f); }
    return found;
}

Building* FindNearestDepot(GameState& g, Team team, float x, float y) {
    Building* best = nullptr;
    float bestDist = 1e30f;
    for (auto& b : g.buildings) {
        if (!IsUsableDepot(&b, team)) continue;
        const float d = b.fp.DistanceToPoint(x, y);
        if (d < bestDist) { bestDist = d; best = &b; }
    }
    return best;
}

ResourceNode* FindNearestMine(GameState& g, float x, float y, float radius) {
    return FindNearestResource(g, x, y, radius, ResourceKind::Gold);
}

ResourceNode* FindNearestResource(GameState& g, float x, float y, float radius, ResourceKind kind) {
    ResourceNode* best = nullptr;
    float bestDist = radius;
    for (auto& n : g.resources) {
        if (n.Depleted() || n.kind != kind) continue;
        const float d = n.fp.DistanceToPoint(x, y);
        if (d <= bestDist) { bestDist = d; best = &n; }
    }
    return best;
}
