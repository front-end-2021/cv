#pragma once
#include "camera/camera.h"
#include "game/GameState.h"
inline constexpr float kFpsWindow = 0.5f;
void UpdateFpsCounter(GameState& g, float frameDt);
void UpdateGameFrame(GameState& g, const Input& in, float frameDt, int windowW, int windowH);
