#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include "game/Commands.h"
#include "game/Hud.h"
#include "game/Minimap.h"
#include "game/Selection.h"
#include "game/Simulation.h"
void UpdateFpsCounter(GameState& g, float frameDt) {
    if (!(frameDt >= 0.0f)) return;
    ++g.fpsFrames;
    g.fpsTimer += frameDt;
    if (g.fpsTimer < kFpsWindow) return;
    g.fps = static_cast<float>(g.fpsFrames) / g.fpsTimer;
    g.fpsFrames = 0;
    g.fpsTimer = 0.0f;
}
void UpdateGameFrame(GameState& g, const Input& in, float frameDt, int windowW, int windowH) {
    UpdateFpsCounter(g, frameDt);
    frameDt = std::clamp(frameDt, 0.0f, kMaxFrameDt);
    g.tickAccumulator += frameDt;
    int steps = 0;
    while (g.tickAccumulator >= kTickDt && steps < kMaxTicksPerFrame) {
        StepSimulation(g, kTickDt);
        g.tickAccumulator -= kTickDt;
        ++steps;
    }
    if (g.tickAccumulator >= kTickDt) g.tickAccumulator = std::fmod(g.tickAccumulator, kTickDt);
    g.renderAlpha = std::clamp(g.tickAccumulator / kTickDt, 0.0f, 1.0f);
    g.camera.bottomInset = kHudPanelHeight;
    g.camera.topInset = kHudHeaderHeight;
    const MinimapView minimap = HudMinimapView(g, windowW, windowH);
    Input cameraInput = in;
    UpdateHudSliderDrag(g, windowW, windowH, in.mouseX);
    g.scrollSpeed = std::clamp(g.scrollSpeed, kMinScrollSpeed, kMaxScrollSpeed);
    g.camera.scrollSpeed = g.scrollSpeed;
    if (g.minimapDragging || MinimapContains(minimap, in.mouseX, in.mouseY) ||
        IsOverHeaderControls(g, windowW, windowH, in.mouseX, in.mouseY)) {
        cameraInput.mouseInWindow = false;
    }
    // Cửa sổ đổi kích thước có thể làm zoom hiện tại nhỏ hơn mức tối thiểu mới.
    const float minZoom = g.camera.MinZoomFor(windowW, windowH, g.map.WorldW(), g.map.WorldH());
    if (g.camera.zoom < minZoom) HandleZoomKey(g, 1, windowW, windowH);
    g.camera.UpdateCamera(cameraInput, std::min(frameDt, 0.1f), windowW, windowH, g.map.WorldW(), g.map.WorldH());
    if (in.keys[SDL_SCANCODE_SPACE]) FocusCameraOnSelection(g, windowW, windowH);
    UpdateMinimapDrag(g, minimap, windowW, windowH, in.mouseX, in.mouseY);
    UpdateSelection(g, in.mouseX, in.mouseY);
    UpdatePlacement(g, in.mouseX, in.mouseY);
    g.noticeTimer = std::max(0.0f, g.noticeTimer - frameDt);
    g.moveMarkerTimer = std::max(0.0f, g.moveMarkerTimer - frameDt);
}
namespace {
    bool ZoomAround(GameState& g, float newZoom, float screenX, float screenY, int windowW, int windowH) {
        return g.camera.SetZoomAt(newZoom, screenX, screenY, windowW, windowH, g.map.WorldW(), g.map.WorldH());
    }
}
bool HandleZoomWheel(GameState& g, float wheelY, float mouseX, float mouseY, int windowW, int windowH) {
    if (!(wheelY != 0.0f) || !std::isfinite(wheelY)) return false;
    if (mouseY < g.camera.topInset || mouseY >= static_cast<float>(windowH) - g.camera.bottomInset) return false;
    const float factor = std::pow(Camera::kWheelZoomStep, std::clamp(wheelY, -5.0f, 5.0f));
    return ZoomAround(g, g.camera.zoom * factor, mouseX, mouseY, windowW, windowH);
}
bool HandleZoomKey(GameState& g, int step, int windowW, int windowH) {
    const float cx = static_cast<float>(windowW) * 0.5f;
    const float cy = (g.camera.topInset + static_cast<float>(windowH) - g.camera.bottomInset) * 0.5f;
    float target = 1.0f;
    if (step > 0) target = g.camera.zoom * Camera::kWheelZoomStep;
    else if (step < 0) target = g.camera.zoom / Camera::kWheelZoomStep;
    return ZoomAround(g, target, cx, cy, windowW, windowH);
}
