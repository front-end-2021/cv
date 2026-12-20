#pragma once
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
};

namespace colors {
    // Tile
    inline constexpr Color kTileGrass   { 75, 145, 75 };
    inline constexpr Color kTileDirt    { 145, 105, 65 };
    inline constexpr Color kTileWater   { 55, 115, 190 };
    inline constexpr Color kTileRock    { 136, 140, 141 };
    inline constexpr Color kTileDesert  { 222, 198, 128 };
    inline constexpr Color kTileGrid    { 55, 105, 55 };

    // Marker / Fog / Order
    inline constexpr Color kMoveMarker  { 100, 255, 120, 230 };
    inline constexpr Color kAttackMove  { 255, 90, 70 };
    inline constexpr Color kFogMask     { 0, 0, 0 };

    // Unit / Minimap (gom chung từ Hud.cpp & Minimap.cpp)
    inline constexpr Color kPlayerUnit  { 240, 215, 70 };
    inline constexpr Color kEnemyUnit   { 245, 60, 55 };
    inline constexpr Color kSelected    { 130, 255, 130 };

    inline constexpr Color kSelected    { 100, 255, 120, 140 };
}