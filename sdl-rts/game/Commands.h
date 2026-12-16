#pragma once
#include <cstdint>
#include <vector>
#include "game/GameState.h"
bool BeginPlacement(GameState& g, int buildingType = -1);
void CancelPlacement(GameState& g);
void UpdatePlacement(GameState& g, float mouseX, float mouseY);
bool ConfirmPlacement(GameState& g);
bool BeginAttackMoveMode(GameState& g);
void CancelAttackMoveMode(GameState& g);
bool ConfirmAttackMove(GameState& g, float worldX, float worldY);
void HandleStopKey(GameState& g);
void HandleHoldKey(GameState& g);
void HandleAttackMoveKey(GameState& g);
inline constexpr char kHoldHotkey = 'd';
inline constexpr char kHomeHotkey = 'h';
inline constexpr char kAgeUpHotkey = 'u';
constexpr char HotkeyLabel(char key) { return (key >= 'a' && key <= 'z') ? static_cast<char>(key - 'a' + 'A') : key; }
bool HandleHomeKey(GameState& g);
// Tab: đang bị đánh thì nhảy tới chỗ bị đánh; không thì đang chọn công trình -> chọn công trình cùng loại kế tiếp
// (id giảm dần, vòng lại); không chọn công trình thì vẫn nhảy tới chỗ bị đánh gần nhất.
void HandleTabKey(GameState& g, int windowW, int windowH);
bool HandleRestartKey(GameState& g);
void HandleBuildKey(GameState& g);
// Theo thứ tự các loại trong Data/buildings.txt: Townhall, House, Barracks, Archery, StoragePit, Granary, Stable, GovernmentCenter.
inline constexpr char kBuildingHotkeys[] = { 'n', 'e', 'b', 'a', 's', 'g', 'l', 'c' };
inline constexpr int kBuildingHotkeyCount = static_cast<int>(sizeof(kBuildingHotkeys));
char BuildingHotkeyLabel(int buildingType);
void ChooseBuildingType(GameState& g, int buildingType);
bool HandleBuildingHotkey(GameState& g, char key);
enum class TrainRole : std::uint8_t { Worker, Melee, Ranged };
inline constexpr char kTrainMeleeHotkey = 'b';
inline constexpr char kTrainRangedHotkey = 'a';
inline constexpr char kTrainWorkerHotkey = 'c';
TrainRole TrainRoleOf(const UnitType& type);
char TrainHotkeyOf(const UnitType& type);
bool HandleTrainHotkey(GameState& g, char key);
void HandleNumberKey(GameState& g, int number);
void TrainOption(GameState& g, int index);
void HandleSaveGroupKey(GameState& g, int number);
void HandleCancelKey(GameState& g);
// Lên đời ở nhà chính đang chọn (phím U / nút trên HUD).
bool HandleAgeUpKey(GameState& g);
void HandleDeleteKey(GameState& g);
std::vector<int> TrainableUnitTypes(const GameState& g);
