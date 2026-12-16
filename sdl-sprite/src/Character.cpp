#include "Character.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kRunSpeed   = 200.f; // pixel nguồn / giây – tốc độ nền trượt khi chạy
constexpr float kGravity    = 900.f; // cho vỏ đạn
constexpr float kArtPixel   = 4.f;   // sprite gốc đã phóng 4x: 1 "pixel art" = 4 pixel nguồn
constexpr SDL_FPoint kEjectPort{24.f, -56.f}; // cửa văng vỏ đạn, so với điểm neo (khung bắn)
} // namespace

const char* stateName(State s) {
    switch (s) {
        case State::Idle:   return "IDLE";
        case State::Walk:   return "WALK";
        case State::Attack: return "ATTACK";
        default:            return "?";
    }
}

const Anim& AnimSet::get(State s) const {
    switch (s) {
        case State::Walk:   return walk;
        case State::Attack: return attack;
        default:            return idle;
    }
}

Character::Character(const AnimSet& set, State s) : set_(set), state_(s) {
    rng_ ^= unsigned(int(s) * 2654435761u);
    enterStep(0);
}

void Character::setState(State s) {
    state_ = s;
    stepTime_ = 0.f;
    recoil_ = shake_ = 0.f;
    enterStep(0);
}

void Character::cycleState() {
    setState(State((int(state_) + 1) % int(State::Count)));
}

int Character::frameIndex() const {
    return set_.get(state_).steps[step_].frame;
}

float Character::rand01() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return float(rng_ >> 8) / float(1u << 24);
}

void Character::enterStep(int i) {
    step_ = i;
    const Step& st = set_.get(state_).steps[i];
    if (st.fire) {
        recoil_ = kArtPixel;    // lùi 1 pixel art
        shake_  = 0.10f;        // rung ô trong 0.1 giây
        casings_.push_back({kEjectPort.x, kEjectPort.y,
                            -40.f - 50.f * rand01(),   // văng ra sau
                            -220.f - 80.f * rand01(),  // và lên trên
                            1.4f, 0});
    }
}

void Character::update(float dt) {
    const Anim& a = set_.get(state_);

    // Tiến hoạt cảnh (có thể vượt nhiều bước nếu dt lớn)
    stepTime_ += dt;
    while (stepTime_ >= a.steps[step_].duration) {
        stepTime_ -= a.steps[step_].duration;
        enterStep((step_ + 1) % int(a.steps.size()));
    }

    if (state_ == State::Walk) scroll_ += kRunSpeed * dt;

    recoil_ = std::max(0.f, recoil_ - 40.f * dt);
    shake_  = std::max(0.f, shake_ - dt);

    // Vỏ đạn: rơi, nảy 1 lần trên mặt đất (y = 0), rồi biến mất
    for (auto& c : casings_) {
        c.vy += kGravity * dt;
        c.x  += c.vx * dt;
        c.y  += c.vy * dt;
        if (c.y > 0.f && c.vy > 0.f) {
            c.y = 0.f;
            if (c.bounces++ < 1) { c.vy *= -0.35f; c.vx *= 0.5f; }
            else                 { c.vy = 0.f; c.vx = 0.f; }
        }
        c.life -= dt;
    }
    casings_.erase(std::remove_if(casings_.begin(), casings_.end(),
                                  [](const Casing& c) { return c.life <= 0.f; }),
                   casings_.end());
}

void Character::stepFrame(int dir) {
    const Anim& a = set_.get(state_);
    const int n = int(a.steps.size());
    if (state_ == State::Walk) scroll_ += kRunSpeed * a.steps[step_].duration * float(dir);
    stepTime_ = 0.f;
    enterStep(((step_ + dir) % n + n) % n);
}

void Character::draw(SDL_Renderer* r, SDL_Texture* tex, float footX, float footY,
                     float scale, bool debug) const {
    const Anim& a = set_.get(state_);
    const Step& st = a.steps[step_];
    const Frame& f = a.frames[st.frame];

    // Giật lùi làm tròn theo pixel art để không bị "nửa pixel"
    const float recoil = recoil_ > kArtPixel * 0.5f ? kArtPixel : 0.f;

    const float left = std::floor(footX - (f.pivot.x + recoil) * scale);
    const float top  = std::floor(footY - f.pivot.y * scale);

    // Bóng đổ dạng pixel (2 hình chữ nhật chồng nhau thành hình bầu dục)
    const float sw = std::round(f.src.w * 0.55f / kArtPixel) * kArtPixel * scale;
    const float u  = kArtPixel * scale * 0.5f;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 70);
    SDL_FRect sh1{std::floor(footX - sw * 0.5f), footY - u, sw, 2 * u};
    SDL_FRect sh2{sh1.x + 2 * u, footY - 2 * u, sw - 4 * u, 4 * u};
    SDL_RenderFillRect(r, &sh1);
    SDL_RenderFillRect(r, &sh2);

    if (a.splitRow > 0 && st.breathe != 0) {
        // Idle "thở": vẽ chân giữ nguyên, nửa thân trên hạ xuống 1 pixel art
        const float split = float(a.splitRow);
        SDL_FRect srcLow{f.src.x, f.src.y + split, f.src.w, f.src.h - split};
        SDL_FRect dstLow{left, top + split * scale, f.src.w * scale, (f.src.h - split) * scale};
        SDL_FRect srcUp{f.src.x, f.src.y, f.src.w, split};
        SDL_FRect dstUp{left, top + st.breathe * scale, f.src.w * scale, split * scale};
        SDL_RenderTexture(r, tex, &srcLow, &dstLow);
        SDL_RenderTexture(r, tex, &srcUp, &dstUp);
    } else {
        SDL_FRect dst{left, top, f.src.w * scale, f.src.h * scale};
        SDL_RenderTexture(r, tex, &f.src, &dst);
    }

    // Vỏ đạn (1 x 2 pixel art, màu đồng)
    for (const auto& c : casings_) {
        const float px = kArtPixel * scale * 0.5f;
        SDL_FRect d{std::floor(footX + c.x * scale), std::floor(footY + c.y * scale) - 2 * px, 2 * px, px};
        SDL_SetRenderDrawColor(r, 214, 168, 52, Uint8(255 * std::min(1.f, c.life * 2.f)));
        SDL_RenderFillRect(r, &d);
    }

    if (debug) {
        SDL_FRect box{left, top, f.src.w * scale, f.src.h * scale};
        SDL_SetRenderDrawColor(r, 0, 255, 160, 200);
        SDL_RenderRect(r, &box);
        SDL_SetRenderDrawColor(r, 255, 60, 60, 255);
        SDL_RenderLine(r, footX - 8, footY, footX + 8, footY);
        SDL_RenderLine(r, footX, footY - 8, footX, footY + 8);
    }
}
