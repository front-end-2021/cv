#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>
#include "../Common.h"
#include "Team.h"
#include "Animation.h"
enum class Temper : std::uint8_t {
    Normal,
    Flee,
    Defend
};
struct UnitType {
    std::string name;
    int   hpMax = 100;
    int   armor = 1;
    int   shield = 0;
    int   damage = 10;
    float cooldown = 1.0f;
    float range = 20.0f;
    float moveSpeed = 300.0f;
    float aggroRange = 192.0f;
    float vision = 320.0f;
    float hitSize = kHitBoxSize;
    bool  naval = false;
    float length = 1.0f;
    float projectileSpeed = 0.0f;
    float huntRange = 0.0f;
    float huntProjectile = 0.0f;
    int   cost = 0;
    int   woodCost = 0;
    int   foodCost = 0;
    int   supply = 1;
    float trainTime = 10.0f;
    int   buildSpeed = 0;
    int   carry = 10;
    int   food = 0;
    float foodDecay = 0.0f;
    Temper temper = Temper::Normal;
    bool  hasColor = false;
    std::uint8_t colorR = 0, colorG = 0, colorB = 0;
    ClipSet clips;
};
inline const char* DefaultTypeName(Team t) {
    return t == Team::Enemy ? "Grunt" : "Soldier";
}
class UnitTypeTable {
public:
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    void LoadBuiltInDefaults();
    bool Empty() const { return types_.empty(); }
    int Count() const { return static_cast<int>(types_.size()); }
    const UnitType& Get(int index) const { return types_[static_cast<size_t>(index)]; }
    const std::vector<UnitType>& All() const { return types_; }
    int IndexOf(const std::string& name) const;
    int DefaultIndexFor(Team team) const;
private:
    std::vector<UnitType> types_;
};
