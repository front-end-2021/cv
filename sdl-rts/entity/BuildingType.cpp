#include "BuildingType.h"
#include <SDL3/SDL.h>
#include <fstream>
#include <istream>
#include <sstream>
#include "DataParse.h"
#include "UnitType.h"
namespace {
    using dataparse::ParseBool;
    using dataparse::ParseFloat;
    using dataparse::ParseInt;
    using dataparse::Trim;
    constexpr int kMaxFootprint = 8;
    std::string SetField(BuildingType& t, const std::string& key, const std::string& value) {
        auto setInt = [&](int& field, int minValue, int maxValue) -> std::string {
            int v = 0;
            if (!ParseInt(value, v)) return "gia tri cua '" + key + "' phai la so nguyen";
            if (v < minValue || v > maxValue) {
                return "'" + key + "' phai trong khoang " + std::to_string(minValue) + ".." + std::to_string(maxValue);
            }
            field = v;
            return "";
            };
        constexpr int kBig = 2000000000;
        if (key == "width")  return setInt(t.width, 1, kMaxFootprint);
        if (key == "height") return setInt(t.height, 1, kMaxFootprint);
        if (key == "hp")     return setInt(t.hpMax, 1, kBig);
        if (key == "armor")  return setInt(t.armor, 0, kBig);
        if (key == "cost")   return setInt(t.cost, 0, kBig);
        if (key == "supply") return setInt(t.supply, 0, kBig);
        if (key == "buildtime") {
            float v = 0.0f;
            if (!ParseFloat(value, v)) return "gia tri cua 'buildtime' phai la so";
            if (!(v > 0.0f)) return "'buildtime' phai > 0";
            t.buildTime = v;
            return "";
        }
        if (key == "wood")   return setInt(t.woodCost, 0, kBig);
        if (key == "age")    return setInt(t.age, 1, 5);
        if (key == "ageup") {
            bool b = false;
            if (!ParseBool(value, b)) return "gia tri cua 'ageup' phai la 1/0 (hoac true/false)";
            t.ageUp = b;
            return "";
        }
        if (key == "shore") {
            bool b = false;
            if (!ParseBool(value, b)) return "gia tri cua 'shore' phai la 1/0 (hoac true/false)";
            t.shore = b;
            return "";
        }
        if (key == "title") {
            t.title = value;
            return "";
        }
        if (key == "dropoff") {
            bool b = false;
            if (!ParseBool(value, b)) return "gia tri cua 'dropoff' phai la 1/0 (hoac true/false)";
            t.accepts = b ? kCargoAll : 0u;
            return "";
        }
        std::vector<std::string> names;
        if (key == "produces" || key == "accepts" || key == "requires" || key == "extrarequires") {
            std::string spaced = value;
            for (char& c : spaced) if (c == ',') c = ' ';
            std::istringstream is(spaced);
            std::string name;
            while (is >> name) {
                for (const auto& n : names) if (n == name) return "'" + key + "' bi ghi trung '" + name + "'";
                names.push_back(name);
            }
            if (names.empty()) return "'" + key + "' khong co ten nao";
        }
        if (key == "produces") {
            t.produces = std::move(names);
            return "";
        }
        if (key == "requires") {
            t.prerequisites = std::move(names);
            return "";
        }
        if (key == "extrarequires") {
            t.extraPrerequisites = std::move(names);
            return "";
        }
        if (key == "accepts") {
            unsigned mask = 0;
            for (const auto& n : names) {
                if (n == "gold") mask |= kCargoGold;
                else if (n == "wood") mask |= kCargoWood;
                else if (n == "fruit") mask |= kCargoFruit;
                else if (n == "stone") mask |= kCargoStone;
                else if (n == "meat") mask |= kCargoMeat;
                else if (n == "food") mask |= kCargoFruit | kCargoMeat;
                else if (n == "all") mask |= kCargoAll;
                else return "'accepts' khong biet loai hang '" + n + "' (gold, wood, fruit, meat, food, stone, all)";
            }
            t.accepts = mask;
            return "";
        }
        return "khoa khong ro: '" + key + "'";
    }
}
bool BuildingTypeTable::LoadFromStream(std::istream& in, std::string* error) {
    std::vector<BuildingType> parsed;
    std::vector<std::string> seenKeys;
    std::string line;
    int lineNo = 0;
    auto fail = [&](const std::string& why) {
        if (error) *error = "dong " + std::to_string(lineNo) + ": " + why;
        return false;
        };
    while (std::getline(in, line)) {
        ++lineNo;
        const std::string text = Trim(line);
        if (text.empty() || text[0] == '#') continue;
        if (text[0] == '[') {
            if (text.back() != ']') return fail("thieu dau ']'");
            const std::string name = Trim(text.substr(1, text.size() - 2));
            if (name.empty()) return fail("ten loai cong trinh rong");
            if (name.find_first_of(" \t") != std::string::npos) return fail("ten loai '" + name + "' khong duoc chua khoang trang");
            for (const auto& t : parsed) {
                if (t.name == name) return fail("loai '" + name + "' bi khai bao trung");
            }
            BuildingType t;
            t.name = name;
            parsed.push_back(t);
            seenKeys.clear();
            continue;
        }
        if (parsed.empty()) return fail("khoa nam ngoai [TenLoai]");
        const auto eq = text.find('=');
        if (eq == std::string::npos) return fail("can co dang 'khoa = gia tri'");
        const std::string key = Trim(text.substr(0, eq));
        const std::string value = Trim(text.substr(eq + 1));
        if (key.empty() || value.empty()) return fail("can co dang 'khoa = gia tri'");
        for (const auto& k : seenKeys) {
            if (k == key) return fail("khoa '" + key + "' bi khai bao trung trong loai '" + parsed.back().name + "'");
        }
        const std::string err = SetField(parsed.back(), key, value);
        if (!err.empty()) return fail(err);
        seenKeys.push_back(key);
    }
    if (parsed.empty()) {
        if (error) *error = "khong co loai cong trinh nao";
        return false;
    }
    types_ = std::move(parsed);
    return true;
}
bool BuildingTypeTable::LoadFromFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (error) *error = "khong mo duoc file";
        return false;
    }
    return LoadFromStream(file, error);
}
void BuildingTypeTable::LoadBuiltInDefaults() {
    types_.clear();
    BuildingType hall;
    hall.name = "Townhall";
    hall.width = 3;
    hall.height = 3;
    hall.hpMax = 800;
    hall.armor = 2;
    hall.cost = 0;
    hall.woodCost = 200;
    hall.buildTime = 40.0f;
    hall.supply = 10;
    hall.accepts = kCargoAll;
    hall.produces = { "Worker" };
    hall.ageUp = true;
    hall.extraPrerequisites = { "GovernmentCenter" };
    types_.push_back(hall);
    BuildingType house;
    house.name = "House";
    house.width = 1;
    house.height = 1;
    house.hpMax = 300;
    house.cost = 0;
    house.woodCost = 35;
    house.buildTime = 20.0f;
    house.supply = 8;
    types_.push_back(house);
    BuildingType barracks;
    barracks.name = "Barracks";
    barracks.width = 3;
    barracks.height = 2;
    barracks.hpMax = 500;
    barracks.cost = 150;
    barracks.buildTime = 30.0f;
    barracks.produces = { "Soldier" };
    barracks.prerequisites = { "StoragePit" };
    types_.push_back(barracks);
    BuildingType archery;
    archery.name = "Archery";
    archery.width = 3;
    archery.height = 2;
    archery.hpMax = 450;
    archery.cost = 150;
    archery.buildTime = 30.0f;
    archery.produces = { "Archer" };
    archery.prerequisites = { "StoragePit" };
    archery.age = 2;
    types_.push_back(archery);
    BuildingType pit;
    pit.name = "StoragePit";
    pit.title = "Storage Pit";
    pit.width = 2;
    pit.height = 2;
    pit.hpMax = 350;
    pit.cost = 0;
    pit.woodCost = 120;
    pit.buildTime = 25.0f;
    pit.accepts = kCargoGold | kCargoWood | kCargoMeat;
    types_.push_back(pit);
    BuildingType granary;
    granary.name = "Granary";
    granary.width = 2;
    granary.height = 2;
    granary.hpMax = 350;
    granary.cost = 0;
    granary.woodCost = 120;
    granary.buildTime = 25.0f;
    granary.accepts = kCargoFruit;
    types_.push_back(granary);
    BuildingType stable;
    stable.name = "Stable";
    stable.width = 3;
    stable.height = 3;
    stable.hpMax = 500;
    stable.armor = 1;
    stable.cost = 0;
    stable.woodCost = 150;
    stable.buildTime = 30.0f;
    stable.age = 2;
    types_.push_back(stable);
    BuildingType government;
    government.name = "GovernmentCenter";
    government.title = "Government Center";
    government.width = 3;
    government.height = 3;
    government.hpMax = 600;
    government.armor = 2;
    government.cost = 0;
    government.woodCost = 200;
    government.buildTime = 40.0f;
    government.age = 2;
    types_.push_back(government);
    BuildingType dock;
    dock.name = "Dock";
    dock.width = 2;
    dock.height = 2;
    dock.hpMax = 350;
    dock.armor = 1;
    dock.cost = 0;
    dock.woodCost = 100;
    dock.buildTime = 30.0f;
    dock.shore = true;
    dock.produces = { "Warship" };
    types_.push_back(dock);
}
bool BuildingTypeTable::Validate(const UnitTypeTable& units, std::string* error) const {
    for (const auto& t : types_) {
        for (const auto& name : t.produces) {
            if (units.IndexOf(name) < 0) {
                if (error) *error = "cong trinh '" + t.name + "' san xuat loai don vi khong co that: '" + name + "'";
                return false;
            }
        }
        for (const auto& name : t.prerequisites) {
            if (IndexOf(name) < 0) {
                if (error) *error = "cong trinh '" + t.name + "' can cong trinh khong co that: '" + name + "'";
                return false;
            }
        }
        for (const auto& name : t.extraPrerequisites) {
            if (IndexOf(name) < 0) {
                if (error) *error = "cong trinh '" + t.name + "' can cong trinh khong co that: '" + name + "'";
                return false;
            }
        }
    }
    return true;
}
int BuildingTypeTable::IndexOf(const std::string& name) const {
    for (size_t i = 0; i < types_.size(); ++i) {
        if (types_[i].name == name) return static_cast<int>(i);
    }
    return -1;
}
