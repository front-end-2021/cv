#include "game/Selection.h"
#include <algorithm>
#include <cmath>
#include "game/Fog.h"
#include "game/Minimap.h"
namespace {
    bool InSortedIds(const std::vector<EntityId>& ids, EntityId id) {
        return std::binary_search(ids.begin(), ids.end(), id);
    }
    bool IsSelectableUnit(const Unit& u) { return u.team == Team::Player && u.IsAlive(); }
    bool IsSelectableBuilding(const Building& b) { return b.team == Team::Player; }
    struct GroupMembers {
        std::vector<EntityId> units;
        std::vector<EntityId> buildings;
        const std::vector<EntityId>& Active() const { return units.empty() ? buildings : units; }
        bool HoldsBuildings() const { return units.empty() && !buildings.empty(); }
    };
    GroupMembers LiveMembers(const GameState& g, const std::vector<EntityId>& group) {
        GroupMembers m;
        for (EntityId id : group) {
            if (const Unit* u = g.FindUnit(id)) {
                if (IsSelectableUnit(*u)) m.units.push_back(id);
            }
            else if (const Building* b = g.FindBuilding(id)) {
                if (IsSelectableBuilding(*b)) m.buildings.push_back(id);
            }
        }
        return m;
    }
    bool IsInspectableUnit(const GameState& g, const Unit& u) {
        return u.IsAnimal() && u.IsAlive() && !u.IsGone() && IsUnitVisibleToPlayer(g, u);
    }
    bool IsInspectableResource(const GameState& g, const ResourceNode& n) {
        return !n.Depleted() && (!FogActive(g) || IsFootprintExplored(g, n.fp));
    }
    EntityId FindInspectTarget(const GameState& g, const SDL_FRect& probe) {
        const float px = probe.x + probe.w * 0.5f, py = probe.y + probe.h * 0.5f;
        const float half = kSquareSize * 0.5f;
        const Unit* bestUnit = nullptr;
        float bestDist = 0.0f;
        for (const auto& u : g.units) {
            if (!IsInspectableUnit(g, u)) continue;
            const SDL_FRect rect = { u.x - half, u.y - half, kSquareSize, kSquareSize };
            if (!SDL_HasRectIntersectionFloat(&probe, &rect)) continue;
            const float d = (u.x - px) * (u.x - px) + (u.y - py) * (u.y - py);
            if (!bestUnit || d < bestDist) { bestUnit = &u; bestDist = d; }
        }
        if (bestUnit) return bestUnit->id;
        for (const auto& n : g.resources) {
            if (!IsInspectableResource(g, n) || !IsFootprintVisible(g, n.fp)) continue;
            const SDL_FRect rect = { n.fp.left, n.fp.top, n.fp.right - n.fp.left, n.fp.bottom - n.fp.top };
            if (SDL_HasRectIntersectionFloat(&probe, &rect)) return n.id;
        }
        return kNoEntity;
    }
    void ApplySelectionBox(GameState& g) {
        SDL_FRect rect = GetNormalizedRect(g.selection.startX, g.selection.startY,
            g.selection.endX, g.selection.endY);
        const bool click = rect.w < 3.0f && rect.h < 3.0f;
        if (click) {
            rect.w = 3.0f;
            rect.h = 3.0f;
        }
        const bool additive = g.selection.additive;
        auto decide = [&](bool hit, bool wasSelected) {
            if (!additive) return hit;
            if (click) return hit ? !wasSelected : wasSelected;
            return hit || wasSelected;
        };
        const float half = kSquareSize * 0.5f;
        bool anyUnit = false;
        for (auto& u : g.units) {
            SDL_FRect unitRect = { u.x - half, u.y - half, kSquareSize, kSquareSize };
            const bool hit = SDL_HasRectIntersectionFloat(&rect, &unitRect);
            u.selected = IsSelectableUnit(u) && decide(hit, InSortedIds(g.selection.baseUnits, u.id));
            anyUnit = anyUnit || u.selected;
        }
        for (auto& b : g.buildings) {
            SDL_FRect buildingRect = { b.fp.left, b.fp.top, b.fp.right - b.fp.left, b.fp.bottom - b.fp.top };
            const bool hit = SDL_HasRectIntersectionFloat(&rect, &buildingRect);
            b.selected = !anyUnit && b.team == Team::Player && decide(hit, InSortedIds(g.selection.baseBuildings, b.id));
        }
        g.inspectedId = (click && !additive && !HasPlayerSelection(g)) ? FindInspectTarget(g, rect) : kNoEntity;
    }
    void ClearSelectionBox(SelectionBox& s) {
        s.active = false;
        s.additive = false;
        s.baseUnits.clear();
        s.baseBuildings.clear();
    }
}
SDL_FRect GetNormalizedRect(float x1, float y1, float x2, float y2) {
    SDL_FRect r;
    r.x = std::min(x1, x2);
    r.y = std::min(y1, y2);
    r.w = std::abs(x2 - x1);
    r.h = std::abs(y2 - y1);
    return r;
}
void DeselectAll(GameState& g) {
    for (auto& u : g.units) u.selected = false;
    for (auto& b : g.buildings) b.selected = false;
    g.inspectedId = kNoEntity;
}
bool HasPlayerSelection(const GameState& g) {
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) return true;
    }
    for (const auto& b : g.buildings) {
        if (b.selected && IsSelectableBuilding(b)) return true;
    }
    return false;
}
const Unit* InspectedUnit(const GameState& g) {
    if (g.inspectedId == kNoEntity || HasPlayerSelection(g)) return nullptr;
    const Unit* u = g.FindUnit(g.inspectedId);
    return (u && IsInspectableUnit(g, *u)) ? u : nullptr;
}
const ResourceNode* InspectedResource(const GameState& g) {
    if (g.inspectedId == kNoEntity || HasPlayerSelection(g)) return nullptr;
    const ResourceNode* n = g.FindResource(g.inspectedId);
    return (n && IsInspectableResource(g, *n)) ? n : nullptr;
}
void BeginSelection(GameState& g, float screenX, float screenY, bool additive) {
    ClearSelectionBox(g.selection);
    g.selection.active = true;
    g.selection.startX = screenX + g.camera.x;
    g.selection.startY = screenY + g.camera.y;
    g.selection.endX = g.selection.startX;
    g.selection.endY = g.selection.startY;
    g.selection.additive = additive;
    if (!additive) {
        DeselectAll(g);
        return;
    }
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) g.selection.baseUnits.push_back(u.id);
    }
    for (const auto& b : g.buildings) {
        if (b.selected && b.team == Team::Player) g.selection.baseBuildings.push_back(b.id);
    }
}
void EndSelection(GameState& g) {
    if (g.selection.active) ApplySelectionBox(g);
    ClearSelectionBox(g.selection);
}
void UpdateSelection(GameState& g, float mouseX, float mouseY) {
    if (!g.selection.active) return;
    g.selection.endX = mouseX + g.camera.x;
    g.selection.endY = mouseY + g.camera.y;
    ApplySelectionBox(g);
}
int SelectSameTypeOnScreen(GameState& g, float screenX, float screenY, int windowW, int windowH, bool additive) {
    const SDL_FRect probe = { screenX + g.camera.x, screenY + g.camera.y, 3.0f, 3.0f };
    const float probeX = probe.x + probe.w * 0.5f;
    const float probeY = probe.y + probe.h * 0.5f;
    const float half = kSquareSize * 0.5f;
    auto unitRect = [&](const Unit& u) { return SDL_FRect{ u.x - half, u.y - half, kSquareSize, kSquareSize }; };
    auto buildingRect = [](const Building& b) { return SDL_FRect{ b.fp.left, b.fp.top, b.fp.right - b.fp.left, b.fp.bottom - b.fp.top }; };
    const SDL_FRect view = { g.camera.x, g.camera.y + g.camera.topInset, static_cast<float>(windowW),
                             std::max(0.0f, static_cast<float>(windowH) - g.camera.bottomInset - g.camera.topInset) };
    const Unit* pickedUnit = nullptr;
    float bestDist = 0.0f;
    for (const auto& u : g.units) {
        if (!IsSelectableUnit(u)) continue;
        const SDL_FRect rect = unitRect(u);
        if (!SDL_HasRectIntersectionFloat(&probe, &rect)) continue;
        const float dist = (u.x - probeX) * (u.x - probeX) + (u.y - probeY) * (u.y - probeY);
        if (!pickedUnit || dist < bestDist) { pickedUnit = &u; bestDist = dist; }
    }
    if (pickedUnit) {
        const int typeId = pickedUnit->typeId;
        const EntityId pickedId = pickedUnit->id;
        if (!additive) DeselectAll(g);
        for (auto& b : g.buildings) b.selected = false;
        int count = 0;
        for (auto& u : g.units) {
            if (!IsSelectableUnit(u) || u.typeId != typeId) continue;
            const SDL_FRect rect = unitRect(u);
            if (u.id == pickedId || SDL_HasRectIntersectionFloat(&view, &rect)) {
                u.selected = true;
                ++count;
            }
        }
        ClearSelectionBox(g.selection);
        return count;
    }
    const Building* pickedBuilding = nullptr;
    bestDist = 0.0f;
    for (const auto& b : g.buildings) {
        if (b.team != Team::Player) continue;
        const SDL_FRect rect = buildingRect(b);
        if (!SDL_HasRectIntersectionFloat(&probe, &rect)) continue;
        const float dx = b.fp.CenterX() - probeX, dy = b.fp.CenterY() - probeY;
        const float dist = dx * dx + dy * dy;
        if (!pickedBuilding || dist < bestDist) { pickedBuilding = &b; bestDist = dist; }
    }
    if (!pickedBuilding) return 0;
    if (additive) {
        for (const auto& u : g.units) {
            if (u.selected && IsSelectableUnit(u)) return 0;
        }
    }
    const int typeId = pickedBuilding->typeId;
    const EntityId pickedId = pickedBuilding->id;
    if (!additive) DeselectAll(g);
    int count = 0;
    for (auto& b : g.buildings) {
        if (b.team != Team::Player || b.typeId != typeId) continue;
        const SDL_FRect rect = buildingRect(b);
        if (b.id == pickedId || SDL_HasRectIntersectionFloat(&view, &rect)) {
            b.selected = true;
            ++count;
        }
    }
    ClearSelectionBox(g.selection);
    return count;
}
bool SelectOnlyUnit(GameState& g, EntityId id) {
    const Unit* u = g.FindUnit(id);
    if (!u || !IsSelectableUnit(*u)) return false;
    DeselectAll(g);
    g.FindUnit(id)->selected = true;
    return true;
}
void RemoveUnitFromSelection(GameState& g, EntityId id) {
    if (Unit* u = g.FindUnit(id)) u->selected = false;
}
int SaveControlGroup(GameState& g, int number) {
    if (number < 1 || number > kControlGroupCount) return 0;
    std::vector<EntityId> ids;
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) ids.push_back(u.id);
    }
    if (ids.empty()) {
        for (const auto& b : g.buildings) {
            if (b.selected && IsSelectableBuilding(b)) ids.push_back(b.id);
        }
    }
    if (ids.empty()) return 0;
    const int saved = static_cast<int>(ids.size());
    g.controlGroups[static_cast<size_t>(number - 1)] = std::move(ids);
    return saved;
}
int RecallControlGroup(GameState& g, int number) {
    if (number < 1 || number > kControlGroupCount) return 0;
    std::vector<EntityId>& group = g.controlGroups[static_cast<size_t>(number - 1)];
    group.erase(std::remove_if(group.begin(), group.end(), [&](EntityId id) {
        if (const Unit* u = g.FindUnit(id)) return !IsSelectableUnit(*u);
        if (const Building* b = g.FindBuilding(id)) return !IsSelectableBuilding(*b);
        return true;
    }), group.end());
    if (group.empty()) return 0;
    const GroupMembers members = LiveMembers(g, group);
    ClearSelectionBox(g.selection);
    DeselectAll(g);
    if (members.HoldsBuildings()) {
        for (EntityId id : members.buildings) g.FindBuilding(id)->selected = true;
    }
    else {
        for (EntityId id : members.units) g.FindUnit(id)->selected = true;
    }
    return static_cast<int>(members.Active().size());
}
int ControlGroupSize(const GameState& g, int number) {
    if (number < 1 || number > kControlGroupCount) return 0;
    return static_cast<int>(LiveMembers(g, g.controlGroups[static_cast<size_t>(number - 1)]).Active().size());
}
bool ControlGroupHoldsBuildings(const GameState& g, int number) {
    if (number < 1 || number > kControlGroupCount) return false;
    return LiveMembers(g, g.controlGroups[static_cast<size_t>(number - 1)]).HoldsBuildings();
}
bool IsControlGroupSelected(const GameState& g, int number) {
    if (number < 1 || number > kControlGroupCount) return false;
    const GroupMembers members = LiveMembers(g, g.controlGroups[static_cast<size_t>(number - 1)]);
    const int size = static_cast<int>(members.Active().size());
    if (size == 0) return false;
    int selectedUnits = 0, selectedBuildings = 0, inGroupSelected = 0;
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) ++selectedUnits;
    }
    for (const auto& b : g.buildings) {
        if (b.selected && IsSelectableBuilding(b)) ++selectedBuildings;
    }
    if (members.HoldsBuildings()) {
        for (EntityId id : members.buildings) {
            if (g.FindBuilding(id)->selected) ++inGroupSelected;
        }
        return selectedUnits == 0 && selectedBuildings == size && inGroupSelected == size;
    }
    for (EntityId id : members.units) {
        if (g.FindUnit(id)->selected) ++inGroupSelected;
    }
    return selectedUnits == size && inGroupSelected == size;
}
void FocusCameraOnSelection(GameState& g, int windowW, int windowH) {
    const Entity* focus = nullptr;
    auto pick = [&](auto& list, auto pred) {
        if (focus == nullptr) for (const auto& e : list) {
            if (!focus && pred(e)) focus = &e;
        }
    };
    pick(g.units, [](const Unit& u) { return u.selected; });
    pick(g.buildings, [](const Building& b) { return b.selected; });
    if (!focus) return;
    CenterCameraOn(g, focus->x, focus->y, windowW, windowH);
}
const Building* FindMainBase(const GameState& g) {
    const Building* best = nullptr;
    int bestRank = 0;
    for (const auto& b : g.buildings) {
        if (b.team != Team::Player || b.accepts != kCargoAll) continue;
        const int rank = (b.complete ? 0 : 2) + (b.producesUnits ? 0 : 1);
        if (!best || rank < bestRank) { best = &b; bestRank = rank; }
    }
    return best;
}
const Building* SelectNextTownhall(GameState& g) {
    const int townhallType = g.buildingTypes.IndexOf("Townhall");
    if (townhallType < 0) return nullptr;
    std::vector<EntityId> halls;
    for (const auto& b : g.buildings) {
        if (b.team == Team::Player && b.complete && b.typeId == townhallType) halls.push_back(b.id);
    }
    if (halls.empty()) return nullptr;
    std::sort(halls.begin(), halls.end(), [](EntityId a, EntityId b) { return a > b; });
    EntityId current = kNoEntity;
    int selectedBuildings = 0;
    bool anyUnit = false;
    for (const auto& u : g.units) anyUnit = anyUnit || (u.selected && IsSelectableUnit(u));
    for (const auto& b : g.buildings) {
        if (!b.selected || !IsSelectableBuilding(b)) continue;
        ++selectedBuildings;
        current = b.id;
    }
    EntityId next = halls.front();
    if (!anyUnit && selectedBuildings == 1) {
        auto it = std::find(halls.begin(), halls.end(), current);
        if (it != halls.end() && it + 1 != halls.end()) next = *(it + 1);
    }
    ClearSelectionBox(g.selection);
    DeselectAll(g);
    Building* chosen = g.FindBuilding(next);
    chosen->selected = true;
    return chosen;
}
const Building* SelectNextBuildingOfSameType(GameState& g) {
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) return nullptr;
    }
    const Building* anchor = nullptr;
    for (const auto& b : g.buildings) {
        if (b.selected && IsSelectableBuilding(b) && (!anchor || b.id < anchor->id)) anchor = &b;
    }
    if (!anchor) return nullptr;
    const int type = anchor->typeId;
    const EntityId current = anchor->id;
    EntityId below = kNoEntity, largest = kNoEntity;
    for (const auto& b : g.buildings) {
        if (!IsSelectableBuilding(b) || b.typeId != type) continue;
        if (b.id < current && (below == kNoEntity || b.id > below)) below = b.id;
        if (largest == kNoEntity || b.id > largest) largest = b.id;
    }
    const EntityId next = below != kNoEntity ? below : largest;
    ClearSelectionBox(g.selection);
    DeselectAll(g);
    Building* chosen = g.FindBuilding(next);
    chosen->selected = true;
    return chosen;
}
bool FocusCameraOnMainBase(GameState& g, int windowW, int windowH) {
    const Building* base = FindMainBase(g);
    if (!base) return false;
    CenterCameraOn(g, base->x, base->y, windowW, windowH);
    return true;
}
