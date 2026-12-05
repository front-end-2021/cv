#include "game/Selection.h"
#include <algorithm>
#include <cmath>
#include "game/Minimap.h"

namespace {
    // ids tăng dần (ta luôn duyệt g.units / g.buildings theo thứ tự id) nên tìm nhị phân được.
    bool InSortedIds(const std::vector<EntityId>& ids, EntityId id) {
        return std::binary_search(ids.begin(), ids.end(), id);
    }

    bool IsSelectableUnit(const Unit& u) { return u.team == Team::Player && u.IsAlive(); }
    bool IsSelectableBuilding(const Building& b) { return b.team == Team::Player; }

    // Thành viên còn hiệu lực của một nhóm điều khiển, tách theo loại (id tăng dần vì nhóm luôn được lưu theo thứ tự đó).
    struct GroupMembers {
        std::vector<EntityId> units;       // lính phe ta còn sống
        std::vector<EntityId> buildings;   // công trình phe ta còn đứng
        // Phần thực sự thuộc nhóm: lính thắng công trình (nhóm do SaveControlGroup tạo ra thì chỉ có một trong hai).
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

    // Tính lại vùng chọn từ khung kéo hiện tại (và vùng chọn cũ nếu đang cộng thêm bằng Shift).
    void ApplySelectionBox(GameState& g) {
        SDL_FRect rect = GetNormalizedRect(g.selection.startX, g.selection.startY,
            g.selection.endX, g.selection.endY);
        const bool click = rect.w < 3.0f && rect.h < 3.0f; // bấm đơn lẻ, chưa kéo
        if (click) {
            rect.w = 3.0f;
            rect.h = 3.0f;
        }
        const bool additive = g.selection.additive;
        // `hit`: trúng khung kéo; `wasSelected`: đã được chọn từ trước khi bắt đầu kéo (chỉ có nghĩa khi cộng thêm).
        auto decide = [&](bool hit, bool wasSelected) {
            if (!additive) return hit;
            if (click) return hit ? !wasSelected : wasSelected; // Shift + bấm: đảo chọn thứ dưới con trỏ
            return hit || wasSelected;                            // Shift + kéo: cộng thêm
        };

        // Chỉ chọn được lính phe ta còn sống.
        const float half = kSquareSize * 0.5f;
        bool anyUnit = false;
        for (auto& u : g.units) {
            SDL_FRect unitRect = { u.x - half, u.y - half, kSquareSize, kSquareSize };
            const bool hit = SDL_HasRectIntersectionFloat(&rect, &unitRect);
            u.selected = IsSelectableUnit(u) && decide(hit, InSortedIds(g.selection.baseUnits, u.id));
            anyUnit = anyUnit || u.selected;
        }

        // Công trình phe ta chỉ được chọn khi không có lính nào được chọn (lính được ưu tiên, như các game RTS khác).
        for (auto& b : g.buildings) {
            SDL_FRect buildingRect = { b.fp.left, b.fp.top, b.fp.right - b.fp.left, b.fp.bottom - b.fp.top };
            const bool hit = SDL_HasRectIntersectionFloat(&rect, &buildingRect);
            b.selected = !anyUnit && b.team == Team::Player && decide(hit, InSortedIds(g.selection.baseBuildings, b.id));
        }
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
    if (g.selection.active) ApplySelectionBox(g); // chốt lần cuối: nhả chuột ngay trong khung hình bấm vẫn tính
    ClearSelectionBox(g.selection);
}

void UpdateSelection(GameState& g, float mouseX, float mouseY) {
    if (!g.selection.active) return;
    g.selection.endX = mouseX + g.camera.x;
    g.selection.endY = mouseY + g.camera.y;
    ApplySelectionBox(g);
}

int SelectSameTypeOnScreen(GameState& g, float screenX, float screenY, int windowW, int windowH, bool additive) {
    // Khung 3x3 tại điểm bấm: đúng khung ApplySelectionBox dùng cho cú bấm đơn lẻ, nên lần bấm thứ hai nhận ra đúng thứ mà lần thứ nhất đã chọn.
    const SDL_FRect probe = { screenX + g.camera.x, screenY + g.camera.y, 3.0f, 3.0f };
    const float probeX = probe.x + probe.w * 0.5f;
    const float probeY = probe.y + probe.h * 0.5f;
    const float half = kSquareSize * 0.5f;
    auto unitRect = [&](const Unit& u) { return SDL_FRect{ u.x - half, u.y - half, kSquareSize, kSquareSize }; };
    auto buildingRect = [](const Building& b) { return SDL_FRect{ b.fp.left, b.fp.top, b.fp.right - b.fp.left, b.fp.bottom - b.fp.top }; };

    // Vùng nhìn thấy trên màn hình (theo tọa độ thế giới).
    const SDL_FRect view = { g.camera.x, g.camera.y + g.camera.topInset, static_cast<float>(windowW),
                             std::max(0.0f, static_cast<float>(windowH) - g.camera.bottomInset - g.camera.topInset) };

    // 1. Lính phe ta dưới con trỏ (nhiều lính chồng nhau: lấy lính có tâm gần con trỏ nhất).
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
        for (auto& b : g.buildings) b.selected = false; // lính thắng công trình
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

    // 2. Không có lính: công trình phe ta dưới con trỏ.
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

    if (additive) { // cộng thêm mà đã có lính được chọn: công trình thua lính, không đổi gì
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
    std::vector<EntityId> ids;   // g.units / g.buildings đều sắp theo id tăng dần nên nhóm cũng vậy
    for (const auto& u : g.units) {
        if (u.selected && IsSelectableUnit(u)) ids.push_back(u.id);
    }
    if (ids.empty()) { // không chọn lính nào: lưu công trình đang chọn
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
    // Dọn lính đã chết / đã biến mất và công trình đã bị phá khỏi nhóm.
    group.erase(std::remove_if(group.begin(), group.end(), [&](EntityId id) {
        if (const Unit* u = g.FindUnit(id)) return !IsSelectableUnit(*u);
        if (const Building* b = g.FindBuilding(id)) return !IsSelectableBuilding(*b);
        return true;
    }), group.end());
    if (group.empty()) return 0;

    const GroupMembers members = LiveMembers(g, group);
    ClearSelectionBox(g.selection); // đang kéo chọn dở mà gọi nhóm: bỏ khung kéo, nếu không khung sẽ ghi đè vùng chọn ở khung hình sau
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
    // Thứ tự ưu tiên: lính đang chọn -> công trình đang chọn -> lính phe ta còn sống -> công trình phe ta -> thực thể bất kỳ.
    const Entity* focus = nullptr;
    auto pick = [&](auto& list, auto pred) {
        for (const auto& e : list) {
            if (!focus && pred(e)) focus = &e;
        }
    };
    pick(g.units, [](const Unit& u) { return u.selected; });
    pick(g.buildings, [](const Building& b) { return b.selected; });
    pick(g.units, [](const Unit& u) { return u.team == Team::Player && u.IsAlive(); });
    pick(g.buildings, [](const Building& b) { return b.team == Team::Player; });
    pick(g.units, [](const Unit&) { return true; });
    pick(g.buildings, [](const Building&) { return true; });
    if (!focus) return;
    // Căn giữa trong phần màn hình nhìn thấy được (trừ phần HUD đáy che).
    CenterCameraOn(g, focus->x, focus->y, windowW, windowH);
}

const Building* FindMainBase(const GameState& g) {
    const Building* best = nullptr;
    int bestRank = 0;
    for (const auto& b : g.buildings) { // id tăng dần: cùng hạng thì nhà dựng sớm nhất thắng (chỉ đổi khi hạng nhỏ hơn hẳn)
        if (b.team != Team::Player || !b.dropoff) continue;
        const int rank = (b.complete ? 0 : 2) + (b.producesUnits ? 0 : 1);
        if (!best || rank < bestRank) { best = &b; bestRank = rank; }
    }
    return best;
}

bool FocusCameraOnMainBase(GameState& g, int windowW, int windowH) {
    const Building* base = FindMainBase(g);
    if (!base) return false;
    CenterCameraOn(g, base->x, base->y, windowW, windowH);
    return true;
}
