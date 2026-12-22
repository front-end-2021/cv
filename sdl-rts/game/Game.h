#pragma once
#include "camera/camera.h"
#include "game/GameState.h"
inline constexpr float kFpsWindow = 0.5f;
void UpdateFpsCounter(GameState& g, float frameDt);
void UpdateGameFrame(GameState& g, const Input& in, float frameDt, int windowW, int windowH);
// Lăn chuột: zoom quanh con trỏ. Bỏ qua khi con trỏ nằm trên thanh trên / bảng dưới. Trả về true nếu zoom đổi.
bool HandleZoomWheel(GameState& g, float wheelY, float mouseX, float mouseY, int windowW, int windowH);
// Phím zoom quanh giữa vùng nhìn: step > 0 phóng to, < 0 thu nhỏ, = 0 trả về 100%.
bool HandleZoomKey(GameState& g, int step, int windowW, int windowH);
