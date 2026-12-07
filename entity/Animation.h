#pragma once
#include <algorithm>
#include <cmath>
enum class UnitState { Idle, Walk, Attack, Dead, Count };
constexpr int kUnitStateCount = static_cast<int>(UnitState::Count);
enum class Facing { Down, Left, Right, Up };
struct AnimClip {
    int   frameCount;
    float fps;
    bool  loop;
    int   hitFrame;
};
constexpr int   kMaxClipFrames = 64;
constexpr float kMaxClipFps    = 120.0f;
struct ClipSet {
    AnimClip clips[kUnitStateCount] = {
        /* Idle   */ { 4,  4.0f, true,  -1 },
        /* Walk   */ { 6, 10.0f, true,  -1 },
        /* Attack */ { 5, 10.0f, false,  3 },
        /* Dead   */ { 4,  6.0f, false, -1 },
    };
    const AnimClip& operator[](UnitState s) const { return clips[static_cast<int>(s)]; }
    AnimClip&       operator[](UnitState s)       { return clips[static_cast<int>(s)]; }
};
struct Animator {
    float time  = 0.0f;
    int   frame = 0;
    void Restart() { time = 0.0f; frame = 0; }
    void Update(float dt, const AnimClip& clip) {
        time += dt;
        const int f = static_cast<int>(time * clip.fps);
        frame = clip.loop ? f % clip.frameCount : std::min(f, clip.frameCount - 1);
    }
    bool Finished(const AnimClip& clip) const {
        return !clip.loop && time * clip.fps >= static_cast<float>(clip.frameCount);
    }
};
inline Facing FacingFromVector(float dx, float dy) {
    if (std::abs(dx) > std::abs(dy)) return dx < 0.0f ? Facing::Left : Facing::Right;
    return dy < 0.0f ? Facing::Up : Facing::Down;
}
inline void FacingVector(Facing f, float& fx, float& fy) {
    switch (f) {
    case Facing::Left:  fx = -1.0f; fy =  0.0f; break;
    case Facing::Right: fx =  1.0f; fy =  0.0f; break;
    case Facing::Up:    fx =  0.0f; fy = -1.0f; break;
    case Facing::Down:
    default:            fx =  0.0f; fy =  1.0f; break;
    }
}
