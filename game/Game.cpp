#include "game/Game.h"
#include <algorithm>
#include <cmath>
#include "game/Commands.h"
#include "game/Hud.h"
#include "game/Minimap.h"
#include "game/Selection.h"
#include "game/Simulation.h"

void UpdateGameFrame(GameState& g, const Input& in, float frameDt, int windowW, int windowH) {
    // 1. Mô phỏng theo nhịp cố định.
    frameDt = std::clamp(frameDt, 0.0f, kMaxFrameDt); //tránh lỗi nhảy bước quá lớn khi game bị giật hoặc tạm dừng
    g.tickAccumulator += frameDt;
    int steps = 0;
    while (g.tickAccumulator >= kTickDt && steps < kMaxTicksPerFrame) {
        StepSimulation(g, kTickDt);
        g.tickAccumulator -= kTickDt;
        ++steps;
    }
    // Máy quá chậm: bỏ phần thời gian chưa kịp mô phỏng (giữ lại phần dư để không giật hình).
    if (g.tickAccumulator >= kTickDt) g.tickAccumulator = std::fmod(g.tickAccumulator, kTickDt);
    g.renderAlpha = std::clamp(g.tickAccumulator / kTickDt, 0.0f, 1.0f);

    // 2. Camera và chọn quân (theo khung hình).
    g.camera.bottomInset = kHudPanelHeight; // bản đồ cuộn thêm một đoạn để ô cuối nằm trên bảng HUD, không bị che
    g.camera.topInset = kHudHeaderHeight;   // và ô đầu tiên nằm dưới header
    // Chuột đang nằm trên minimap (hoặc đang kéo minimap) thì không cuộn camera bằng mép cửa sổ: minimap nằm sát đáy và mép trái cửa sổ,
    // nếu không thì bấm vào nó cũng bị cuộn đi chỗ khác. Tương tự với nút Stats / Settings và bảng xổ xuống của header (nằm sát mép trên và mép phải).
    // Tắt "Edge scrolling" trong cài đặt thì chuột không cuộn camera nữa. Phím mũi tên vẫn cuộn bình thường.
    const MinimapView minimap = HudMinimapView(g, windowW, windowH);
    Input cameraInput = in;
    if (!g.edgeScroll || g.minimapDragging || MinimapContains(minimap, in.mouseX, in.mouseY) ||
        IsOverHeaderControls(g, windowW, windowH, in.mouseX, in.mouseY)) {
        cameraInput.mouseInWindow = false;
    }
    g.camera.UpdateCamera(cameraInput, std::min(frameDt, 0.1f), windowW, windowH, g.map.WorldW(), g.map.WorldH());
    if (in.keys[SDL_SCANCODE_SPACE]) FocusCameraOnSelection(g, windowW, windowH);
    UpdateMinimapDrag(g, minimap, windowW, windowH, in.mouseX, in.mouseY); // đang kéo minimap: camera bám theo chuột
    UpdateSelection(g, in.mouseX, in.mouseY);
    UpdatePlacement(g, in.mouseX, in.mouseY);
    g.noticeTimer = std::max(0.0f, g.noticeTimer - frameDt);
}
