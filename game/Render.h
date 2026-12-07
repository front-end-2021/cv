#pragma once
#include <SDL3/SDL.h>
#include "game/GameState.h"
void RenderGame(SDL_Renderer* r, const GameState& g, int windowW, int windowH);
