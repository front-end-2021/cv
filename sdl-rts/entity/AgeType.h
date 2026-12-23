#pragma once
#include <iosfwd>
#include <string>
#include <vector>
class BuildingTypeTable;
constexpr int kFirstAge = 1;
constexpr int kMaxAge = 5;
struct AgeLevel {
    int number = 0;
    std::string title;
    int food = 0;
    int gold = 0;
    int wood = 0;
    float time = 60.0f;
    std::vector<std::string> counted;
    int requireCount = -1;
    bool locked = false;
    int NeededTypes() const { return requireCount < 0 ? static_cast<int>(counted.size()) : requireCount; }
};
class AgeTable {
public:
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    void LoadBuiltInDefaults();
    bool Validate(const BuildingTypeTable& buildings, std::string* error = nullptr) const;
    bool Empty() const { return levels_.empty(); }
    const AgeLevel* Find(int number) const;
    std::string Title(int number) const;
private:
    std::vector<AgeLevel> levels_;
};
