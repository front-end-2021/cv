#include "Unit.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

Unit::Unit(float x, float y, float sz) : Entity(x, y, sz) {}

namespace {
    // Hình vẽ tạm (xem Unit::Render) chỉ là các nét vẽ cố định, nên phải theo được clip có số khung / khung trúng đòn
    // khác mặc định (khai báo trong Data/units.txt). Với clip mặc định kết quả giống hệt bảng tư thế cũ.

    // Độ lao tới (pixel) của thân ở khung `frame` của đòn đánh: lùi lấy đà -> lao tới ĐÚNG khung trúng đòn -> thu về.
    float LungeOffset(int frame, const AnimClip& clip) {
        static const float kWindUp[3] = { -3.0f, -5.0f, 0.0f };
        const int hit = clip.hitFrame >= 0 ? clip.hitFrame : clip.frameCount; // không có khung trúng đòn: chỉ lấy đà
        if (frame > hit) return 4.0f;
        if (frame == hit) return 10.0f;
        return kWindUp[frame * 3 / hit]; // frame < hit nên hit >= 1 và chỉ số nằm trong 0..2
    }

    // Độ dài vệt chém (0 = chưa hiện): bắt đầu ở khung ngay trước khung trúng đòn, dài nhất đúng khung trúng đòn.
    float SlashLength(int frame, const AnimClip& clip) {
        if (clip.hitFrame < 0) return 0.0f;
        if (frame == clip.hitFrame - 1) return 14.0f;
        if (frame == clip.hitFrame) return 26.0f;
        if (frame > clip.hitFrame) return 18.0f;
        return 0.0f;
    }

    // Đánh xa: không lao tới mà đứng giương cung, giật lùi nhẹ đúng khung bắn rồi thu về.
    float RecoilOffset(int frame, const AnimClip& clip) {
        if (clip.hitFrame < 0 || frame < clip.hitFrame) return 0.0f;
        return frame == clip.hitFrame ? -4.0f : -2.0f;
    }
}

// ---------------------------------------------------------------------------
// Loại đơn vị và lệnh
// ---------------------------------------------------------------------------
void Unit::ApplyType(const UnitType& type, int typeIndex) {
    typeId = typeIndex;
    HpMax = type.hpMax;
    HpValue = type.hpMax;
    Armor = type.armor;
    Shield = type.shield;
    Damage = type.damage;
    Cooldown = type.cooldown;
    Range = type.range;
    MoveSpeed = type.moveSpeed;
    AggroRange = type.aggroRange;
    Vision = type.vision;
    hitSize = std::min(type.hitSize, squareSize); // hit box không bao giờ lớn hơn ô vẽ
    Cost = type.cost;
    Supply = type.supply;
    BuildSpeed = type.buildSpeed;
    carryCapacity = type.carry;
    projectileSpeed = type.projectileSpeed;
    foodYield = type.food;
    foodDecay = type.foodDecay;
    temper = type.temper;
    hasBodyColor = type.hasColor;
    bodyR = type.colorR; bodyG = type.colorG; bodyB = type.colorB;
    clips = type.clips;
}

void Unit::ClearTarget() {
    attackTargetId = kNoEntity;
    autoTarget = false;
    calledToHelp = false;
    kiting = false;
    path.clear();
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
}

void Unit::OrderStop() {
    CancelJob();
    ClearTarget();
    ResetCombatMode();
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}

void Unit::OrderHold() {
    CancelJob();
    path.clear();
    kiting = false;
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
    combatMode = CombatMode::Hold;
    attackMoveEngaged = false;
    // Đang đánh dở ai thì cứ đánh nốt nếu nó còn trong tầm; nếu nó đã ra khỏi tầm thì bộ tự chọn mục tiêu bỏ nó
    // (chỉ mục tiêu "tự chọn" mới bị bỏ, nên đổi thành tự chọn).
    if (HasTarget()) autoTarget = true;
}

