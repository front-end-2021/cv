#pragma once
#include <iosfwd>
#include <string>
#include <vector>
#include "../Common.h"
class UnitTypeTable;
struct BuildingType {
    std::string name;
    std::string title;
    int   width = 2;
    int   height = 2;
    int   hpMax = 400;
    int   armor = 1;
    int   cost = 100;
    int   woodCost = 0;
    float buildTime = 30.0f;
    int   supply = 0;
    unsigned accepts = 0; // các loại hàng (kCargo*) nhận ở kho này; 0 = không phải kho
    std::vector<std::string> produces;
    std::vector<std::string> prerequisites;
    // Cần thêm khi phe đã có (kể cả móng) ít nhất một công trình loại này, ví dụ Townhall thứ hai cần GovernmentCenter.
    std::vector<std::string> extraPrerequisites;
    int   age = 1;        // đời tối thiểu để xây
    bool  ageUp = false;  // lên đời ở công trình này (nhà chính)
    bool IsDropoff() const { return accepts != 0; }
    const std::string& DisplayName() const { return title.empty() ? name : title; }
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
