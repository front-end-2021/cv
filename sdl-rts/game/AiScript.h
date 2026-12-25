#pragma once
#include <iosfwd>
#include <string>
#include <vector>
#include "Common.h"
#include "entity/NationBonus.h"
class UnitTypeTable;
class BuildingTypeTable;
enum class AiAction { Train, Build, AgeUp, Gather, Attack };
struct AiTask {
    float time = 0.0f;
    AiAction action = AiAction::Train;
    std::string type;
    int count = 0;
    int share[kResourceKindCount] = {};
    int line = 0;
};
// Kich ban choi va diem manh cua mot nuoc (Data/ai/<Nuoc>.txt).
struct AiScript {
    std::string name;
    std::string title;
    int defenders = 2;
    int maxPop = 40;
    int builders = 2;
    bool autoHouse = true;
    float attackRepeat = 180.0f;
    int attackGrow = 2;
    NationBonus bonus;
    std::vector<AiTask> tasks;
    const std::string& DisplayName() const { return title.empty() ? name : title; }
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool Validate(const UnitTypeTable& units, const BuildingTypeTable& buildings, std::string* error = nullptr) const;
};
AiScript BuiltInAiScript();
// Doc moi file .txt trong thu muc (ten file = ten nuoc), bo qua file loi. errors: moi file loi mot dong.
std::vector<AiScript> LoadAiScripts(const std::string& directory, const UnitTypeTable& units,
    const BuildingTypeTable& buildings, std::vector<std::string>* errors = nullptr);
