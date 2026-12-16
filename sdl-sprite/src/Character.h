#pragma once
#include "SpriteSheet.h"

#include <vector>

enum class State { Idle = 0, Walk, Attack, Count };
const char* stateName(State s);

// Một bước trong hoạt cảnh.
struct Step {
    int frame;          // chỉ số trong Anim::frames
    float duration;     // giây
    bool fire = false;  // bước nổ súng: giật lùi + văng vỏ đạn
    int breathe = 0;    // idle: hạ nửa thân trên xuống bao nhiêu pixel nguồn
};

struct Anim {
    std::vector<Frame> frames;
    std::vector<Step> steps;
    int splitRow = -1;  // hàng tách thân trên/dưới (pixel nguồn, tính từ đỉnh khung); -1 = không tách
};

struct AnimSet {
    Anim idle, walk, attack;
    const Anim& get(State s) const;
};

class Character {
public:
    Character(const AnimSet& set, State s);

    void setState(State s);
    void cycleState();                 // Idle -> Walk -> Attack -> Idle ...
    void update(float dt);
    void stepFrame(int dir);           // khi tạm dừng: tiến/lùi đúng 1 bước

    // footX, footY: vị trí chân trên canvas; scale: hệ số phóng to (số nguyên cho sắc nét)
    void draw(SDL_Renderer* r, SDL_Texture* tex, float footX, float footY, float scale, bool debug) const;

    State state() const { return state_; }
    int step() const { return step_; }
    int stepCount() const { return int(set_.get(state_).steps.size()); }
    int frameIndex() const;
    int frameCount() const { return int(set_.get(state_).frames.size()); }
    float groundScroll() const { return scroll_; } // quãng đường đã chạy (pixel nguồn)
    float shake() const { return shake_; }

private:
    struct Casing { float x, y, vx, vy, life; int bounces; };

    void enterStep(int i);
    float rand01();

    const AnimSet& set_;
    State state_;
    int step_ = 0;
    float stepTime_ = 0.f;
    float scroll_ = 0.f;
    float recoil_ = 0.f;
    float shake_ = 0.f;
    std::vector<Casing> casings_;
    unsigned rng_ = 12345u;
};
