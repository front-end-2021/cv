#pragma once
#include <iosfwd>
#include <string>
#include <vector>
class UnitTypeTable;
struct BuildingType {
    std::string name;
    int   width = 2;
    int   height = 2;
    int   hpMax = 400;
    int   armor = 1;
    int   cost = 100;
    float buildTime = 30.0f;
    int   supply = 0;
    bool  dropoff = false;
    std::vector<std::string> produces;
};
class BuildingTypeTable {
public:
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    void LoadBuiltInDefaults();
    bool Validate(const UnitTypeTable& units, std::string* error = nullptr) const;
    bool Empty() const { return types_.empty(); }
    int Count() const { return static_cast<int>(types_.size()); }
    const BuildingType& Get(int index) const { return types_[static_cast<size_t>(index)]; }
    const std::vector<BuildingType>& All() const { return types_; }
    int IndexOf(const std::string& name) const;
private:
    std::vector<BuildingType> types_;
};
