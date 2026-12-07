#include "UnitType.h"
#include <SDL3/SDL.h>
#include <climits>
#include <cmath>
#include <fstream>
#include <istream>
#include <limits>
#include <sstream>
#include "DataParse.h"

namespace {
    using dataparse::ParseFloat;
    using dataparse::ParseInt;
    using dataparse::Trim;

    // Tien to cua cac khoa clip animation trong Data/units.txt.
    struct ClipKey { const char* name; UnitState state; };
    const ClipKey kClipKeys[] = {
        { "idle",   UnitState::Idle },
        { "walk",   UnitState::Walk },
        { "attack", UnitState::Attack },
        { "dead",   UnitState::Dead },
    };

    // Gán `value` cho khóa `key` của `t`. Trả về chuỗi lỗi (rỗng nếu thành công).
    std::string SetField(UnitType& t, const std::string& key, const std::string& value) {
        auto setInt = [&](int& field, int minValue, int maxValue = INT_MAX) -> std::string {
            int v = 0;
            if (!ParseInt(value, v)) return "gia tri cua '" + key + "' phai la so nguyen";
            if (v < minValue) return "'" + key + "' phai >= " + std::to_string(minValue);
            if (v > maxValue) return "'" + key + "' phai <= " + std::to_string(maxValue);
            field = v;
            return "";
            };
        auto setFloat = [&](float& field, float minValue, bool strictlyAbove, float maxValue = std::numeric_limits<float>::infinity()) -> std::string {
            float v = 0.0f;
            if (!ParseFloat(value, v)) return "gia tri cua '" + key + "' phai la so";
            if (strictlyAbove ? !(v > minValue) : (v < minValue)) {
                return "'" + key + "' phai " + (strictlyAbove ? "> " : ">= ") + std::to_string(static_cast<int>(minValue));
            }
            if (v > maxValue) return "'" + key + "' phai <= " + std::to_string(static_cast<int>(maxValue));
            field = v;
            return "";
            };
        if (key == "hp")       return setInt(t.hpMax, 1);
        if (key == "armor")    return setInt(t.armor, 0);
        if (key == "shield")   return setInt(t.shield, 0);
        if (key == "damage")   return setInt(t.damage, 0);
        if (key == "cooldown") return setFloat(t.cooldown, 0.0f, true);
        if (key == "range")    return setFloat(t.range, 0.0f, false);
        if (key == "speed")    return setFloat(t.moveSpeed, 0.0f, false);
        if (key == "aggro")    return setFloat(t.aggroRange, 0.0f, false);
        if (key == "vision")   return setFloat(t.vision, 0.0f, false);
        if (key == "hitbox")   return setFloat(t.hitSize, 0.0f, true, kSquareSize); // > 0 và không lớn hơn ô vẽ
        if (key == "cost")       return setInt(t.cost, 0);
        if (key == "woodcost")   return setInt(t.woodCost, 0);
        if (key == "foodcost")   return setInt(t.foodCost, 0);
        if (key == "supply")     return setInt(t.supply, 0);
        if (key == "traintime")  return setFloat(t.trainTime, 0.0f, true);
        if (key == "buildspeed") return setInt(t.buildSpeed, 0);
        if (key == "carry")      return setInt(t.carry, 1);
        if (key == "projectile") return setFloat(t.projectileSpeed, 0.0f, false);
        if (key == "food")       return setInt(t.food, 0);
        if (key == "decay")      return setFloat(t.foodDecay, 0.0f, false);
        if (key == "temper") {
            if (value == "normal") { t.temper = Temper::Normal; return ""; }
            if (value == "flee") { t.temper = Temper::Flee; return ""; }
            if (value == "defend") { t.temper = Temper::Defend; return ""; }
            return "'temper' phai la normal, flee hoac defend";
        }
        if (key == "color") {
            // "r, g, b" (moi so 0..255), cach nhau bang dau phay hoac khoang trang
            std::string text = value;
            for (char& ch : text) if (ch == ',') ch = ' ';
            std::istringstream parts(text);
            std::string a, b, c, extra;
            int rgb[3] = { 0, 0, 0 };
            if (!(parts >> a >> b >> c) || (parts >> extra) || !ParseInt(a, rgb[0]) || !ParseInt(b, rgb[1]) || !ParseInt(c, rgb[2])) {
                return "'color' can 3 so nguyen r, g, b";
            }
            for (int v : rgb) if (v < 0 || v > 255) return "'color': moi so phai trong 0..255";
            t.hasColor = true;
            t.colorR = static_cast<std::uint8_t>(rgb[0]);
            t.colorG = static_cast<std::uint8_t>(rgb[1]);
            t.colorB = static_cast<std::uint8_t>(rgb[2]);
            return "";
        }

        // Clip animation: "<trang thai>.<truong>". Chi co khung / toc do cho moi trang thai; "hit" chi danh cho Attack
        // (cac clip khac khong gay sat thuong). Viec clip co lap hay khong la logic game nen khong chinh o day.
        const auto dot = key.find('.');
        if (dot != std::string::npos) {
            const std::string stateName = key.substr(0, dot);
            const std::string field = key.substr(dot + 1);
            for (const ClipKey& ck : kClipKeys) {
                if (stateName != ck.name) continue;
                AnimClip& clip = t.clips[ck.state];
                if (field == "frames") return setInt(clip.frameCount, 1, kMaxClipFrames);
                if (field == "fps")    return setFloat(clip.fps, 0.0f, true, kMaxClipFps);
                if (field == "hit" && ck.state == UnitState::Attack) return setInt(clip.hitFrame, 0, kMaxClipFrames - 1);
            }
        }
        return "khoa khong ro: '" + key + "'";
    }

