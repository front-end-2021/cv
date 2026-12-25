#pragma once
#include <string>
#include "../Common.h"
class Unit;
class Building;
// Diem manh cua mot nuoc, tinh bang phan tram cong them (cac dong "bonus.*" trong Data/ai/<Nuoc>.txt).
struct NationBonus {
    int gather[kResourceKindCount] = {};
    int carry = 0;
    int buildSpeed = 0;
    int trainSpeed = 0;
    int ageSpeed = 0;
    int buildingHp = 0;
    int moveSpeed = 0;
    int meleeHp = 0;
    int meleeDamage = 0;
    int rangedHp = 0;
    int rangedDamage = 0;
    int rangedRange = 0;
};
constexpr int kMaxBonusPercent = 100;
constexpr float BonusFactor(int percent) { return 1.0f + static_cast<float>(percent) / 100.0f; }
// O chua gia tri cua mot khoa (vd. "meleehp", "gather.food"); khong co khoa do thi nullptr.
int* FindBonusField(NationBonus& bonus, const std::string& key);
// "+20% melee HP, +10% melee damage"; khong co gi thi chuoi rong.
std::string DescribeBonus(const NationBonus& bonus);
// Goi mot lan luc vua tao, khi mau con day.
void ApplyBonus(Unit& u, const NationBonus& bonus);
void ApplyBonus(Building& b, const NationBonus& bonus);
