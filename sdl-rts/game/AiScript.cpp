#include "game/AiScript.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "DataParse.h"
#include "entity/AgeType.h"
#include "entity/BuildingType.h"
#include "entity/UnitType.h"
namespace {
    using dataparse::ParseBool;
    using dataparse::ParseInt;
    using dataparse::Trim;
    // "90" (giay) hoac "1:30" (phut:giay).
    bool ParseTime(const std::string& text, float& out) {
        const auto colon = text.find(':');
        int minutes = 0, seconds = 0;
        if (colon == std::string::npos) {
            if (!ParseInt(text, seconds) || seconds < 0) return false;
        }
        else {
            if (!ParseInt(text.substr(0, colon), minutes) || !ParseInt(text.substr(colon + 1), seconds)) return false;
            if (minutes < 0 || minutes > 100000 || seconds < 0 || seconds > 59) return false;
        }
        out = static_cast<float>(minutes) * 60.0f + static_cast<float>(seconds);
        return true;
    }
    std::string ParseShares(const std::vector<std::string>& args, AiTask& task) {
        static const char* const kNames[kResourceKindCount] = { "gold", "wood", "food", "stone" };
        bool seen[kResourceKindCount] = {};
        int total = 0;
        for (const auto& arg : args) {
            const auto eq = arg.find('=');
            const std::string key = arg.substr(0, eq);
            int kind = 0;
            while (kind < kResourceKindCount && key != kNames[kind]) ++kind;
            if (eq == std::string::npos || kind == kResourceKindCount) return "gather can dang 'food=60 wood=30 gold=10 stone=0'";
            if (seen[kind]) return "gather ghi trung '" + key + "'";
            seen[kind] = true;
            int v = 0;
            if (!ParseInt(arg.substr(eq + 1), v) || v < 0 || v > 100) return "ti le '" + key + "' phai la so nguyen 0..100";
            task.share[kind] = v;
            total += v;
        }
        return total > 0 ? "" : "gather can it nhat mot ti le > 0";
    }
    std::string ParseTask(const std::string& text, AiTask& task) {
        std::istringstream is(text);
        std::string time, action;
        std::vector<std::string> args;
        is >> time >> action;
        for (std::string a; is >> a;) args.push_back(a);
        if (!ParseTime(time, task.time)) return "thoi gian '" + time + "' phai co dang phut:giay hoac so giay";
        auto count = [&](const std::string& s, int lo, int hi) { return ParseInt(s, task.count) && task.count >= lo && task.count <= hi; };
        if (action == "train" || action == "build") {
            task.action = action == "train" ? AiAction::Train : AiAction::Build;
            if (args.size() != 2 || !count(args[1], 1, 500)) return "can '" + action + " <Loai> <tong so>'";
            task.type = args[0];
            return "";
        }
        if (action == "ageup") {
            task.action = AiAction::AgeUp;
            if (args.size() != 1 || !count(args[0], kFirstAge + 1, kMaxAge)) return "can 'ageup <doi 2..5>'";
            return "";
        }
        if (action == "attack") {
            task.action = AiAction::Attack;
            if (args.size() != 1 || !count(args[0], 1, 500)) return "can 'attack <so linh>'";
            return "";
        }
        if (action == "gather") {
            task.action = AiAction::Gather;
            return ParseShares(args, task);
        }
        return "nhiem vu khong ro: '" + action + "'";
    }
    std::string SetField(AiScript& s, const std::string& key, const std::string& value) {
        auto setInt = [&](int& field, int lo, int hi) -> std::string {
            int v = 0;
            if (!ParseInt(value, v) || v < lo || v > hi) return "'" + key + "' phai la so nguyen " + std::to_string(lo) + ".." + std::to_string(hi);
            field = v;
            return "";
        };
        if (key == "title") { s.title = value; return ""; }
        if (key == "defenders") return setInt(s.defenders, 0, 500);
        if (key == "maxpop") return setInt(s.maxPop, 1, 500);
        if (key == "builders") return setInt(s.builders, 1, 10);
        if (key == "attackgrow") return setInt(s.attackGrow, 0, 100);
        if (key == "attackrepeat") return ParseTime(value, s.attackRepeat) ? "" : "'attackrepeat' phai co dang phut:giay hoac so giay";
        if (key == "autohouse") return ParseBool(value, s.autoHouse) ? "" : "'autohouse' phai la 1/0";
        if (key.rfind("bonus.", 0) == 0) {
            if (int* field = FindBonusField(s.bonus, key.substr(6))) return setInt(*field, 0, kMaxBonusPercent);
        }
        return "khoa khong ro: '" + key + "'";
    }
}
bool AiScript::LoadFromStream(std::istream& in, std::string* error) {
    AiScript parsed;
    parsed.name = name;
    std::vector<std::string> seenKeys;
    std::string line;
    int lineNo = 0;
    auto fail = [&](const std::string& why) {
        if (error) *error = "dong " + std::to_string(lineNo) + ": " + why;
        return false;
    };
    while (std::getline(in, line)) {
        ++lineNo;
        const std::string text = Trim(line.substr(0, line.find('#')));
        if (text.empty()) continue;
        if (std::isdigit(static_cast<unsigned char>(text[0]))) {
            AiTask task;
            task.line = lineNo;
            const std::string err = ParseTask(text, task);
            if (!err.empty()) return fail(err);
            if (!parsed.tasks.empty() && task.time < parsed.tasks.back().time) return fail("cac nhiem vu phai xep theo thoi gian tang dan");
            parsed.tasks.push_back(std::move(task));
            continue;
        }
        const auto eq = text.find('=');
        const std::string key = Trim(text.substr(0, eq));
        const std::string value = eq == std::string::npos ? "" : Trim(text.substr(eq + 1));
        if (key.empty() || value.empty()) return fail("can co dang 'khoa = gia tri' hoac '<thoi gian> <nhiem vu> ...'");
        if (std::find(seenKeys.begin(), seenKeys.end(), key) != seenKeys.end()) return fail("khoa '" + key + "' bi khai bao trung");
        seenKeys.push_back(key);
        const std::string err = SetField(parsed, key, value);
        if (!err.empty()) return fail(err);
    }
    if (parsed.tasks.empty()) {
        if (error) *error = "khong co nhiem vu nao";
        return false;
    }
    *this = std::move(parsed);
    return true;
}
bool AiScript::LoadFromFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (error) *error = "khong mo duoc file";
        return false;
    }
    return LoadFromStream(file, error);
}
bool AiScript::Validate(const UnitTypeTable& units, const BuildingTypeTable& buildings, std::string* error) const {
    for (const auto& t : tasks) {
        std::string why;
        if (t.action == AiAction::Build && buildings.IndexOf(t.type) < 0) why = "khong co cong trinh '" + t.type + "'";
        if (t.action == AiAction::Train) {
            const bool produced = std::any_of(buildings.All().begin(), buildings.All().end(), [&](const BuildingType& b) {
                return std::find(b.produces.begin(), b.produces.end(), t.type) != b.produces.end();
            });
            if (units.IndexOf(t.type) < 0) why = "khong co don vi '" + t.type + "'";
            else if (!produced) why = "khong cong trinh nao huan luyen '" + t.type + "'";
        }
        if (why.empty()) continue;
        if (error) *error = "dong " + std::to_string(t.line) + ": " + why;
        return false;
    }
    return true;
}
AiScript BuiltInAiScript() {
    std::istringstream in(
        "title = Default\n"
        "0:00 gather food=60 wood=30 gold=10\n"
        "0:00 train Worker 7\n"
        "0:30 build House 1\n"
        "1:00 build StoragePit 1\n"
        "2:00 build Barracks 1\n"
        "2:30 train Soldier 4\n"
        "4:00 ageup 2\n"
        "5:00 build Archery 1\n"
        "5:00 train Soldier 8\n"
        "5:30 train Archer 6\n"
        "7:00 attack 6\n");
    AiScript s;
    s.name = "Default";
    s.LoadFromStream(in);
    return s;
}
std::vector<AiScript> LoadAiScripts(const std::string& directory, const UnitTypeTable& units,
    const BuildingTypeTable& buildings, std::vector<std::string>* errors) {
    namespace fs = std::filesystem;
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".txt") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    std::vector<AiScript> scripts;
    for (const auto& path : files) {
        AiScript s;
        s.name = path.stem().string();
        std::string why;
        if (s.LoadFromFile(path.string(), &why) && s.Validate(units, buildings, &why)) scripts.push_back(std::move(s));
        else if (errors) errors->push_back(path.filename().string() + ": " + why);
    }
    return scripts;
}