    // Kiem tra cheo giua cac khoa cua MOT loai (khong the kiem luc doc tung dong vi khoa co the ghi theo thu tu bat ky).
    // Tra ve chuoi loi (rong neu hop le).
    std::string ValidateClips(const UnitType& t) {
        const AnimClip& attack = t.clips[UnitState::Attack];
        // Khung tinh sat thuong nam ngoai clip thi don danh khong bao gio trung: linh dung vung vay ma khong gay sat thuong.
        if (attack.hitFrame >= attack.frameCount) {
            return "loai '" + t.name + "': attack.hit = " + std::to_string(attack.hitFrame) +
                " phai < attack.frames = " + std::to_string(attack.frameCount) +
                " (khong ghi attack.hit thi mac dinh la " + std::to_string(ClipSet{}[UnitState::Attack].hitFrame) + ")";
        }
        return "";
    }
}

bool UnitTypeTable::LoadFromStream(std::istream& in, std::string* error) {
    std::vector<UnitType> parsed;
    std::vector<std::string> seenKeys; // các khóa đã gặp trong loại hiện tại (chặn khai báo trùng)
    std::string line;
    int lineNo = 0;
    int blockLine = 0; // dong chua [TenLoai] cua loai dang doc

    auto failAt = [&](int at, const std::string& why) {
        if (error) *error = "dong " + std::to_string(at) + ": " + why;
        return false;
        };
    auto fail = [&](const std::string& why) { return failAt(lineNo, why); };

    while (std::getline(in, line)) {
        ++lineNo;
        const std::string text = Trim(line);
        if (text.empty() || text[0] == '#') continue;

        if (text[0] == '[') {
            if (text.back() != ']') return fail("thieu dau ']'");
            const std::string name = Trim(text.substr(1, text.size() - 2));
            if (name.empty()) return fail("ten loai don vi rong");
            if (name.find_first_of(" \t") != std::string::npos) return fail("ten loai '" + name + "' khong duoc chua khoang trang");
            for (const auto& t : parsed) {
                if (t.name == name) return fail("loai '" + name + "' bi khai bao trung");
            }
            if (!parsed.empty()) {
                const std::string clipErr = ValidateClips(parsed.back());
                if (!clipErr.empty()) return failAt(blockLine, clipErr);
            }
            UnitType t;
            t.name = name;
            parsed.push_back(t);
            blockLine = lineNo;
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
        if (error) *error = "khong co loai don vi nao";
        return false;
    }
    const std::string clipErr = ValidateClips(parsed.back()); // loai cuoi cung chua duoc dong boi [TenLoai] ke tiep
    if (!clipErr.empty()) return failAt(blockLine, clipErr);
    types_ = std::move(parsed);
    return true;
}

bool UnitTypeTable::LoadFromFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (error) *error = "khong mo duoc file";
        return false;
    }
    return LoadFromStream(file, error);
}

