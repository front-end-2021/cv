#pragma once
#include <vector>
#include "game/GameState.h"
struct TeamBase {
    Team team = Team::Ally1;
    int row = 0, col = 0;
    int w = 0, h = 0;
};
constexpr int kBaseClearing = 2;
// Dat nha chinh cho dong minh (gan nguoi choi) va dich phu (gan phe dich cua map). Goi sau cong trinh cua map, truoc tai nguyen.
// Map het cho thi phe do bi bo qua (danh sach tra ve ngan hon).
std::vector<TeamBase> PlaceTeamHalls(GameState& g);
// Khoi o co cham vao khoang trong quanh nha chinh vua dat khong.
bool InBaseClearing(const std::vector<TeamBase>& bases, int row, int col, int size);
// Mo vang, cay qua va cay go khoi dau. Goi sau khi da dat tai nguyen cua map.
void AddBaseResources(GameState& g, const std::vector<TeamBase>& bases);
// Vi tri 3 tho ban dau, sat canh duoi nha chinh.
std::vector<SpawnPoint> BaseSpawns(const GameState& g, const TeamBase& base);
