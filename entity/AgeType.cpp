#include "AgeType.h"
#include <fstream>
#include <istream>
#include <sstream>
#include "BuildingType.h"
#include "DataParse.h"
namespace {
    using dataparse::ParseBool;
    using dataparse::ParseFloat;
    using dataparse::ParseInt;
    using dataparse::Trim;
    std::string SetField(AgeLevel& a, const std::string& key, const std::string& value) {
        constexpr int kBig = 2000000000;
        auto setInt = [&](int& field, int minValue) -> std::string {
            int v = 0;
            if (!ParseInt(value, v)) return "gia tri cua '" + key + "' phai la so nguyen";
            if (v < minValue || v > kBig) return "'" + key + "' phai >= " + std::to_string(minValue);
            field = v;
            return "";
        };
        if (key == "food") return setInt(a.food, 0);
        if (key == "gold") return setInt(a.gold, 0);
        if (key == "wood") return setInt(a.wood, 0);
        if (key == "count") return setInt(a.requireCount, 0);
        if (key == "title") { a.title = value; return ""; }
        if (key == "time") {
            float v = 0.0f;
            if (!ParseFloat(value, v)) return "gia tri cua 'time' phai la so";
            if (!(v > 0.0f)) return "'time' phai > 0";
            a.time = v;
            return "";
        }
        if (key == "locked") {
            bool b = false;
            if (!ParseBool(value, b)) return "gia tri cua 'locked' phai la 1/0 (hoac true/false)";
            a.locked = b;
            return "";
        }
        if (key == "requires") {
            std::string spaced = value;
            for (char& c : spaced) if (c == ',') c = ' ';
            std::istringstream is(spaced);
            std::string name;
            std::vector<std::string> names;
            while (is >> name) {
                for (const auto& n : names) if (n == name) return "'requires' bi ghi trung '" + name + "'";
                names.push_back(name);
            }
            if (names.empty()) return "'requires' khong co ten nao";
            a.counted = std::move(names);
            return "";
        }
        return "khoa khong ro: '" + key + "'";
    }
    // "[Age2]" -> 2; 0 nếu sai dạng.
    int ParseHeader(const std::string& name) {
        if (name.size() < 4 || name.compare(0, 3, "Age") != 0) return 0;
        int n = 0;
        if (!ParseInt(name.substr(3), n)) return 0;
        return n;
    }
}
bool AgeTable::LoadFromStream(std::istream& in, std::string* error) {
    std::vector<AgeLevel> parsed;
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
            const int n = ParseHeader(name);
            if (n <= kFirstAge || n > kMaxAge) {
                return fail("ten doi phai la [Age2]..[Age" + std::to_string(kMaxAge) + "], gap '" + name + "'");
            }
            for (const auto& a : parsed) {
                if (a.number == n) return fail("doi '" + name + "' bi khai bao trung");
            }
            AgeLevel a;
            a.number = n;
            parsed.push_back(a);
            seenKeys.clear();
            continue;
        }
        if (parsed.empty()) return fail("khoa nam ngoai [AgeN]");
        const auto eq = text.find('=');
        if (eq == std::string::npos) return fail("can co dang 'khoa = gia tri'");
        const std::string key = Trim(text.substr(0, eq));
        const std::string value = Trim(text.substr(eq + 1));
        if (key.empty() || value.empty()) return fail("can co dang 'khoa = gia tri'");
        for (const auto& k : seenKeys) {
            if (k == key) return fail("khoa '" + key + "' bi khai bao trung");
        }
        const std::string err = SetField(parsed.back(), key, value);
        if (!err.empty()) return fail(err);
        seenKeys.push_back(key);
    }
    for (const auto& a : parsed) {
        if (a.requireCount > static_cast<int>(a.counted.size())) {
            if (error) *error = "Age" + std::to_string(a.number) + ": 'count' lon hon so loai trong 'requires'";
            return false;
        }
    }
    if (parsed.empty()) {
        if (error) *error = "khong co doi nao";
        return false;
    }
    levels_ = std::move(parsed);
    return true;
}
bool AgeTable::LoadFromFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (error) *error = "khong mo duoc file";
        return false;
    }
    return LoadFromStream(file, error);
}
void AgeTable::LoadBuiltInDefaults() {
    levels_.clear();
    AgeLevel two;
    two.number = 2;
    two.food = 500;
    two.time = 60.0f;
    two.counted = { "StoragePit", "Barracks", "Granary" };
    two.requireCount = 2;
    levels_.push_back(two);
    for (int n = 3; n <= kMaxAge; ++n) {
        AgeLevel a;
        a.number = n;
        a.locked = true;
        levels_.push_back(a);
    }
}
bool AgeTable::Validate(const BuildingTypeTable& buildings, std::string* error) const {
    for (const auto& a : levels_) {
        for (const auto& name : a.counted) {
            if (buildings.IndexOf(name) < 0) {
                if (error) *error = "Age" + std::to_string(a.number) + " can cong trinh khong co that: '" + name + "'";
                return false;
            }
        }
    }
    for (const auto& t : buildings.All()) {
        if (t.age < kFirstAge || t.age > kMaxAge) {
            if (error) *error = "cong trinh '" + t.name + "' co 'age' ngoai khoang 1.." + std::to_string(kMaxAge);
            return false;
        }
    }
    return true;
}
const AgeLevel* AgeTable::Find(int number) const {
    for (const auto& a : levels_) {
        if (a.number == number) return &a;
    }
    return nullptr;
}
std::string AgeTable::Title(int number) const {
    const AgeLevel* a = Find(number);
    if (a && !a->title.empty()) return a->title;
    return "Age " + std::to_string(number);
}