void Unit::EnterAttackMove(float goalX, float goalY) {
    combatMode = CombatMode::AttackMove;
    attackMoveGoal = { goalX, goalY };
    attackMoveEngaged = false;
}

void Unit::OrderMove(std::vector<Waypoint> newPath) {
    ClearTarget();
    ResetCombatMode();
    if (!newPath.empty()) {
        hasMoveGoal = true;
        moveGoal = newPath.back();
    }
    path.assign(std::move(newPath));
    ResetProgressMonitor();
    // Lệnh đi bỏ ngang đòn đánh đang diễn ra.
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}

void Unit::StartMoveOrder(float goalX, float goalY) {
    ClearTarget();
    ResetCombatMode();
    hasMoveGoal = true;
    moveGoal = { goalX, goalY };
    ResetProgressMonitor();
    avoidTimer = 0.0f; // lệnh mới của người chơi: đường đầu tiên không tránh lính nào, chạm nhau rồi mới tìm đường vòng
    ClearBumpMemory();
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}

void Unit::OrderAttack(EntityId target, bool automatic) {
    if (!automatic) ResetCombatMode(); // lệnh đánh của người chơi thay cho Hold / AttackMove (đánh tự chọn thì giữ nguyên chế độ)
    attackTargetId = target;
    autoTarget = automatic;
    path.clear();
    kiting = false;      // đường đi sẽ được xin khi cần (xem UpdateUnit trong game/Simulation.cpp)
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
    repathTimer = 0.0f;
    // Không cắt ngang đòn đang đánh: nếu đang Attack thì cứ đánh nốt.
}

bool Unit::IsGone() const { return state == UnitState::Dead && anim.Finished(clips[UnitState::Dead]); }

bool Unit::InAttackRange(const Entity& t) const {
    // Đo bằng HIT BOX (nhỏ hơn ô vẽ, neo sát chân), không phải ô vẽ: xem Entity::HitGapTo.
    return HitGapTo(t) <= Range;
}

// ---------------------------------------------------------------------------
// State machine
//   Idle  --(có đường đi)-----------------------------> Walk
//   Walk  --(hết đường đi)----------------------------> Idle
//   Idle/Walk --(mục tiêu trong tầm && hết cooldown)--> Attack
//   Attack --(animation chạy xong)--------------------> Idle hoặc Walk
//   bất kỳ --(HP về 0)--------------------------------> Dead (không quay lại)
//
// Attack không bị ngắt giữa chừng (trừ khi có lệnh đi mới: xem OrderMove).
// ---------------------------------------------------------------------------
void Unit::EnterState(UnitState s) {
    state = s;
    anim.Restart();
}

