#pragma once

// Loại địa hình của một ô trên bản đồ.
enum class Tile {
    Grass,
    Dirt,
    Water,
    Rock,
    Desert   // sa mạc: đi được và xây được như cỏ/đất, chỉ khác màu (mã 4 trong file map)
};
