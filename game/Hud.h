#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "game/GameState.h"
#include "game/Minimap.h"
constexpr float kHudPanelHeight = 132.0f;
constexpr float kHudHeaderHeight = 32.0f;
enum class HudAction : std::uint8_t {
    None,
    AttackMove,
    Stop,
    Hold,
    Build,
    ChooseBuilding,
    Train,
    CancelPlacement,
    CancelOrder,
    CancelQueued,
    RecallGroup,
    SelectUnit,
    ToggleStats,
    ToggleSettings,
    ScrollSpeed,
    ToggleFog
};
enum class HudButtonKind : std::uint8_t { Command, Group, UnitIcon, QueueIcon, HeaderButton, SettingToggle, SettingSlider };
struct HudButton {
    HudButtonKind kind = HudButtonKind::Command;
    HudAction action = HudAction::None;
    SDL_FRect rect{ 0.0f, 0.0f, 0.0f, 0.0f };
    int arg = 0;
    EntityId id = kNoEntity;
    std::string label;
    std::string sub;
    bool enabled = true;
    bool active = false;
};
struct HudLayout {
    SDL_FRect header{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect resourceBar{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect timeBox{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect statsPanel{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect settingsPanel{ 0.0f, 0.0f, 0.0f, 0.0f };
    bool hasResourceBar = false;
    bool hasStatsPanel = false;
    bool hasSettingsPanel = false;
    std::vector<HudButton> headerButtons;
    SDL_FRect panel{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect info{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect card{ 0.0f, 0.0f, 0.0f, 0.0f };
    SDL_FRect groupBar{ 0.0f, 0.0f, 0.0f, 0.0f };
    bool hasGroupBar = false;
    MinimapView minimap;
    int hiddenUnits = 0;
    std::vector<HudButton> buttons;
};
HudLayout BuildHudLayout(const GameState& g, int windowW, int windowH);
MinimapView HudMinimapView(const GameState& g, int windowW, int windowH);
bool HudBlocksPoint(const HudLayout& layout, float x, float y);
bool IsOverHud(const GameState& g, int windowW, int windowH, float x, float y);
const HudButton* HudButtonAt(const HudLayout& layout, float x, float y);
bool IsOverHeaderControls(const GameState& g, int windowW, int windowH, float x, float y);
int HudElapsedSeconds(const GameState& g);
std::string HudFormatTime(int totalSeconds);
std::vector<std::pair<std::string, std::string>> HudStatsRows(const GameState& g);
bool HandleHudClick(GameState& g, int windowW, int windowH, float x, float y, bool shift);
bool HandleHudRightClick(GameState& g, int windowW, int windowH, float x, float y);
// Thanh trượt trong bảng Settings: phần rãnh để click/kéo nằm ở nửa dưới của hàng.
SDL_FRect HudSliderTrack(const HudButton& slider);
float ScrollSpeedAt(const SDL_FRect& track, float x);
std::string ScrollSpeedLabel(float speed);
// Đang kéo thanh trượt (giữ chuột trái) thì cập nhật giá trị theo chuột; nhả chuột thì gọi EndHudSliderDrag.
void UpdateHudSliderDrag(GameState& g, int windowW, int windowH, float mouseX);
void EndHudSliderDrag(GameState& g);
std::string HudUnitStatus(const Unit& u);
void DrawHud(SDL_Renderer* r, const GameState& g, int windowW, int windowH);
