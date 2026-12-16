#pragma once
#include <iosfwd>
#include <string>
#include <vector>
class BuildingTypeTable;
constexpr int kFirstAge = 1;
constexpr int kMaxAge = 5;
// Điều kiện để LÊN đời `number` (2..kMaxAge), đọc từ Data/ages.txt.
struct AgeLevel {
    int number = 0;
    std::string title;
    int food = 0;
    int gold = 0;
    int wood = 0;
    float time = 60.0f;
    std::vector<std::string> counted;  // các loại công trình được tính (khoá requires)
    int requireCount = -1;             // cần bao nhiêu LOẠI khác nhau trong counted (đã xây xong); -1 = tất cả
    bool locked = false;               // chưa mở: không lên được đời này
    int NeededTypes() const { return requireCount < 0 ? static_cast<int>(counted.size()) : requireCount; }
};
class AgeTable {
public:
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    void LoadBuiltInDefaults();
    bool Validate(const BuildingTypeTable& buildings, std::string* error = nullptr) const;
    bool Empty() const { return levels_.empty(); }
    // Điều kiện lên đời `number`; nullptr nếu bảng không có đời đó.
    const AgeLevel* Find(int number) const;
    std::string Title(int number) const;
private:
    std::vector<AgeLevel> levels_;
};
