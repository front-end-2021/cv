#include "game/Hud.h"
#include "entity/TeamColors.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "Color.h"
#include "game/Ages.h"
#include "game/Alerts.h"
#include "game/Commands.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/Fog.h"
#include "game/Production.h"
#include "game/Selection.h"
#include "game/World.h"
namespace {
    constexpr float kCharW = 8.0f;
    constexpr float kLineH = 14.0f;
    constexpr float kPad = 10.0f;
    constexpr float kInnerTop = 8.0f;
    constexpr float kBtnW = 96.0f;
    constexpr float kBtnH = 36.0f;
    constexpr float kBtnGapX = 6.0f;
    constexpr float kBtnGapY = 4.0f;
    constexpr int kCardCols = 3;
    constexpr int kCardRows = 3;
    constexpr int kCompactCardRows = 4;
    constexpr int kCancelSlot = 8;
    constexpr float kCompactBtnH = 26.0f;
    constexpr int kAgeUpSlot = 7;
    constexpr float kIcon = 24.0f;
    constexpr float kIconGap = 3.0f;
    constexpr float kHeaderH = 18.0f;
    constexpr float kQueueIcon = 28.0f;
    constexpr float kQueueGap = 2.0f;
    constexpr float kQueueLabelW = 48.0f;
    constexpr float kPortrait = 64.0f;
    constexpr float kGroupW = 52.0f;
    constexpr float kGroupH = 20.0f;
    constexpr float kGroupGap = 4.0f;
    constexpr size_t kBtnMaxChars = 11;
    constexpr size_t kMaxBuildingLines = 6;
    constexpr float kMinimapMaxW = 176.0f;
    constexpr float kMinimapGap = 12.0f;
    constexpr float kHeaderBtnH = 22.0f;
    constexpr float kHeaderBtnPadX = 10.0f;
    constexpr float kHeaderGap = 6.0f;
    constexpr float kTimePadX = 12.0f;
    constexpr float kChip = 10.0f;
    constexpr float kChipGap = 5.0f;
    constexpr float kItemGap = 16.0f;
    constexpr float kDropW = 232.0f;
    constexpr float kDropGap = 4.0f;
    constexpr float kDropPad = 10.0f;
    constexpr float kDropTitleH = 20.0f;
    constexpr float kStatsRowH = 16.0f;
    constexpr float kToggleH = 24.0f;
    constexpr float kToggleGap = 4.0f;
    constexpr float kSliderH = 40.0f;
    constexpr float kSliderTrackH = 8.0f;
    constexpr float kSliderPadX = 10.0f;
    constexpr float kMinInfoW = 180.0f;
    using namespace colors::hud;
    bool Inside(const SDL_FRect& rc, float x, float y) {
        return x >= rc.x && x < rc.x + rc.w && y >= rc.y && y < rc.y + rc.h;
    }
    std::string Fit(const std::string& s, size_t maxChars) { return s.size() <= maxChars ? s : s.substr(0, maxChars); }
    std::string Num(int v) { return std::to_string(v); }
    std::string FirstLetter(const std::string& s) { return s.empty() ? std::string("?") : std::string(1, s[0]); }
    float TextW(const std::string& s) { return static_cast<float>(s.size()) * kCharW; }
    std::string UnitName(const GameState& g, const Unit& u) {
        return (u.typeId >= 0 && u.typeId < g.unitTypes.Count()) ? g.unitTypes.Get(u.typeId).name : std::string("Unit");
    }
    struct ResourceItem {
        const char* label;
        std::string value;
        Color color;
    };
    std::vector<ResourceItem> HeaderResources(const GameState& g) {
        const int used = SupplyUsed(g, Team::Player);
        const int cap = SupplyCap(g, Team::Player);
        const bool full = cap > 0 && used >= cap;
        return {
            { "Food", Num(g.Food(Team::Player)), kFood },
            { "Wood", Num(g.Wood(Team::Player)), kWood },
            { "Gold", Num(g.Gold(Team::Player)), kGold },
            { "Stone", Num(g.Stone(Team::Player)), kStone },
            { "Supply", Num(used) + "/" + Num(cap), full ? kSupplyFull : kSupply },
            { "Age", Num(TeamAge(g, Team::Player)), kAge },
        };
    }
    float ResourceItemW(const ResourceItem& it) {
        return kChip + kChipGap + TextW(it.label) + kCharW + TextW(it.value);
    }
    float ResourceBarW(const std::vector<ResourceItem>& items) {
        float w = 0.0f;
        for (size_t i = 0; i < items.size(); ++i) w += ResourceItemW(items[i]) + (i ? kItemGap : 0.0f);
        return w;
    }
    struct Picked {
        std::vector<const Unit*> units;
        std::vector<const Building*> buildings;
    };
    Picked PickSelection(const GameState& g) {
        Picked p;
        for (const auto& u : g.units) {
            if (u.selected && u.team == Team::Player && u.IsAlive()) p.units.push_back(&u);
        }
        if (!p.units.empty()) return p;
        for (const auto& b : g.buildings) {
            if (b.selected && b.team == Team::Player) p.buildings.push_back(&b);
        }
        return p;
    }
    void AddCommand(HudLayout& L, int slot, HudAction action, int arg, EntityId id,
        const std::string& label, const std::string& sub, bool enabled = true, bool active = false, float height = kBtnH) {
        HudButton b;
        b.kind = HudButtonKind::Command;
        b.action = action;
        b.arg = arg;
        b.id = id;
        b.label = Fit(label, kBtnMaxChars);
        b.sub = Fit(sub, kBtnMaxChars);
        b.enabled = enabled;
        b.active = active;
        const int col = slot % kCardCols;
        const int row = slot / kCardCols;
        b.rect = { L.card.x + static_cast<float>(col) * (kBtnW + kBtnGapX),
                   L.card.y + static_cast<float>(row) * (height + kBtnGapY), kBtnW, height };
        L.buttons.push_back(std::move(b));
    }
    bool CanTrainNow(const GameState& g, int unitType, const std::vector<const Building*>& buildings) {
        const UnitType& t = g.unitTypes.Get(unitType);
        if (!CanAfford(g, Team::Player, TrainCost(t))) return false;
        if (SupplyUsed(g, Team::Player) + t.supply > SupplyCap(g, Team::Player)) return false;
        for (const Building* b : buildings) {
            if (b->complete && !b->agingUp && CanProduce(g, *b, unitType) && static_cast<int>(b->queue.size()) < kMaxQueueLength) return true;
        }
        return false;
    }
    void BuildCommandCard(const GameState& g, const Picked& p, HudLayout& L) {
        if (g.placement.active) {
            std::vector<int> unlocked;
            for (int i = 0; i < g.buildingTypes.Count(); ++i) {
                if (IsBuildingUnlocked(g, i, Team::Player)) unlocked.push_back(i);
            }
            const int count = static_cast<int>(unlocked.size());
            const bool compact = count >= kCardCols * kCardRows;
            const int slots = kCardCols * (compact ? kCompactCardRows : kCardRows);
            const float height = compact ? kCompactBtnH : kBtnH;
            const int n = std::min(count, slots - 1);
            for (int slot = 0; slot < n; ++slot) {
                const int i = unlocked[static_cast<size_t>(slot)];
                const BuildingType& t = g.buildingTypes.Get(i);
                std::string sub = FormatCost(BuildCost(t));
                if (const char hotkey = BuildingHotkeyLabel(i)) sub += std::string(" [") + hotkey + "]";
                AddCommand(L, slot, HudAction::ChooseBuilding, i, kNoEntity, t.DisplayName(), sub,
                    CheckBuildRequirements(g, i, Team::Player) == PlaceResult::Ok, i == g.placement.buildingType, height);
            }
            AddCommand(L, slots - 1, HudAction::CancelPlacement, 0, kNoEntity, "Cancel", "[Esc]", true, false, height);
            return;
        }
        if (!p.units.empty()) {
            bool anyWorker = false, allHolding = true;
            for (const Unit* u : p.units) {
                anyWorker = anyWorker || u->IsWorker();
                allHolding = allHolding && u->IsHolding();
            }
            AddCommand(L, 0, HudAction::AttackMove, 0, kNoEntity, "Attack", "[A]", true, g.attackMoveArmed);
            AddCommand(L, 1, HudAction::Stop, 0, kNoEntity, "Stop", "[S]");
            AddCommand(L, 2, HudAction::Hold, 0, kNoEntity, "Hold", std::string("[") + HotkeyLabel(kHoldHotkey) + "]", true, allHolding);
            if (anyWorker) AddCommand(L, 3, HudAction::Build, 0, kNoEntity, "Build", "[B]");
            return;
        }
        if (!p.buildings.empty()) {
            const std::vector<int> options = TrainableUnitTypes(g);
            bool roleHasKey[3] = { false, false, false };
            for (size_t i = 0; i < options.size() && i < static_cast<size_t>(kAgeUpSlot); ++i) {
                const UnitType& t = g.unitTypes.Get(options[i]);
                bool& hasKey = roleHasKey[static_cast<int>(TrainRoleOf(t))];
                std::string label = t.name;
                if (!hasKey) label += std::string(" [") + HotkeyLabel(TrainHotkeyOf(t)) + "]";
                hasKey = true;
                AddCommand(L, static_cast<int>(i), HudAction::Train, static_cast<int>(i), kNoEntity,
                    label, FormatCost(TrainCost(t)), CanTrainNow(g, options[i], p.buildings));
            }
            bool anyUnfinished = false, anyQueue = false;
            const Building* hall = nullptr;
            for (const Building* b : p.buildings) {
                anyUnfinished = anyUnfinished || !b->complete;
                anyQueue = anyQueue || !b->queue.empty() || b->agingUp;
                const bool agesHere = b->typeId >= 0 && b->typeId < g.buildingTypes.Count() && g.buildingTypes.Get(b->typeId).ageUp;
                if (agesHere && b->complete && (!hall || b->agingUp)) hall = b;
            }
            if (hall) {
                const int next = TeamAge(g, Team::Player) + 1;
                const std::string key = std::string(" [") + HotkeyLabel(kAgeUpHotkey) + "]";
                if (hall->agingUp) {
                    AddCommand(L, kAgeUpSlot, HudAction::AgeUp, 0, hall->id, g.ages.Title(next),
                        Num(static_cast<int>(hall->AgeRatio() * 100.0f)) + "%", false, true);
                }
                else if (next > kMaxAge) {
                    AddCommand(L, kAgeUpSlot, HudAction::AgeUp, 0, hall->id, "Max age", "", false);
                }
                else {
                    const AgeLevel* a = g.ages.Find(next);
                    const std::string sub = (!a || a->locked) ? std::string("Locked")
                        : FormatCost(ResourceCost{ a->gold, a->wood, a->food }) + key;
                    AddCommand(L, kAgeUpSlot, HudAction::AgeUp, 0, hall->id, g.ages.Title(next), sub,
                        CheckAgeUp(g, hall->id) == AgeUpResult::Ok);
                }
            }
            if (anyUnfinished) AddCommand(L, kCancelSlot, HudAction::CancelOrder, 0, kNoEntity, "Cancel", "[Del]");
            else if (anyQueue) AddCommand(L, kCancelSlot, HudAction::CancelOrder, 0, kNoEntity, "Cancel", "[Bksp]");
        }
    }
    void BuildInfoButtons(const GameState& g, const Picked& p, HudLayout& L) {
        (void)g;
        if (p.units.size() >= 2) {
            const float gridTop = L.info.y + kHeaderH;
            const int cols = std::max(0, static_cast<int>((L.info.w + kIconGap) / (kIcon + kIconGap)));
            const int rows = std::max(0, static_cast<int>((L.info.y + L.info.h - gridTop + kIconGap) / (kIcon + kIconGap)));
            const int capacity = cols * rows;
            const int total = static_cast<int>(p.units.size());
            const int shown = std::min(total, capacity);
            for (int i = 0; i < shown; ++i) {
                const Unit& u = *p.units[static_cast<size_t>(i)];
                HudButton b;
                b.kind = HudButtonKind::UnitIcon;
                b.action = HudAction::SelectUnit;
                b.id = u.id;
                b.label = FirstLetter(UnitName(g, u));
                b.rect = { L.info.x + static_cast<float>(i % cols) * (kIcon + kIconGap),
                           gridTop + static_cast<float>(i / cols) * (kIcon + kIconGap), kIcon, kIcon };
                L.buttons.push_back(std::move(b));
            }
            L.hiddenUnits = total - shown;
        }
        else if (p.units.empty() && p.buildings.size() == 1 && p.buildings[0]->complete) {
            const Building& bd = *p.buildings[0];
            for (size_t i = 0; i < bd.queue.size(); ++i) {
                HudButton b;
                b.kind = HudButtonKind::QueueIcon;
                b.action = HudAction::CancelQueued;
                b.arg = static_cast<int>(i);
                b.id = bd.id;
                b.label = FirstLetter(g.unitTypes.Get(bd.queue[i].unitType).name);
                b.rect = { L.info.x + kQueueLabelW + static_cast<float>(i) * (kQueueIcon + kQueueGap),
                           L.info.y + 80.0f, kQueueIcon, kQueueIcon };
                L.buttons.push_back(std::move(b));
            }
        }
    }
    void BuildGroupBar(const GameState& g, const SDL_FRect& panel, HudLayout& L) {
        float x = 8.0f;
        const float y = panel.y - kGroupH - 4.0f;
        for (int n = 1; n <= kControlGroupCount; ++n) {
            const int size = ControlGroupSize(g, n);
            if (size == 0) continue;
            HudButton b;
            b.kind = HudButtonKind::Group;
            b.action = HudAction::RecallGroup;
            b.arg = n;
            b.label = Num(n) + ":" + Num(size);
            b.active = IsControlGroupSelected(g, n);
            b.rect = { x, y, kGroupW, kGroupH };
            L.buttons.push_back(std::move(b));
            x += kGroupW + kGroupGap;
        }
        if (x > 8.0f) {
            L.hasGroupBar = true;
            L.groupBar = { 8.0f, y, x - kGroupGap - 8.0f, kGroupH };
        }
    }
    void BuildHeader(const GameState& g, int windowW, HudLayout& L) {
        const float w = static_cast<float>(windowW);
        const float btnY = (kHudHeaderHeight - kHeaderBtnH) * 0.5f;
        L.header = { 0.0f, 0.0f, w, kHudHeaderHeight };
        auto makeButton = [&](HudAction action, const char* label, bool active, float right) {
            HudButton b;
            b.kind = HudButtonKind::HeaderButton;
            b.action = action;
            b.label = label;
            b.active = active;
            const float bw = TextW(label) + 2.0f * kHeaderBtnPadX;
            b.rect = { right - bw, btnY, bw, kHeaderBtnH };
            return b;
        };
        const HudButton settings = makeButton(HudAction::ToggleSettings, "Settings", g.settingsOpen, w - kPad);
        const HudButton stats = makeButton(HudAction::ToggleStats, "Stats", g.statsOpen, settings.rect.x - kHeaderGap);
        L.headerButtons.push_back(stats);
        L.headerButtons.push_back(settings);
        const float timeW = TextW(HudFormatTime(HudElapsedSeconds(g))) + 2.0f * kTimePadX;
        L.timeBox = { (w - timeW) * 0.5f, btnY, timeW, kHeaderBtnH };
        const float dropW = std::min(kDropW, std::max(0.0f, w - 2.0f * kPad));
        const float dropX = w - kPad - dropW;
        const float dropY = kHudHeaderHeight + kDropGap;
        if (g.statsOpen) {
            const size_t rows = HudStatsRows(g).size();
            L.hasStatsPanel = true;
            L.statsPanel = { dropX, dropY, dropW, 2.0f * kDropPad + kDropTitleH + static_cast<float>(rows) * kStatsRowH };
        }
        else if (g.settingsOpen) {
            L.hasSettingsPanel = true;
            float ty = dropY + kDropPad + kDropTitleH;
            const float rowW = std::max(0.0f, dropW - 2.0f * kDropPad);
            HudButton slider;
            slider.kind = HudButtonKind::SettingSlider;
            slider.action = HudAction::ScrollSpeed;
            slider.label = "Scroll speed";
            slider.sub = ScrollSpeedLabel(g.scrollSpeed);
            slider.active = true;
            slider.rect = { dropX + kDropPad, ty, rowW, kSliderH };
            ty += kSliderH + kToggleGap;
            L.headerButtons.push_back(std::move(slider));
            HudButton surrender;
            surrender.kind = HudButtonKind::SettingToggle;
            surrender.action = HudAction::AcceptDefeat;
            surrender.label = "Accept defeat";
            surrender.enabled = g.result == MatchResult::Playing;
            surrender.rect = { dropX + kDropPad, ty, rowW, kToggleH };
            ty += kToggleH + kToggleGap;
            L.headerButtons.push_back(std::move(surrender));
            L.settingsPanel = { dropX, dropY, dropW, ty - kToggleGap + kDropPad - dropY };
        }
    }
}
MinimapView HudMinimapView(const GameState& g, int windowW, int windowH) {
    const float w = static_cast<float>(windowW);
    const float h = static_cast<float>(windowH);
    const float cardW = static_cast<float>(kCardCols) * kBtnW + static_cast<float>(kCardCols - 1) * kBtnGapX;
    const float cardX = w - cardW - kPad;
    const float boxW = std::min(kMinimapMaxW, cardX - 12.0f - kPad - kMinimapGap - kMinInfoW);
    const float boxH = kHudPanelHeight - 2.0f * kInnerTop;
    return MakeMinimapView(g.map, kPad, h - kHudPanelHeight + kInnerTop, boxW, boxH);
}
HudLayout BuildHudLayout(const GameState& g, int windowW, int windowH) {
    HudLayout L;
    const float w = static_cast<float>(windowW);
    const float h = static_cast<float>(windowH);
    L.panel = { 0.0f, h - kHudPanelHeight, w, kHudPanelHeight };
    const float cardW = static_cast<float>(kCardCols) * kBtnW + static_cast<float>(kCardCols - 1) * kBtnGapX;
    const float cardH = 3.0f * kBtnH + 2.0f * kBtnGapY;
    L.card = { w - cardW - kPad, L.panel.y + kInnerTop, cardW, cardH };
    L.info = { kPad, L.panel.y + kInnerTop, std::max(0.0f, L.card.x - 12.0f - kPad), kHudPanelHeight - 2.0f * kInnerTop };
    L.minimap = HudMinimapView(g, windowW, windowH);
    if (L.minimap.visible) {
        const float infoLeft = L.minimap.rect.x + L.minimap.rect.w + kMinimapGap;
        L.info.w = std::max(0.0f, L.info.x + L.info.w - infoLeft);
        L.info.x = infoLeft;
    }
    BuildHeader(g, windowW, L);
    if (g.economyActive) {
        L.hasResourceBar = true;
        const float room = std::max(0.0f, L.timeBox.x - 2.0f * kPad);
        L.resourceBar = { kPad, 0.0f, std::min(ResourceBarW(HeaderResources(g)), room), kHudHeaderHeight };
    }
    const Picked p = PickSelection(g);
    BuildCommandCard(g, p, L);
    BuildInfoButtons(g, p, L);
    BuildGroupBar(g, L.panel, L);
    return L;
}
bool HudBlocksPoint(const HudLayout& layout, float x, float y) {
    return Inside(layout.panel, x, y) ||
        Inside(layout.header, x, y) ||
        (layout.hasStatsPanel && Inside(layout.statsPanel, x, y)) ||
        (layout.hasSettingsPanel && Inside(layout.settingsPanel, x, y)) ||
        (layout.hasGroupBar && Inside(layout.groupBar, x, y));
}
bool IsOverHud(const GameState& g, int windowW, int windowH, float x, float y) {
    return HudBlocksPoint(BuildHudLayout(g, windowW, windowH), x, y);
}
const HudButton* HudButtonAt(const HudLayout& layout, float x, float y) {
    for (const auto& b : layout.headerButtons) { if (Inside(b.rect, x, y)) return &b; }
    for (const auto& b : layout.buttons) { if (Inside(b.rect, x, y)) return &b; }
    return nullptr;
}
bool IsOverHeaderControls(const GameState& g, int windowW, int windowH, float x, float y) {
    (void)windowH;
    HudLayout L;
    BuildHeader(g, windowW, L);
    for (const auto& b : L.headerButtons) { if (Inside(b.rect, x, y)) return true; }
    return (L.hasStatsPanel && Inside(L.statsPanel, x, y)) || (L.hasSettingsPanel && Inside(L.settingsPanel, x, y));
}
int HudElapsedSeconds(const GameState& g) {
    const std::uint64_t ticks = (g.result != MatchResult::Playing && g.matchEndTick > 0) ? g.matchEndTick : g.tickCount;
    const std::uint64_t seconds = ticks / static_cast<std::uint64_t>(kTickRate);
    return static_cast<int>(std::min<std::uint64_t>(seconds, static_cast<std::uint64_t>(std::numeric_limits<int>::max())));
}
std::string HudFormatTime(int totalSeconds) {
    const int s = std::max(0, totalSeconds);
    const int hours = s / 3600;
    const int minutes = (s / 60) % 60;
    const int seconds = s % 60;
    char buf[32];
    if (hours > 0) std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", hours, minutes, seconds);
    else std::snprintf(buf, sizeof(buf), "%02d:%02d", minutes, seconds);
    return buf;
}
std::vector<std::pair<std::string, std::string>> HudStatsRows(const GameState& g) {
    int workers = 0, army = 0;
    for (const auto& u : g.units) {
        if (u.team != Team::Player || !u.IsAlive()) continue;
        if (u.IsWorker()) ++workers;
        else ++army;
    }
    int built = 0, building = 0;
    for (const auto& b : g.buildings) {
        if (b.team != Team::Player) continue;
        if (b.complete) ++built;
        else ++building;
    }
    std::string buildings = Num(built);
    if (building > 0) buildings += " (+" + Num(building) + " building)";
    std::vector<std::pair<std::string, std::string>> rows = {
        { "Map's size", Num(g.map.cols) + " x " + Num(g.map.rows) },
        { "Your units", Num(g.CountUnits(Team::Player, true)) + "/" + Num(g.StartCount(Team::Player)) },
        { "  Workers", Num(workers) },
        { "  Army", Num(army) },
        { "Enemy units", Num(g.CountEnemyUnits(true)) + "/" + Num(g.EnemyStartCount()) },
        { "Buildings", buildings },
        { "Supply", Num(SupplyUsed(g, Team::Player)) + "/" + Num(SupplyCap(g, Team::Player)) },
    };
    if (!g.playerNation.empty()) {
        rows.push_back({ "Your nation", NationTitle(g, g.playerNation) });
        const std::string bonus = DescribeBonus(g.Bonus(Team::Player));
        for (size_t at = 0; at < bonus.size();) {
            const size_t end = std::min(bonus.find(", ", at), bonus.size());
            rows.push_back({ "  " + bonus.substr(at, end - at), "" });
            at = end + 2;
        }
    }
    for (const auto& ai : g.allyAis) {
        rows.push_back({ "Ally " + NationTitle(g, g.allyNations[static_cast<size_t>(AllyIndex(ai.team))]), Num(g.CountUnits(ai.team, true)) + " units" });
    }
    if (!g.extraEnemyAis.empty()) {
        int alive = 0, total = 0;
        for (int i = 0; i < kMaxEnemies; ++i) {
            if (g.StartCount(EnemyTeam(i)) == 0) continue;
            ++total;
            alive += !IsTeamDefeated(g, EnemyTeam(i));
        }
        rows.push_back({ "Enemy sides left", Num(alive) + "/" + Num(total) });
    }
    return rows;
}
SDL_FRect HudSliderTrack(const HudButton& slider) {
    const SDL_FRect& r = slider.rect;
    const float w = std::max(0.0f, r.w - 2.0f * kSliderPadX);
    return { r.x + kSliderPadX, r.y + r.h - kSliderTrackH - 8.0f, w, kSliderTrackH };
}
float ScrollSpeedAt(const SDL_FRect& track, float x) {
    if (track.w <= 0.0f) return 0.0f;
    const float t = std::clamp((x - track.x) / track.w, 0.0f, 1.0f);
    const float steps = std::round(t * (kMaxScrollSpeed - kMinScrollSpeed) / kScrollSpeedStep);
    return std::clamp(kMinScrollSpeed + steps * kScrollSpeedStep, kMinScrollSpeed, kMaxScrollSpeed);
}
std::string ScrollSpeedLabel(float speed) { return Num(static_cast<int>(std::lround(speed))); }
void UpdateHudSliderDrag(GameState& g, int windowW, int windowH, float mouseX) {
    if (!g.scrollSpeedDragging) return;
    const HudLayout L = BuildHudLayout(g, windowW, windowH);
    for (const auto& b : L.headerButtons) {
        if (b.action != HudAction::ScrollSpeed) continue;
        g.scrollSpeed = ScrollSpeedAt(HudSliderTrack(b), mouseX);
        return;
    }
    g.scrollSpeedDragging = false;
}
void EndHudSliderDrag(GameState& g) { g.scrollSpeedDragging = false; }
bool HandleHudClick(GameState& g, int windowW, int windowH, float x, float y, bool shift) {
    const HudLayout layout = BuildHudLayout(g, windowW, windowH);
    if (!HudBlocksPoint(layout, x, y)) return false;
    if (MinimapLeftPress(g, layout.minimap, windowW, windowH, x, y)) return true;
    const HudButton* hit = HudButtonAt(layout, x, y);
    if (!hit) return true;
    const HudButton b = *hit;
    switch (b.action) {
    case HudAction::AttackMove:      HandleAttackMoveKey(g); break;
    case HudAction::Stop:            HandleStopKey(g); break;
    case HudAction::Hold:            HandleHoldKey(g); break;
    case HudAction::Build:           HandleBuildKey(g); break;
    case HudAction::ChooseBuilding:  ChooseBuildingType(g, b.arg); break;
    case HudAction::Train:           TrainOption(g, b.arg); break;
    case HudAction::CancelPlacement: CancelPlacement(g); break;
    case HudAction::CancelOrder:     HandleCancelKey(g); break;
    case HudAction::CancelQueued:    CancelQueuedUnit(g, b.id, b.arg); break;
    case HudAction::RecallGroup:     RecallControlGroup(g, b.arg); break;
    case HudAction::SelectUnit:
        if (shift) RemoveUnitFromSelection(g, b.id);
        else SelectOnlyUnit(g, b.id);
        break;
    case HudAction::ToggleStats:
        g.statsOpen = !g.statsOpen;
        if (g.statsOpen) g.settingsOpen = false;
        break;
    case HudAction::ToggleSettings:
        g.settingsOpen = !g.settingsOpen;
        if (g.settingsOpen) g.statsOpen = false;
        break;
    case HudAction::ScrollSpeed:
        g.scrollSpeed = ScrollSpeedAt(HudSliderTrack(b), x);
        g.scrollSpeedDragging = true;
        break;
    case HudAction::AcceptDefeat:
        if (AcceptDefeat(g)) g.settingsOpen = false;
        break;
    case HudAction::AgeUp: {
        const AgeUpResult r = StartAgeUp(g, b.id);
        if (r != AgeUpResult::Ok) g.Notify(DescribeAgeUp(g, Team::Player, r));
        else g.Notify("Advancing to " + g.ages.Title(TeamAge(g, Team::Player) + 1));
        break;
    }
    case HudAction::None: break;
    }
    return true;
}
bool HandleHudRightClick(GameState& g, int windowW, int windowH, float x, float y) {
    const HudLayout layout = BuildHudLayout(g, windowW, windowH);
    if (!HudBlocksPoint(layout, x, y)) return false;
    MinimapRightClick(g, layout.minimap, x, y);
    return true;
}
std::string HudUnitStatus(const Unit& u) {
    if (u.state == UnitState::Dead) return "Dead";
    if (u.job.kind == JobKind::Gather) {
        const ResourceKind kind = u.job.returning ? u.carryKind : u.job.resource;
        if (u.job.returning) {
            switch (kind) {
            case ResourceKind::Wood:  return "Delivering wood";
            case ResourceKind::Food:  return "Delivering food";
            case ResourceKind::Stone: return "Delivering stone";
            default:                  return "Delivering gold";
            }
        }
        switch (kind) {
        case ResourceKind::Wood:  return "Chopping";
        case ResourceKind::Food:  return "Picking fruit";
        case ResourceKind::Stone: return "Quarrying";
        default:                  return "Mining";
        }
    }
    if (u.job.kind == JobKind::Build) return "Building";
    if (u.IsHolding()) return "Holding position";
    if (u.IsAttackMoving()) return "Attack-moving";
    if (u.state == UnitState::Attack || u.HasTarget()) return "Attacking";
    if (u.state == UnitState::Walk) return "Moving";
    return "Idle";
}
namespace {
    void Fill(SDL_Renderer* r, const SDL_FRect& rc, Color c) {
        SetDrawColor(r, c);
        SDL_RenderFillRect(r, &rc);
    }
    void Frame(SDL_Renderer* r, const SDL_FRect& rc, Color c) {
        SetDrawColor(r, c);
        SDL_RenderRect(r, &rc);
    }
    void Text(SDL_Renderer* r, float x, float y, const std::string& s, Color c, float rightEdge = 1e9f) {
        const int fit = static_cast<int>(std::max(0.0f, (rightEdge - x) / kCharW));
        const std::string t = Fit(s, static_cast<size_t>(fit));
        if (t.empty()) return;
        SetDrawColor(r, c);
        SDL_RenderDebugText(r, x, y, t.c_str());
    }
    void TextCentered(SDL_Renderer* r, const SDL_FRect& rc, float y, const std::string& s, Color c) {
        Text(r, rc.x + (rc.w - TextW(s)) * 0.5f, y, s, c);
    }
    void Bar(SDL_Renderer* r, const SDL_FRect& rc, float ratio, Color fill) {
        Fill(r, rc, kBarBack);
        SDL_FRect f = rc;
        f.w = rc.w * std::clamp(ratio, 0.0f, 1.0f);
        if (f.w > 0.0f) Fill(r, f, fill);
    }
    Color HealthColor(float ratio) {
        if (ratio > 0.5f) return colors::kHealthHigh;
        if (ratio > 0.25f) return colors::kHealthMid;
        return colors::kHealthLow;
    }
    float HpRatio(const Entity& e) {
        return e.HpMax > 0 ? static_cast<float>(std::max(0, e.HpValue)) / static_cast<float>(e.HpMax) : 0.0f;
    }
    std::string OneDecimal(float v) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(v));
        return buf;
    }
    std::string DropoffGoods(unsigned accepts) {
        if (accepts == kCargoAll) return "";
        std::string s;
        auto add = [&](unsigned bit, const char* name) {
            if (!(accepts & bit)) return;
            s += s.empty() ? ": " : ", ";
            s += name;
        };
        add(kCargoGold, "gold");
        add(kCargoWood, "wood");
        add(kCargoFruit, "fruit");
        add(kCargoMeat, "meat");
        add(kCargoStone, "stone");
        return s;
    }
    void DrawButton(SDL_Renderer* r, const HudButton& b, bool hover) {
        Color bg = b.enabled ? kButton : kButtonDisabled;
        if (b.active) bg = kButtonActive;
        if (hover) { bg.r = static_cast<Uint8>(std::min(255, bg.r + 22)); bg.g = static_cast<Uint8>(std::min(255, bg.g + 22)); bg.b = static_cast<Uint8>(std::min(255, bg.b + 22)); }
        Fill(r, b.rect, bg);
        Frame(r, b.rect, b.active ? kGold : (hover ? kButtonFrameHover : kButtonFrame));
        if (b.kind == HudButtonKind::Command) {
            TextCentered(r, b.rect, b.rect.y + (b.rect.h < kBtnH ? 4.0f : 7.0f), b.label, b.enabled ? kWhite : kDim);
            TextCentered(r, b.rect, b.rect.y + (b.rect.h < kBtnH ? 14.0f : 21.0f), b.sub, b.enabled ? kGold : kCostDisabled);
        }
        else if (b.kind == HudButtonKind::Group) {
            TextCentered(r, b.rect, b.rect.y + 6.0f, b.label, b.active ? kGold : kWhite);
        }
        else if (b.kind == HudButtonKind::HeaderButton) {
            TextCentered(r, b.rect, b.rect.y + (b.rect.h - kCharW) * 0.5f, b.label, b.active ? kGold : kWhite);
        }
        else if (b.kind == HudButtonKind::SettingToggle && b.sub.empty()) {
            TextCentered(r, b.rect, b.rect.y + (b.rect.h - kCharW) * 0.5f, b.label, b.enabled ? kDangerText : kDim);
        }
        else if (b.kind == HudButtonKind::SettingToggle) {
            const float ty = b.rect.y + (b.rect.h - kCharW) * 0.5f;
            Text(r, b.rect.x + 8.0f, ty, b.label, kWhite, b.rect.x + b.rect.w - 8.0f - TextW(b.sub) - 8.0f);
            Text(r, b.rect.x + b.rect.w - 8.0f - TextW(b.sub), ty, b.sub, b.active ? kTitle : kDim);
        }
    }
    void DrawUnitIcon(SDL_Renderer* r, const GameState& g, const HudButton& b, bool hover) {
        const Unit* u = g.FindUnit(b.id);
        Fill(r, b.rect, kPlayerBody);
        Frame(r, b.rect, hover ? kHoverFrame : kGroupFrame);
        Text(r, b.rect.x + (b.rect.w - kCharW) * 0.5f, b.rect.y + 5.0f, b.label, kGroupText);
        if (u) {
            const float ratio = HpRatio(*u);
            Bar(r, { b.rect.x + 2.0f, b.rect.y + b.rect.h - 6.0f, b.rect.w - 4.0f, 4.0f }, ratio, HealthColor(ratio));
        }
    }
    void DrawQueueIcon(SDL_Renderer* r, const Building& bd, const HudButton& b, bool hover) {
        Fill(r, b.rect, kBuildingTile);
        Frame(r, b.rect, hover ? kHoverFrame : kBuildingTileFrame);
        Text(r, b.rect.x + (b.rect.w - kCharW) * 0.5f, b.rect.y + 6.0f, b.label, kWhite);
        if (b.arg == 0 && static_cast<size_t>(b.arg) < bd.queue.size()) {
            Bar(r, { b.rect.x + 2.0f, b.rect.y + b.rect.h - 7.0f, b.rect.w - 4.0f, 5.0f }, bd.queue[0].Ratio(), kTrainProgress);
        }
    }
    void DrawPortrait(SDL_Renderer* r, const SDL_FRect& rc, Color body, const std::string& letter, const Entity& e) {
        Fill(r, rc, body);
        Frame(r, rc, kOutline);
        Text(r, rc.x + (rc.w - kCharW) * 0.5f, rc.y + (rc.h - kCharW) * 0.5f, letter, kPortraitLetter);
        const float ratio = HpRatio(e);
        Bar(r, { rc.x, rc.y + rc.h + 4.0f, rc.w, 6.0f }, ratio, HealthColor(ratio));
    }
    std::string CountByName(const std::vector<std::string>& names) {
        std::vector<std::pair<std::string, int>> counts;
        for (const auto& n : names) {
            auto it = std::find_if(counts.begin(), counts.end(), [&](const auto& c) { return c.first == n; });
            if (it == counts.end()) counts.push_back({ n, 1 });
            else ++it->second;
        }
        std::string out;
        for (size_t i = 0; i < counts.size(); ++i) {
            if (i) out += ", ";
            out += Num(counts[i].second) + " " + counts[i].first;
        }
        return out;
    }
    void DrawSingleUnitInfo(SDL_Renderer* r, const GameState& g, const Unit& u, const HudLayout& L, const Color& bodyColor) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        const std::string name = UnitName(g, u);
        DrawPortrait(r, { info.x, info.y, kPortrait, kPortrait }, bodyColor, FirstLetter(name), u);
        const float tx = info.x + kPortrait + 12.0f;
        float ty = info.y;
        Text(r, tx, ty, name, kTitle, right);
        ty += kLineH + 2.0f;
        std::string line = "HP " + Num(std::max(0, u.HpValue)) + "/" + Num(u.HpMax) + "   Armor " + Num(u.Armor);
        const int shieldMax = (u.typeId >= 0 && u.typeId < g.unitTypes.Count()) ? g.unitTypes.Get(u.typeId).shield : 0;
        if (shieldMax > 0 || u.Shield > 0) line += "   Shield " + Num(u.Shield) + "/" + Num(shieldMax);
        Text(r, tx, ty, line, kWhite, right);
        ty += kLineH;
        Text(r, tx, ty, "Damage " + Num(u.Damage) + "   Range " + Num(static_cast<int>(u.Range)) + "   Cooldown " + OneDecimal(u.Cooldown) + "s", kWhite, right);
        ty += kLineH;
        Text(r, tx, ty, "Speed " + Num(static_cast<int>(u.MoveSpeed)) + "   Supply " + Num(u.Supply), kWhite, right);
        ty += kLineH;
        std::string status = "Status: " + HudUnitStatus(u);
        if (u.IsWorker()) {
            status += "   Carrying " + Num(u.carrying) + "/" + Num(u.carryCapacity);
            if (u.carrying > 0 && u.carryKind != ResourceKind::Gold) status += std::string(" ") + ResourceName(u.carryKind);
        }
        Text(r, tx, ty, status, kGold, right);
    }
    void DrawUnitInfo(SDL_Renderer* r, const GameState& g, const Picked& p, const HudLayout& L, float mx, float my) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        if (p.units.size() == 1) {
            DrawSingleUnitInfo(r, g, *p.units[0], L, kPlayerBody);
            return;
        }
        std::vector<std::string> names;
        for (const Unit* u : p.units) names.push_back(UnitName(g, *u));
        std::string header = CountByName(names);
        if (L.hiddenUnits > 0) header += "  (+" + Num(L.hiddenUnits) + " not shown)";
        Text(r, info.x, info.y, header, kTitle, right);
        for (const auto& b : L.buttons) {
            if (b.kind != HudButtonKind::UnitIcon) continue;
            DrawUnitIcon(r, g, b, Inside(b.rect, mx, my));
        }
    }
    void DrawBuildingInfo(SDL_Renderer* r, const GameState& g, const Picked& p, const HudLayout& L, float mx, float my) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        if (p.buildings.size() > 1) {
            std::vector<std::string> names;
            for (const Building* b : p.buildings) names.push_back(b->label);
            Text(r, info.x, info.y, CountByName(names), kTitle, right);
            float ty = info.y + kHeaderH;
            for (size_t i = 0; i < p.buildings.size() && i < kMaxBuildingLines; ++i) {
                const Building& b = *p.buildings[i];
                const std::string state = b.complete
                    ? "HP " + Num(std::max(0, b.HpValue)) + "/" + Num(b.HpMax) + (b.queue.empty() ? "" : "   Queue " + Num(static_cast<int>(b.queue.size())))
                    : "Under construction " + Num(static_cast<int>(b.progress * 100.0f)) + "%";
                Text(r, info.x, ty, b.label + "  " + state, kWhite, right);
                ty += kLineH;
            }
            if (p.buildings.size() > kMaxBuildingLines) Text(r, info.x, ty, "+" + Num(static_cast<int>(p.buildings.size() - kMaxBuildingLines)) + " more", kDim, right);
            return;
        }
        const Building& b = *p.buildings[0];
        DrawPortrait(r, { info.x, info.y, kPortrait, kPortrait }, kBuildingBody, FirstLetter(b.label), b);
        const float tx = info.x + kPortrait + 12.0f;
        float ty = info.y;
        Text(r, tx, ty, b.label, kTitle, right);
        ty += kLineH + 2.0f;
        Text(r, tx, ty, "HP " + Num(std::max(0, b.HpValue)) + "/" + Num(b.HpMax) + "   Armor " + Num(b.Armor), kWhite, right);
        ty += kLineH;
        if (!b.complete) {
            Text(r, tx, ty, "Under construction", kGold, right);
            ty += kLineH;
            const SDL_FRect bar = { tx, ty, 160.0f, 10.0f };
            Bar(r, bar, b.progress, kBuildProgress);
            Frame(r, bar, kOutline);
            Text(r, tx + 168.0f, ty + 1.0f, Num(static_cast<int>(b.progress * 100.0f)) + "%", kWhite, right);
            ty += kLineH;
            Text(r, tx, ty, CancelGivesRefund(b)
                ? "Del: cancel (" + Num(static_cast<int>(kCancelRefundRatio * 100.0f + 0.5f)) + "% refund until " + Num(kCancelRefundMaxPercent) + "%)"
                : std::string("Del: cancel (no refund)"), kDim, right);
            return;
        }
        std::string roles;
        if (b.supplyProvided > 0) roles += "Supply +" + Num(b.supplyProvided);
        if (b.dropoff) roles += std::string(roles.empty() ? "" : "   ") + "Drop-off" + DropoffGoods(b.accepts);
        if (!roles.empty()) { Text(r, tx, ty, roles, kWhite, right); ty += kLineH; }
        if (b.producesUnits && b.typeId >= 0 && b.typeId < g.buildingTypes.Count()) {
            std::string names;
            for (const auto& n : g.buildingTypes.Get(b.typeId).produces) names += std::string(names.empty() ? "" : ", ") + n;
            Text(r, tx, ty, "Trains: " + names, kWhite, right);
            ty += kLineH;
            if (b.agingUp) {
                const SDL_FRect bar = { tx, ty + 2.0f, 120.0f, 8.0f };
                Bar(r, bar, b.AgeRatio(), kAge);
                Frame(r, bar, kOutline);
                Text(r, tx + 128.0f, ty, g.ages.Title(b.ageTarget) + " " + Num(static_cast<int>(b.AgeRatio() * 100.0f)) + "%", kAge, right);
            }
            Text(r, info.x, info.y + 80.0f + 10.0f, "Queue", b.queue.empty() ? kDim : kWhite);
            for (const auto& btn : L.buttons) {
                if (btn.kind != HudButtonKind::QueueIcon) continue;
                DrawQueueIcon(r, b, btn, Inside(btn.rect, mx, my));
            }
        }
    }
    std::string ResourceTitle(const ResourceNode& n) {
        if (n.carcass) return "Carcass";
        switch (n.kind) {
        case ResourceKind::Wood:  return "Tree";
        case ResourceKind::Food:  return "Fruit tree";
        case ResourceKind::Stone: return "Stone quarry";
        case ResourceKind::Gold:
        default:                  return "Gold mine";
        }
    }
    Color ResourceColor(ResourceKind kind) {
        switch (kind) {
        case ResourceKind::Wood:  return kWood;
        case ResourceKind::Food:  return kFood;
        case ResourceKind::Stone: return kStone;
        case ResourceKind::Gold:
        default:                  return kGold;
        }
    }
    std::string TemperText(const Unit& u) {
        switch (u.temper) {
        case Temper::Flee:   return "Passive, flees when attacked";
        case Temper::Defend: return "Fights back when attacked";
        case Temper::Normal:
        default:             return u.AggroRange > 0.0f ? "Aggressive, hunts nearby units" : "Neutral";
        }
    }
    void DrawResourceInfo(SDL_Renderer* r, const GameState& g, const ResourceNode& n, const HudLayout& L) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        const Color c = ResourceColor(n.kind);
        const std::string title = ResourceTitle(n);
        const SDL_FRect portrait = { info.x, info.y, kPortrait, kPortrait };
        Fill(r, portrait, c);
        Frame(r, portrait, kOutline);
        Text(r, portrait.x + (portrait.w - kCharW) * 0.5f, portrait.y + (portrait.h - kCharW) * 0.5f, FirstLetter(title), kPortraitLetter);
        const float ratio = n.maxAmount > 0 ? std::clamp(static_cast<float>(n.amount) / static_cast<float>(n.maxAmount), 0.0f, 1.0f) : 0.0f;
        Bar(r, { portrait.x, portrait.y + portrait.h + 4.0f, portrait.w, 6.0f }, ratio, c);
        const float tx = info.x + kPortrait + 12.0f;
        float ty = info.y;
        Text(r, tx, ty, title, kTitle, right);
        ty += kLineH + 2.0f;
        Text(r, tx, ty, std::string(ResourceName(n.kind)) + " " + Num(n.amount) + "/" + Num(n.maxAmount), c, right);
        ty += kLineH;
        int workers = 0;
        for (const auto& u : g.units) {
            if (u.team == Team::Player && u.IsAlive() && u.job.kind == JobKind::Gather && u.job.target == n.id) ++workers;
        }
        Text(r, tx, ty, "Your workers here: " + Num(workers), kWhite, right);
        ty += kLineH;
        if (n.carcass && n.decayPerSec > 0.0f) {
            Text(r, tx, ty, "Rots " + OneDecimal(n.decayPerSec) + " food/s", kDim, right);
            ty += kLineH;
        }
        Text(r, tx, ty, "Workers: RMB to gather", kDim, right);
    }
    void DrawAnimalInfo(SDL_Renderer* r, const GameState& g, const Unit& u, const HudLayout& L) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        const std::string name = UnitName(g, u);
        const Color body = u.hasBodyColor ? Color{ u.bodyR, u.bodyG, u.bodyB, 255 } : kAnimalBody;
        DrawPortrait(r, { info.x, info.y, kPortrait, kPortrait }, body, FirstLetter(name), u);
        const float tx = info.x + kPortrait + 12.0f;
        float ty = info.y;
        Text(r, tx, ty, name, kTitle, right);
        ty += kLineH + 2.0f;
        Text(r, tx, ty, "HP " + Num(std::max(0, u.HpValue)) + "/" + Num(u.HpMax) + "   Armor " + Num(u.Armor), kWhite, right);
        ty += kLineH;
        if (u.Damage > 0) {
            Text(r, tx, ty, "Damage " + Num(u.Damage) + "   Range " + Num(static_cast<int>(u.Range)) + "   Cooldown " + OneDecimal(u.Cooldown) + "s", kWhite, right);
            ty += kLineH;
        }
        Text(r, tx, ty, "Speed " + Num(static_cast<int>(u.MoveSpeed)) + "   Food " + Num(u.foodYield), kWhite, right);
        ty += kLineH;
        Text(r, tx, ty, TemperText(u), kDim, right);
        ty += kLineH;
        Text(r, tx, ty, "Status: " + HudUnitStatus(u), kGold, right);
    }
    void DrawHints(SDL_Renderer* r, const HudLayout& L) {
        const SDL_FRect& info = L.info;
        const float right = info.x + info.w;
        static const char* const kHints[] = {
            "Drag: select   Shift+drag/click: add or remove",
            "Double-click: select all of that type on screen",
            "Ctrl+1-9: save group   1-9: recall group",
            "RMB: move, attack, mine, build",
            "A attack-move   S stop   D hold   B build (worker)",
            "H: home   Space: selection   Tab: attack / next building   \\: debug",
        };
        float ty = info.y + 2.0f;
        for (const char* line : kHints) {
            Text(r, info.x, ty, line, kDim, right);
            ty += kLineH + 2.0f;
        }
    }
    void DrawHeader(SDL_Renderer* r, const GameState& g, const HudLayout& L, float mx, float my) {
        Fill(r, L.header, kPanel);
        SetDrawColor(r, kPanelLine);
        SDL_RenderLine(r, L.header.x, L.header.y + L.header.h - 1.0f, L.header.x + L.header.w, L.header.y + L.header.h - 1.0f);
        const float textY = (L.header.h - kCharW) * 0.5f;
        if (L.hasResourceBar) {
            float tx = L.resourceBar.x;
            const float right = L.resourceBar.x + L.resourceBar.w;
            for (const ResourceItem& it : HeaderResources(g)) {
                if (tx + ResourceItemW(it) > right + 0.01f) break;
                const SDL_FRect chip = { tx, (L.header.h - kChip) * 0.5f, kChip, kChip };
                Fill(r, chip, it.color);
                Frame(r, chip, kOutline);
                tx += kChip + kChipGap;
                Text(r, tx, textY, it.label, kDim);
                tx += TextW(it.label) + kCharW;
                Text(r, tx, textY, it.value, it.color);
                tx += TextW(it.value) + kItemGap;
            }
        }
        Fill(r, L.timeBox, kTimeBox);
        TextCentered(r, L.timeBox, L.timeBox.y + (L.timeBox.h - kCharW) * 0.5f, HudFormatTime(HudElapsedSeconds(g)), kWhite);
        for (const auto& b : L.headerButtons) {
            if (b.kind == HudButtonKind::HeaderButton) DrawButton(r, b, Inside(b.rect, mx, my));
        }
    }
    void DrawSlider(SDL_Renderer* r, const GameState& g, const HudButton& b, bool hover) {
        const bool live = hover || g.scrollSpeedDragging;
        Fill(r, b.rect, live ? kButtonLive : kButton);
        Frame(r, b.rect, live ? kButtonFrameHover : kButtonFrame);
        const float ty = b.rect.y + 6.0f;
        Text(r, b.rect.x + 8.0f, ty, b.label, kWhite, b.rect.x + b.rect.w - 8.0f - TextW(b.sub) - 8.0f);
        Text(r, b.rect.x + b.rect.w - 8.0f - TextW(b.sub), ty, b.sub, b.active ? kTitle : kDim);
        const SDL_FRect track = HudSliderTrack(b);
        const float t = std::clamp((g.scrollSpeed - kMinScrollSpeed) / (kMaxScrollSpeed - kMinScrollSpeed), 0.0f, 1.0f);
        Fill(r, track, kSliderTrack);
        Fill(r, { track.x, track.y, track.w * t, track.h }, b.active ? kSliderFill : kDim);
        Frame(r, track, kSliderFrame);
        const float kx = track.x + track.w * t;
        const SDL_FRect knob = { kx - 4.0f, track.y - 4.0f, 8.0f, track.h + 8.0f };
        Fill(r, knob, live ? kGold : kWhite);
        Frame(r, knob, kOutline);
    }
    void DrawDropdowns(SDL_Renderer* r, const GameState& g, const HudLayout& L, float mx, float my) {
        if (L.hasStatsPanel) {
            const SDL_FRect& p = L.statsPanel;
            Fill(r, p, kPopup);
            Frame(r, p, kPanelLine);
            Text(r, p.x + kDropPad, p.y + kDropPad, "GAME STATS", kTitle, p.x + p.w - kDropPad);
            float ty = p.y + kDropPad + kDropTitleH;
            for (const auto& row : HudStatsRows(g)) {
                const float valueX = p.x + p.w - kDropPad - TextW(row.second);
                Text(r, p.x + kDropPad, ty, row.first, kDim, valueX - kCharW);
                Text(r, valueX, ty, row.second, kWhite, p.x + p.w - kDropPad);
                ty += kStatsRowH;
            }
        }
        if (L.hasSettingsPanel) {
            const SDL_FRect& p = L.settingsPanel;
            Fill(r, p, kPopup);
            Frame(r, p, kPanelLine);
            Text(r, p.x + kDropPad, p.y + kDropPad, "SETTINGS", kTitle, p.x + p.w - kDropPad);
            for (const auto& b : L.headerButtons) {
                if (b.kind == HudButtonKind::SettingToggle) DrawButton(r, b, Inside(b.rect, mx, my));
                else if (b.kind == HudButtonKind::SettingSlider) DrawSlider(r, g, b, Inside(b.rect, mx, my));
            }
        }
    }
    float DrawModeBanner(SDL_Renderer* r, const GameState& g, int windowW) {
        std::string text;
        Color color = kWhite;
        if (g.placement.active) { text = "BUILD  LMB: place  RMB/Esc: cancel"; color = kBuildBanner; }
        else if (g.attackMoveArmed) { text = "ATTACK-MOVE  LMB: target  RMB/Esc: cancel"; color = kAttackBanner; }
        if (text.empty()) return 0.0f;
        const float centered = (static_cast<float>(windowW) - TextW(text)) * 0.5f;
        float x = centered, y = kHudHeaderHeight + 6.0f;
        if (x + TextW(text) + 8.0f > static_cast<float>(windowW) - 216.0f) {
            x = std::max(8.0f, centered);
            y = kHudHeaderHeight + 30.0f;
        }
        Fill(r, { x - 8.0f, y, TextW(text) + 16.0f, 20.0f }, kTextBack);
        Text(r, x, y + 6.0f, text, color);
        return y + 20.0f;
    }
    void DrawAlertBanner(SDL_Renderer* r, const GameState& g, int windowW, float modeBottom) {
        if (g.alertTextTimer <= 0.0f || g.alertText.empty()) return;
        const float x = std::max(8.0f, (static_cast<float>(windowW) - TextW(g.alertText)) * 0.5f);
        const float y = std::max(kHudHeaderHeight + 44.0f, modeBottom + 4.0f);
        const bool flash = static_cast<int>(g.alertTextTimer * 4.0f) % 2 == 0;
        Fill(r, { x - 8.0f, y, TextW(g.alertText) + 16.0f, 20.0f }, kAlertBack);
        Frame(r, { x - 8.0f, y, TextW(g.alertText) + 16.0f, 20.0f }, kAlertFrame);
        Text(r, x, y + 6.0f, g.alertText, flash ? kAlertFlash : kAlertText);
    }
    void DrawNotice(SDL_Renderer* r, const GameState& g, const HudLayout& L, int windowW) {
        if (g.noticeTimer <= 0.0f || g.notice.empty()) return;
        const float centered = (static_cast<float>(windowW) - TextW(g.notice)) * 0.5f;
        float x = centered, y = L.panel.y - kGroupH - 4.0f;
        if (L.hasGroupBar) {
            x = std::max(x, L.groupBar.x + L.groupBar.w + 16.0f);
            if (x + TextW(g.notice) + 8.0f > static_cast<float>(windowW)) {
                x = std::max(8.0f, centered);
                y -= kGroupH + 4.0f;
            }
        }
        Fill(r, { x - 8.0f, y, TextW(g.notice) + 16.0f, kGroupH }, kTextBack);
        Text(r, x, y + 6.0f, g.notice, kNotice);
    }
}
void DrawHud(SDL_Renderer* r, const GameState& g, int windowW, int windowH) {
    const HudLayout L = BuildHudLayout(g, windowW, windowH);
    float mx = 0.0f, my = 0.0f;
    SDL_GetMouseState(&mx, &my);
    DrawHeader(r, g, L, mx, my);
    const float modeBottom = DrawModeBanner(r, g, windowW);
    DrawAlertBanner(r, g, windowW, modeBottom);
    for (const auto& b : L.buttons) {
        if (b.kind == HudButtonKind::Group) DrawButton(r, b, Inside(b.rect, mx, my));
    }
    DrawNotice(r, g, L, windowW);
    Fill(r, L.panel, kPanel);
    SetDrawColor(r, kPanelLine);
    SDL_RenderLine(r, L.panel.x, L.panel.y, L.panel.x + L.panel.w, L.panel.y);
    DrawMinimap(r, g, L.minimap, windowW, windowH);
    const Picked p = PickSelection(g);
    if (!p.units.empty()) DrawUnitInfo(r, g, p, L, mx, my);
    else if (!p.buildings.empty()) DrawBuildingInfo(r, g, p, L, mx, my);
    else if (const Unit* seen = InspectedUnit(g)) {
        if (seen->IsAnimal()) DrawAnimalInfo(r, g, *seen, L);
        else DrawSingleUnitInfo(r, g, *seen, L, TeamUnitColor(seen->team));
    }
    else if (const ResourceNode* node = InspectedResource(g)) DrawResourceInfo(r, g, *node, L);
    else DrawHints(r, L);
    for (const auto& b : L.buttons) {
        if (b.kind == HudButtonKind::Command) DrawButton(r, b, Inside(b.rect, mx, my));
    }
    DrawDropdowns(r, g, L, mx, my);
}