bool Unit::UpdateState(float dt, const Entity* target, bool targetInRange) {
    // 0. Hết máu -> chết. Từ đây không còn lệnh, không còn được chọn, chỉ chạy animation chết.
    if (state != UnitState::Dead && !IsAlive()) {
        path.clear();
        kiting = false;
        hasMoveGoal = false;
        CancelPathRequest();
        attackTargetId = kNoEntity;
        autoTarget = false;
        lastAttackerId = kNoEntity;
        selected = false;
        ResetCombatMode();
        EnterState(UnitState::Dead);
    }
    if (state == UnitState::Dead) {
        anim.Update(dt, clips[UnitState::Dead]);
        return false;
    }

    cooldownLeft = std::max(0.0f, cooldownLeft - dt);

    const bool hasTarget = target && target->IsAlive();

    // 1. Đang đánh mà animation đã xong -> trả về Idle/Walk.
    if (state == UnitState::Attack && anim.Finished(clips[UnitState::Attack])) {
        EnterState(path.empty() ? UnitState::Idle : UnitState::Walk);
    }

    // 2. Không đang đánh -> chọn trạng thái theo tình huống.
    if (state != UnitState::Attack) {
        if (hasTarget && targetInRange) {
            // Dù chưa đánh được (còn cooldown) vẫn quay mặt về phía mục tiêu.
            facing = FacingFromVector(target->x - x, target->y - y);
        }

        if (hasTarget && targetInRange && cooldownLeft <= 0.0f) {
            EnterState(UnitState::Attack);
            cooldownLeft = Cooldown;
            hitDone = false;
        }
        else if (!path.empty()) {
            if (state != UnitState::Walk) EnterState(UnitState::Walk);
            const float dx = path.front().x - x;
            const float dy = path.front().y - y;
            if (dx * dx + dy * dy > 0.01f) facing = FacingFromVector(dx, dy);
        }
        else if (state != UnitState::Idle) {
            EnterState(UnitState::Idle); // facing giữ nguyên hướng cuối cùng
        }
    }

    // 3. Chạy animation của trạng thái hiện tại.
    const AnimClip& clip = clips[state];
    anim.Update(dt, clip);

    // 4. Khung trúng đòn: báo cho bên ngoài biết để gây sát thương (đúng 1 lần mỗi đòn).
    if (state == UnitState::Attack && !hitDone && clip.hitFrame >= 0 && anim.frame >= clip.hitFrame) {
        hitDone = true;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Hình vẽ tạm (chưa có sprite). Khi có sprite sheet, chỉ cần thay thân hàm này:
//   src = { anim.frame * frameW, row(state, facing) * frameH, frameW, frameH }
//   rồi SDL_RenderTexture(r, sheet, &src, &dst)  (neo ở chân nhân vật).
// ---------------------------------------------------------------------------
void Unit::Render(SDL_Renderer* r, float camX, float camY, float alpha, bool debug, const Entity* attackTarget) const {
    if (IsGone()) return; // đã chết xong: không còn gì để vẽ

    const float half = squareSize * 0.5f;
    // Vị trí đã nội suy giữa tick trước và tick hiện tại -> chuyển động mượt dù logic chỉ chạy 30 Hz.
    const float rx = RenderX(alpha);
    const float ry = RenderY(alpha);
    // Hộp gốc, đứng yên: dùng cho bóng, viền chọn, thanh máu.
    const SDL_FRect baseRect = {
            rx - half - camX,
            ry - half - camY,
            squareSize, squareSize };

    // Màu thân theo phe (chỗ DUY NHẤT hai phe khác nhau khi vẽ); loại có màu riêng (thú hoang) thì dùng màu đó.
    const bool isEnemy = (team == Team::Enemy);
    const Uint8 teamR = hasBodyColor ? bodyR : (isEnemy ? 205 : 230);
    const Uint8 teamG = hasBodyColor ? bodyG : (isEnemy ? 60 : 200);
    const Uint8 teamB = hasBodyColor ? bodyB : 60;

    float fx = 0.0f, fy = 1.0f;
    FacingVector(facing, fx, fy);
    const AnimClip& clip = clips[state];
    const int frame = anim.frame;

    // ---- Đang chết: thân xẹp xuống và mờ dần theo từng khung hình ----
    if (state == UnitState::Dead) {
        const float t = static_cast<float>(frame) / static_cast<float>(clip.frameCount); // 0..0.75
        SDL_FRect corpse = baseRect;
        corpse.h = baseRect.h * (1.0f - 0.7f * t);
        corpse.y = baseRect.y + baseRect.h - corpse.h;      // neo ở chân
        corpse.w = baseRect.w * (1.0f + 0.3f * t);
        corpse.x = baseRect.x - (corpse.w - baseRect.w) * 0.5f;
        SDL_SetRenderDrawColor(r, teamR, teamG, teamB, static_cast<Uint8>(255.0f * (1.0f - t)));
        SDL_RenderFillRect(r, &corpse);
        return;
    }

    // Bóng dưới chân (không nhún theo thân nên dễ thấy chuyển động).
    SDL_FRect shadow = { baseRect.x + 4.0f, baseRect.y + baseRect.h - 6.0f, baseRect.w - 8.0f, 8.0f };
    SDL_SetRenderDrawColor(r, 0, 0, 0, 80);
    SDL_RenderFillRect(r, &shadow);

    // ---- Thân: mỗi trạng thái một kiểu chuyển động ----
    SDL_FRect body = baseRect;
    switch (state) {
    case UnitState::Idle: {
        // "Thở": thân cao lên 0-2px, chân giữ nguyên.
        static const float kBreath[4] = { 0.0f, 1.0f, 2.0f, 1.0f };
        const float b = kBreath[std::clamp(frame * 4 / std::max(clip.frameCount, 1), 0, 3)]; // dàn đều 4 tư thế lên toàn clip
        body.y -= b;
        body.h += b;
        break;
    }
    case UnitState::Walk: {
        // Nhún theo bước chân: 2 bước mỗi vòng lặp.
        const float t = (static_cast<float>(frame) + 0.5f) / static_cast<float>(clip.frameCount);
        body.y -= 5.0f * std::abs(std::sin(t * 6.2831853f));
        break;
    }
    case UnitState::Attack: {
        // Đánh gần: lùi lại lấy đà -> lao tới ở khung trúng đòn -> thu về. Đánh xa: giật lùi nhẹ khi bắn.
        const float l = IsRanged() ? RecoilOffset(frame, clip) : LungeOffset(frame, clip);
        body.x += fx * l;
        body.y += fy * l;
        break;
    }
    default: break;
    }

    // ---- Màu thân ----
    if (hurtTimer > 0.0f) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255); // vừa trúng đòn: nháy trắng
    }
    else if (state == UnitState::Attack && frame == clip.hitFrame) {
        SDL_SetRenderDrawColor(r, 255, 250, 210, 255); // nháy sáng đúng khung trúng đòn
    }
    else {
        SDL_SetRenderDrawColor(r, teamR, teamG, teamB, 255);
    }
    SDL_RenderFillRect(r, &body);
    if (IsAnimal()) { // thú hoang: viền sẫm để không lẫn với lính
        SDL_SetRenderDrawColor(r, 45, 30, 20, 255);
        SDL_RenderRect(r, &body);
    }

    // ---- "Mắt" chỉ hướng nhìn ----
    const float cx = body.x + body.w * 0.5f;
    const float cy = body.y + body.h * 0.5f;
    SDL_FRect eye = {
            cx + fx * (half - 8.0f) - 5.0f,
            cy + fy * (half - 8.0f) - 5.0f,
            10.0f, 10.0f };
    SDL_SetRenderDrawColor(r, 40, 40, 40, 255);
    SDL_RenderFillRect(r, &eye);

    // ---- Cây cung (chỉ đơn vị đánh xa): thanh gỗ vuông góc với hướng nhìn ở mép trước, để nhận ra giữa đám đông.
    //      Lúc giương cung (khung trước khung bắn) có thêm mũi tên đặt trên dây. ----
    if (IsRanged()) {
        const float px = -fy, py = fx;
        const float bx = cx + fx * (half + 3.0f);
        const float by = cy + fy * (half + 3.0f);
        SDL_SetRenderDrawColor(r, 110, 70, 30, 255);
        for (int k = 0; k <= 1; ++k) {
            const float o = static_cast<float>(k);
            SDL_RenderLine(r, bx - px * 13.0f + fx * o, by - py * 13.0f + fy * o, bx + px * 13.0f + fx * o, by + py * 13.0f + fy * o);
        }
        if (state == UnitState::Attack && clip.hitFrame >= 0 && frame < clip.hitFrame) {
            SDL_SetRenderDrawColor(r, 240, 235, 220, 255);
            SDL_RenderLine(r, cx, cy, bx + fx * 8.0f, by + fy * 8.0f);
        }
    }

    // ---- Vệt chém (từ khung ngay trước khung trúng đòn; đơn vị đánh xa không có) ----
    const float len = (state == UnitState::Attack && !IsRanged()) ? SlashLength(frame, clip) : 0.0f;
    if (len > 0.0f) {
        const float px = -fy, py = fx; // vuông góc với hướng nhìn
        const float sx = cx + fx * (half + 2.0f);
        const float sy = cy + fy * (half + 2.0f);
        if (frame == clip.hitFrame) SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        else                        SDL_SetRenderDrawColor(r, 255, 180, 60, 230);
        for (int k = -1; k <= 1; ++k) {
            const float ox = px * static_cast<float>(k) * 1.5f;
            const float oy = py * static_cast<float>(k) * 1.5f;
            SDL_RenderLine(r, sx + ox, sy + oy, sx + fx * len + ox, sy + fy * len + oy);
        }
    }

    // Thợ đang mang tài nguyên: cục vàng nhỏ trên vai.
    if (carrying > 0) {
        const SDL_FRect nugget = { body.x + 3.0f, body.y + 3.0f, 9.0f, 9.0f };
        SDL_SetRenderDrawColor(r, 235, 195, 55, 255);
        SDL_RenderFillRect(r, &nugget);
        SDL_SetRenderDrawColor(r, 60, 50, 30, 255);
        SDL_RenderRect(r, &nugget);
    }

    // Đang giữ vị trí (H): ô xanh lam nhỏ ở góc dưới-phải, dễ nhận ra giữa đám đông.
    if (IsHolding()) {
        const SDL_FRect mark = { baseRect.x + baseRect.w - 11.0f, baseRect.y + baseRect.h - 11.0f, 9.0f, 9.0f };
        SDL_SetRenderDrawColor(r, 90, 190, 255, 255);
        SDL_RenderFillRect(r, &mark);
        SDL_SetRenderDrawColor(r, 20, 40, 70, 255);
        SDL_RenderRect(r, &mark);
    }

    RenderSelectionOutline(r, baseRect);
    RenderHealthBar(r, baseRect);

    if (debug) {
        static const char* const kNames[] = { "Idle", "Walk", "Attack", "Dead" };
        static const char* const kJobs[] = { "", " G", " B" };      // theo JobKind: None, Gather, Build
        static const char* const kModes[] = { "", " Hold", " AM" }; // theo CombatMode: Normal, Hold, AttackMove
        char label[48];
        std::snprintf(label, sizeof(label), "%s %d%s%s", kNames[static_cast<int>(state)], frame,
            kJobs[static_cast<int>(job.kind)], kModes[static_cast<int>(combatMode)]);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderDebugText(r, baseRect.x, baseRect.y - 24.0f, label);

        // Hit box (nhỏ hơn ô vẽ, neo sát chân): ô viền xanh lơ + chấm ở tâm. Đây là chỗ lính "chạm" vật thể khác khi đánh / chặt / đào.
        const float hitHalf = hitSize * 0.5f;
        const float hitCx = rx - camX;
        const float hitCy = ry + (squareSize - hitSize) * 0.5f - camY; // cùng công thức với Entity::HitCenterY, nhưng dùng vị trí đã nội suy
        const SDL_FRect hitRect = { hitCx - hitHalf, hitCy - hitHalf, hitSize, hitSize };
        SDL_SetRenderDrawColor(r, 80, 230, 255, 255);
        SDL_RenderRect(r, &hitRect);
        const SDL_FRect hitDot = { hitCx - 1.0f, hitCy - 1.0f, 3.0f, 3.0f };
        SDL_RenderFillRect(r, &hitDot);

        if (attackTarget && attackTarget->IsAlive()) {
            SDL_SetRenderDrawColor(r, 255, 80, 80, 160);
            SDL_RenderLine(r, hitCx, hitCy, // nhắm từ tâm hit box tới tâm hit box mục tiêu
                attackTarget->RenderX(alpha) - camX,
                attackTarget->RenderY(alpha) + (attackTarget->squareSize - attackTarget->hitSize) * 0.5f - camY);
        }
    }
}