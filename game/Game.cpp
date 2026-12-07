#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include "game/Commands.h"
#include "game/Hud.h"
#include "game/Minimap.h"
#include "game/Selection.h"
#include "game/Simulation.h"
void UpdateGameFrame(GameState& g, const Input& in, float frameDt, int windowW, int windowH) {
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
    if (!g.edgeScroll || g.minimapDragging || MinimapContains(minimap, in.mouseX, in.mouseY) ||
        IsOverHeaderControls(g, windowW, windowH, in.mouseX, in.mouseY)) {
        cameraInput.mouseInWindow = false;
    }
    g.camera.UpdateCamera(cameraInput, std::min(frameDt, 0.1f), windowW, windowH, g.map.WorldW(), g.map.WorldH());
    if (in.keys[SDL_SCANCODE_SPACE]) FocusCameraOnSelection(g, windowW, windowH);
    UpdateMinimapDrag(g, minimap, windowW, windowH, in.mouseX, in.mouseY);
    UpdateSelection(g, in.mouseX, in.mouseY);
    UpdatePlacement(g, in.mouseX, in.mouseY);
    g.noticeTimer = std::max(0.0f, g.noticeTimer - frameDt);
}
