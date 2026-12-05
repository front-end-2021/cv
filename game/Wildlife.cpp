#include "game/Wildlife.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/PathService.h"
#include "game/Work.h"

bool IsPrey(const Unit& hunter, const Unit& o) {
    if (hunter.id == o.id) return false;
    if (hunter.IsAnimal() && hunter.temper == Temper::Normal && o.IsAnimal() && o.temper == Temper::Flee) return true; // sư tử săn nai
    if (o.team == hunter.team) return false;
    return !o.IsPassiveAnimal(); // thú hiền: không ai tự gây sự
}

bool FleeFrom(GameState& g, Unit& u, const Unit& threat) {
    float ax = u.x - threat.x, ay = u.y - threat.y;
    float len = std::hypot(ax, ay);
    if (len < 0.001f) { ax = 0.0f; ay = 1.0f; len = 1.0f; }
    ax /= len; ay /= len;
    static const float kAngles[] = { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.6f, -1.6f };
    const float half = u.squareSize * 0.5f;
    for (float dist : { kFleeDistance, kFleeDistance * 0.5f }) {
        for (float a : kAngles) {
            const float c = std::cos(a), s = std::sin(a);
            const float nx = std::clamp(u.x + (ax * c - ay * s) * dist, half, g.map.WorldW() - half);
            const float ny = std::clamp(u.y + (ax * s + ay * c) * dist, half, g.map.WorldH() - half);
            if (std::hypot(nx - u.x, ny - u.y) < dist * 0.5f) continue;   // bị mép bản đồ chặn gần hết
            if (!g.map.CanBoxStandAt(nx, ny, u.squareSize)) continue;
            OrderMoveTo(g, u, nx, ny);
            u.hasHome = true;
            u.home = { nx, ny };
            return true;
        }
    }
    return false;
}

bool CanHoldCarcass(const GameState& g, int row, int col) {
    if (!g.map.IsWalkableTile(row, col)) return false; // ngoài map, nước / đá, hoặc đã có công trình / mỏ / cây / xác khác

    // Không lính còn sống nào đè lên ô (ô vẽ chạm vào ô: va chạm với tường / công trình luôn dùng ô vẽ, không phải hit box).
    const float ts = g.map.tileSize;
    const float cx = (static_cast<float>(col) + 0.5f) * ts, cy = (static_cast<float>(row) + 0.5f) * ts;
    for (const auto& u : g.units) {
        if (!u.IsAlive()) continue;
        const float reach = ts * 0.5f + u.squareSize * 0.5f;
        if (std::abs(u.x - cx) < reach && std::abs(u.y - cy) < reach) return false;
    }

    // Các ô đi được trong vòng 8 ô quanh nó phải còn nối với nhau KHI ĐI VÒNG QUANH (chỉ qua các ô của vòng, theo 4 hướng).
    // Nếu chặn ô giữa mà vòng bị tách làm hai cụm thì ô giữa là lối đi duy nhất giữa hai bên (ít nhất trong vùng lân cận): không đặt.
    static const int kRingR[8] = { -1, -1, -1, 0, 1, 1, 1, 0 };   // đi vòng theo chiều kim đồng hồ từ góc trên-trái
    static const int kRingC[8] = { -1, 0, 1, 1, 1, 0, -1, -1 };
    bool walk[8];
    int walkable = 0;
    for (int i = 0; i < 8; ++i) { walk[i] = g.map.IsWalkableTile(row + kRingR[i], col + kRingC[i]); walkable += walk[i]; }
    if (walkable == 0) return true;
    // Hai ô liền nhau trên vòng nối được nếu cả hai đi được và chung cạnh (ô cạnh - ô góc luôn chung cạnh; hai ô cạnh liền nhau trên vòng
    // thì không có, vì giữa chúng luôn là một ô góc). Đếm số cụm liên tiếp trên vòng.
    int groups = 0;
    for (int i = 0; i < 8; ++i) {
        if (walk[i] && !walk[(i + 7) % 8]) ++groups;
    }
    if (groups == 0) groups = 1; // cả vòng đều đi được
    // Ô góc chỉ nối được với hai ô cạnh kề nó; một ô góc đứng riêng (hai ô cạnh bên đều bị chặn) chỉ đi chéo qua ô giữa được:
    // vẫn tính là một cụm riêng ở trên, nên chặn ô giữa sẽ cô lập nó -> không đặt.
    return groups <= 1;
}

int SpawnCarcasses(GameState& g) {
    int spawned = 0;
    for (size_t i = 0; i < g.units.size(); ++i) {
        Unit& u = g.units[i];
        if (u.foodYield <= 0 || u.IsAlive() || u.carcassSpawned) continue;
        u.carcassSpawned = true;
        if (u.killedByMilitary) { // quân giết: xác thối luôn, không còn gì để lấy
            SDL_Log("Thu bi quan linh giet, xac thoi luon (mat %d thuc an).", u.foodYield);
            continue;
        }
        const int r0 = static_cast<int>(std::floor(u.y / g.map.tileSize));
        const int c0 = static_cast<int>(std::floor(u.x / g.map.tileSize));
        int bestR = -1, bestC = -1;
        float best = 1e30f;
        for (int r = r0 - kCarcassSearchRadius; r <= r0 + kCarcassSearchRadius; ++r) {
            for (int c = c0 - kCarcassSearchRadius; c <= c0 + kCarcassSearchRadius; ++c) {
                if (!CanHoldCarcass(g, r, c)) continue;
                const float d = std::hypot((static_cast<float>(c) + 0.5f) * g.map.tileSize - u.x, (static_cast<float>(r) + 0.5f) * g.map.tileSize - u.y);
                if (d < best) { best = d; bestR = r; bestC = c; }
            }
        }
        if (bestR < 0) {
            SDL_Log("Khong co cho dat xac thu, mat %d thuc an.", u.foodYield);
            continue;
        }
        const EntityId carcassId = g.AddCarcass(bestR, bestC, u.foodYield, u.foodDecay).id;
        ++spawned;
        // Thợ kết liễu con thú (đang rảnh) thì đi lấy thịt luôn.
        Unit* killer = g.FindUnit(u.killerId);
        if (killer && killer->IsAlive() && killer->IsWorker() && killer->job.kind == JobKind::None) OrderGather(*killer, carcassId);
    }
    return spawned;
}

void UpdateCarcassDecay(GameState& g, float dt) {
    for (auto& n : g.resources) {
        if (!n.carcass || n.decayPerSec <= 0.0f || n.amount <= 0) continue;
        n.decayAccum += n.decayPerSec * dt;
        const int lose = static_cast<int>(n.decayAccum);
        if (lose <= 0) continue;
        n.decayAccum -= static_cast<float>(lose);
        n.amount = std::max(0, n.amount - lose);
    }
}