void UnitTypeTable::LoadBuiltInDefaults() {
    types_.clear();
    UnitType soldier;
    soldier.name = "Soldier";
    soldier.cost = 3;
    soldier.foodCost = 30;
    soldier.woodCost = 30;
    soldier.trainTime = 12.0f;
    types_.push_back(soldier);

    UnitType grunt; // trâu hơn nhưng yếu và chậm hơn
    grunt.name = "Grunt";
    grunt.hpMax = 120;
    grunt.damage = 8;
    grunt.cooldown = 1.2f;
    grunt.moveSpeed = 220.0f;
    grunt.cost = 50;
    grunt.trainTime = 12.0f;
    types_.push_back(grunt);

    UnitType worker; // thợ: yếu, không tự đánh ai, đào và xây được
    worker.name = "Worker";
    worker.hpMax = 60;
    worker.armor = 0;
    worker.damage = 4;
    worker.cooldown = 1.5f;
    worker.moveSpeed = 260.0f;
    worker.aggroRange = 0.0f;
    worker.cost = 3;
    worker.foodCost = 30;
    worker.trainTime = 8.0f;
    worker.buildSpeed = 100;
    worker.carry = 10;
    types_.push_back(worker);

    UnitType archer; // cung thủ: đánh xa bằng tên bay, máu mỏng, phải đứng yên mới bắn
    archer.name = "Archer";
    archer.hpMax = 70;
    archer.armor = 0;
    archer.damage = 9;
    archer.cooldown = 1.4f;
    archer.range = 160.0f;
    archer.moveSpeed = 270.0f;
    archer.aggroRange = 224.0f;
    archer.vision = 352.0f;
    archer.projectileSpeed = 520.0f;
    archer.cost = 3;
    archer.foodCost = 30;
    archer.woodCost = 30;
    archer.trainTime = 14.0f;
    types_.push_back(archer);

    // ---- Thú hoang (phe Neutral, đặt bằng @animal trong file map; xem game/Wildlife.h) ----
    auto animal = [](const char* name, int hp, int armor, int damage, float cooldown, float speed, float aggro,
        int food, Temper temper, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
            UnitType t;
            t.name = name;
            t.hpMax = hp;
            t.armor = armor;
            t.damage = damage;
            t.cooldown = cooldown;
            t.moveSpeed = speed;
            t.aggroRange = aggro;
            t.vision = 288.0f;
            t.cost = 0;
            t.supply = 0;
            t.food = food;
            t.foodDecay = 0.5f;
            t.temper = temper;
            t.hasColor = true;
            t.colorR = r; t.colorG = g; t.colorB = b;
            return t;
        };
    types_.push_back(animal("Deer", 40, 0, 0, 1.0f, 200.0f, 0.0f, 250, Temper::Flee, 165, 115, 65));        // nai: hiền, bị đánh thì chạy
    types_.push_back(animal("Lion", 90, 0, 10, 1.0f, 290.0f, 192.0f, 100, Temper::Normal, 215, 120, 30));   // sư tử: tự săn mọi phe
    types_.push_back(animal("Elephant", 400, 2, 25, 2.0f, 150.0f, 0.0f, 500, Temper::Defend, 120, 125, 135)); // voi: trâu, chậm, chỉ đánh trả
}

int UnitTypeTable::IndexOf(const std::string& name) const {
    for (size_t i = 0; i < types_.size(); ++i) {
        if (types_[i].name == name) return static_cast<int>(i);
    }
    return -1;
}

int UnitTypeTable::DefaultIndexFor(Team team) const {
    if (types_.empty()) return -1;
    const int idx = IndexOf(DefaultTypeName(team));
    return idx >= 0 ? idx : 0;
}
