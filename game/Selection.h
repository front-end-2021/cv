#pragma once
#include <SDL3/SDL.h>
#include "game/GameState.h"
SDL_FRect GetNormalizedRect(float x1, float y1, float x2, float y2);
void DeselectAll(GameState& g);
bool HasPlayerSelection(const GameState& g);
const Unit* InspectedUnit(const GameState& g);
const ResourceNode* InspectedResource(const GameState& g);
void BeginSelection(GameState& g, float screenX, float screenY, bool additive = false);
void EndSelection(GameState& g);
void UpdateSelection(GameState& g, float mouseX, float mouseY);
void FocusCameraOnSelection(GameState& g, int windowW, int windowH);
const Building* FindMainBase(const GameState& g);
bool FocusCameraOnMainBase(GameState& g, int windowW, int windowH);
const Building* SelectNextTownhall(GameState& g);
// Đang chọn công trình (không chọn lính): chọn sang công trình CÙNG LOẠI có id nhỏ hơn kế tiếp,
// hết thì vòng về id lớn nhất. Chọn nhiều cái thì lấy id nhỏ nhất làm mốc. nullptr nếu không chọn công trình nào.
const Building* SelectNextBuildingOfSameType(GameState& g);
int SelectSameTypeOnScreen(GameState& g, float screenX, float screenY, int windowW, int windowH, bool additive);
bool SelectOnlyUnit(GameState& g, EntityId id);
void RemoveUnitFromSelection(GameState& g, EntityId id);
int SaveControlGroup(GameState& g, int number);
int RecallControlGroup(GameState& g, int number);
int ControlGroupSize(const GameState& g, int number);
bool ControlGroupHoldsBuildings(const GameState& g, int number);
bool IsControlGroupSelected(const GameState& g, int number);
