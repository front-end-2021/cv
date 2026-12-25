#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>

struct Color {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;

    constexpr Color WithAlpha(std::uint8_t newAlpha) const {
        return { r, g, b, newAlpha };
    }
    constexpr Color ScaleAlpha(float factor) const {
        const float clamped = std::clamp(factor, 0.0f, 1.0f);
        return { r, g, b, static_cast<std::uint8_t>(static_cast<float>(a) * clamped) };
    }
    constexpr Color Halved() const {
        return { static_cast<std::uint8_t>(r / 2), static_cast<std::uint8_t>(g / 2), static_cast<std::uint8_t>(b / 2), a };
    }
};

inline void SetDrawColor(SDL_Renderer* r, Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

namespace colors {
    inline constexpr Color kShadow      { 0, 0, 0, 70 };
    inline constexpr Color kUnitShadow  { 0, 0, 0, 80 };
    inline constexpr Color kSelectOutline { 255, 255, 255 };

    inline constexpr Color kTileGrass   { 75, 145, 75 };
    inline constexpr Color kTileDirt    { 145, 105, 65 };
    inline constexpr Color kTileWater   { 55, 115, 190 };
    inline constexpr Color kTileRock    { 136, 140, 141 };
    inline constexpr Color kTileDesert  { 222, 198, 128 };
    inline constexpr Color kTileGrid    { 55, 105, 55 };

    inline constexpr Color kMoveMarker  { 100, 255, 120, 230 };
    inline constexpr Color kAttackMove  { 255, 90, 70 };
    inline constexpr Color kAttackMoveGoal { 255, 90, 70, 230 };
    inline constexpr Color kFogMask     { 0, 0, 0 };
    inline constexpr Color kFogExplored { 0, 0, 0, 115 };
    inline constexpr Color kPathLine    { 100, 255, 120, 140 };

    // Mau cua 4 dong minh (linh, cong trinh, minimap, nut trong menu).
    inline constexpr Color kAllies[4] = { { 70, 200, 215 }, { 175, 105, 225 }, { 240, 140, 50 }, { 240, 135, 190 } };
    // Dich phu (Enemy2..4): cac sac do khac nhau de van nhan ra ngay la dich.
    inline constexpr Color kExtraEnemies[3] = { { 150, 30, 55 }, { 240, 105, 95 }, { 115, 35, 30 } };

    inline constexpr Color kHealthBack  { 20, 20, 20, 220 };
    inline constexpr Color kHealthHigh  { 70, 210, 80 };
    inline constexpr Color kHealthMid   { 230, 200, 60 };
    inline constexpr Color kHealthLow   { 230, 60, 60 };

    namespace unit {
        inline constexpr Color kPlayerBody  { 230, 200, 60 };
        inline constexpr Color kEnemyBody   { 205, 60, 60 };
        inline constexpr Color kAnimalBody  { 165, 115, 65 };
        inline constexpr Color kShipHull    { 105, 68, 38 };
        inline constexpr Color kShipDeck    { 165, 118, 70 };
        inline constexpr Color kShipMast    { 60, 40, 22 };
        inline constexpr Color kHurt        { 255, 255, 255 };
        inline constexpr Color kHitFlash    { 255, 250, 210 };
        inline constexpr Color kAnimalOutline { 45, 30, 20 };
        inline constexpr Color kEye         { 40, 40, 40 };
        inline constexpr Color kBow         { 110, 70, 30 };
        inline constexpr Color kBowString   { 240, 235, 220 };
        inline constexpr Color kJavelinShaft { 150, 105, 55 };
        inline constexpr Color kJavelinTip  { 210, 210, 215 };
        inline constexpr Color kSlash       { 255, 180, 60, 230 };
        inline constexpr Color kSlashHit    { 255, 255, 255 };
        inline constexpr Color kCargo       { 235, 195, 55 };
        inline constexpr Color kCargoOutline { 60, 50, 30 };
        inline constexpr Color kHoldMark    { 90, 190, 255 };
        inline constexpr Color kHoldOutline { 20, 40, 70 };
        inline constexpr Color kDebugText   { 255, 255, 255 };
        inline constexpr Color kDebugHitBox { 80, 230, 255 };
        inline constexpr Color kDebugTargetLine { 255, 80, 80, 160 };
    }

    namespace building {
        inline constexpr Color kPlayerBody  { 70, 110, 190 };
        inline constexpr Color kEnemyBody   { 170, 60, 60 };
        inline constexpr std::uint8_t kFoundationAlpha = 110;
        inline constexpr std::uint8_t kMinimalFoundationAlpha = 130;
        inline constexpr Color kFoundationOutline { 230, 230, 230, 200 };
        inline constexpr Color kDropoffMark { 240, 205, 60 };
        inline constexpr Color kBarBack     { 20, 20, 20, 220 };
        inline constexpr Color kBuildProgress { 240, 205, 60 };
        inline constexpr Color kTrainProgress { 90, 200, 255 };
        inline constexpr Color kLabel       { 255, 255, 255 };
    }

    namespace resource {
        inline constexpr Color kGoldRock    { 96, 82, 60 };
        inline constexpr Color kGoldOre     { 235, 195, 55 };
        inline constexpr Color kGoldShine   { 255, 240, 160 };
        inline constexpr Color kGoldOutline { 60, 50, 30 };
        inline constexpr Color kStoneBase   { 66, 70, 78 };
        inline constexpr Color kStoneMid    { 150, 156, 164 };
        inline constexpr Color kStoneDark   { 112, 118, 128 };
        inline constexpr Color kStoneLight  { 182, 188, 196 };
        inline constexpr Color kStoneShine  { 222, 228, 236 };
        inline constexpr Color kStoneOutline { 36, 38, 44 };
        inline constexpr Color kTreeTrunk   { 110, 75, 40 };
        inline constexpr Color kTreeLeaves  { 28, 98, 42 };
        inline constexpr Color kTreeLeavesLight { 38, 125, 55 };
        inline constexpr Color kTreeOutline { 14, 56, 24 };
        inline constexpr Color kFruitTrunk  { 120, 85, 50 };
        inline constexpr Color kFruitLeaves { 92, 180, 80 };
        inline constexpr Color kFruitLeavesDark { 48, 120, 48 };
        inline constexpr Color kFruit       { 225, 55, 50 };
        inline constexpr Color kCarcassMeat { 150, 45, 40 };
        inline constexpr Color kCarcassBone { 235, 225, 200 };
        inline constexpr Color kCarcassOutline { 70, 20, 20 };
        inline constexpr Color kCarcassText { 255, 170, 150 };
        inline constexpr Color kMinimalFood { 200, 70, 60 };
        inline constexpr Color kDebugText   { 255, 255, 255 };
    }

    namespace world {
        inline constexpr Color kBackground  { 20, 25, 20 };
        inline constexpr Color kArrowShaft  { 70, 45, 20 };
        inline constexpr Color kArrowHead   { 235, 235, 235 };
        inline constexpr Color kAlert       { 255, 70, 55 };
        inline constexpr Color kPlaceOkCell { 60, 220, 90, 120 };
        inline constexpr Color kPlaceBadCell { 235, 60, 60, 150 };
        inline constexpr Color kPlaceOkFrame { 120, 255, 140 };
        inline constexpr Color kPlaceBadFrame { 255, 90, 90 };
        inline constexpr Color kPlaceLabel  { 255, 255, 255 };
        inline constexpr Color kPlaceError  { 255, 120, 120 };
        inline constexpr Color kSelectionFill { 50, 220, 80, 50 };
        inline constexpr Color kSelectionFrame { 50, 255, 80, 220 };
        inline constexpr Color kCounterText { 255, 255, 255 };
        inline constexpr Color kBannerBack  { 0, 0, 0, 170 };
        inline constexpr Color kVictory     { 90, 235, 90 };
        inline constexpr Color kDefeat      { 235, 90, 90 };
        inline constexpr Color kBannerHint  { 255, 255, 255 };
        inline constexpr Color kDebugOverlay { 255, 255, 0 };
    }

    namespace hud {
        inline constexpr Color kWhite       { 235, 235, 235 };
        inline constexpr Color kDim         { 150, 160, 150 };
        inline constexpr Color kGold        { 255, 225, 90 };
        inline constexpr Color kWood        { 215, 170, 110 };
        inline constexpr Color kFood        { 255, 140, 125 };
        inline constexpr Color kStone       { 190, 195, 200 };
        inline constexpr Color kSupply      { 160, 200, 255 };
        inline constexpr Color kSupplyFull  { 255, 110, 90 };
        inline constexpr Color kAge         { 200, 170, 255 };
        inline constexpr Color kTitle       { 190, 255, 190 };
        inline constexpr Color kPlayerBody  = unit::kPlayerBody;
        inline constexpr Color kBuildingBody = building::kPlayerBody;
        inline constexpr Color kAnimalBody  = unit::kAnimalBody;
        inline constexpr Color kBarBack     { 20, 20, 20, 230 };
        inline constexpr Color kOutline     { 20, 20, 20 };
        inline constexpr Color kPortraitLetter { 30, 30, 30 };
        inline constexpr Color kButton      { 38, 58, 44, 235 };
        inline constexpr Color kButtonDisabled { 52, 40, 40, 235 };
        inline constexpr Color kButtonActive { 66, 112, 70, 245 };
        inline constexpr Color kButtonLive  { 52, 74, 58, 235 };
        inline constexpr Color kButtonFrame { 110, 150, 115 };
        inline constexpr Color kButtonFrameHover { 200, 240, 200 };
        inline constexpr Color kCostDisabled { 150, 120, 90 };
        inline constexpr Color kDangerText  { 255, 140, 120 };
        inline constexpr Color kHoverFrame  { 255, 255, 255 };
        inline constexpr Color kGroupFrame  { 90, 70, 20 };
        inline constexpr Color kGroupText   { 40, 30, 10 };
        inline constexpr Color kBuildingTile { 60, 90, 150 };
        inline constexpr Color kBuildingTileFrame { 150, 190, 255 };
        inline constexpr Color kTrainProgress = building::kTrainProgress;
        inline constexpr Color kBuildProgress = building::kBuildProgress;
        inline constexpr Color kPanel       { 14, 18, 14, 240 };
        inline constexpr Color kPopup       { 14, 18, 14, 245 };
        inline constexpr Color kPanelLine   { 90, 140, 90 };
        inline constexpr Color kTimeBox     { 0, 0, 0, 150 };
        inline constexpr Color kSliderTrack { 20, 26, 20 };
        inline constexpr Color kSliderFill  { 110, 200, 120 };
        inline constexpr Color kSliderFrame { 90, 120, 95 };
        inline constexpr Color kBuildBanner { 160, 255, 170 };
        inline constexpr Color kAttackBanner { 255, 130, 110 };
        inline constexpr Color kTextBack    { 0, 0, 0, 170 };
        inline constexpr Color kAlertBack   { 90, 10, 10, 200 };
        inline constexpr Color kAlertFrame  { 255, 70, 55 };
        inline constexpr Color kAlertFlash  { 255, 90, 75 };
        inline constexpr Color kAlertText   { 255, 235, 230 };
        inline constexpr Color kNotice      { 255, 170, 90 };
    }

    namespace minimap {
        inline constexpr Color kBorderBg    { 12, 16, 12 };
        inline constexpr Color kBorderLine  { 110, 150, 115 };
        inline constexpr Color kMine        { 235, 180, 40 };
        inline constexpr Color kQuarry      { 205, 214, 228 };
        inline constexpr Color kTree        { 20, 85, 35 };
        inline constexpr Color kFruit       { 225, 55, 50 };
        inline constexpr Color kPlayerBuilding { 80, 140, 235 };
        inline constexpr Color kPlayerFoundation { 80, 140, 235, 120 };
        inline constexpr Color kEnemyBuilding { 225, 75, 65 };
        inline constexpr Color kBuildingOutline { 10, 18, 40 };
        inline constexpr Color kPlayerUnit  { 240, 215, 70 };
        inline constexpr Color kSelectedUnit { 130, 255, 130 };
        inline constexpr Color kEnemyUnit   { 245, 60, 55 };
        inline constexpr Color kAnimalUnit  { 175, 125, 70 };
        inline constexpr Color kCameraFrame { 255, 255, 255 };
        inline constexpr Color kFogUnexplored = colors::kFogMask;
        inline constexpr Color kFogExplored = colors::kFogExplored;
        inline constexpr Color kAlert       { 255, 70, 55 };
        inline constexpr Color kAlertBlink  { 255, 255, 255 };
    }

    namespace menu {
        inline constexpr Color kBackground  { 18, 25, 32 };
        inline constexpr Color kTitleBar    { 35, 48, 58 };
        inline constexpr Color kTitle       { 230, 235, 240 };
        inline constexpr Color kSubtitle    { 175, 190, 200 };
        inline constexpr Color kText        { 240, 240, 240 };
        inline constexpr Color kRow         { 48, 62, 78 };
        inline constexpr Color kRowSelected { 65, 105, 75 };
        inline constexpr Color kRowFrame    { 95, 115, 130 };
        inline constexpr Color kRowFrameSelected { 150, 230, 165 };
        inline constexpr Color kWarning     { 255, 190, 100 };
        inline constexpr Color kStart       { 45, 135, 75 };
        inline constexpr Color kStartDisabled { 65, 65, 65 };
        inline constexpr Color kStartFrame  { 180, 230, 190 };
        inline constexpr Color kButtonText  { 255, 255, 255 };
        inline constexpr Color kSettings    { 48, 62, 78 };
        inline constexpr Color kSettingsFrame { 150, 180, 200 };
        inline constexpr Color kOverlay     { 0, 0, 0, 150 };
        inline constexpr Color kPanel       { 30, 42, 52 };
        inline constexpr Color kPanelFrame  { 120, 170, 140 };
        inline constexpr Color kOption      { 45, 58, 70 };
        inline constexpr Color kOptionActive { 55, 120, 75 };
        inline constexpr Color kOptionFrame { 95, 115, 130 };
        inline constexpr Color kOptionFrameActive { 160, 235, 170 };
    }
}
