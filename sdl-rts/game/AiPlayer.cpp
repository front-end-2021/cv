#include "game/AiPlayer.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Ages.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/GameState.h"
#include "game/PathService.h"
#include "game/Production.h"
#include "game/Work.h"
namespace {
    bool Contains(const std::vector<EntityId>& ids, EntityId id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }
    bool IsHall(const GameState& g, const Building& b) {
        return b.typeId >= 0 && b.typeId < g.buildingTypes.Count() && g.buildingTypes.Get(b.typeId).ageUp;
    }
    const Building* FindHall(const GameState& g, Team team) {
        for (const auto& b : g.buildings) if (b.team == team && b.complete && IsHall(g, b)) return &b;
        return nullptr;
    }
    // Nha chinh; mat nha chinh thi lay cong trinh con lai lam tam can cu (de xay lai).
    const Building* FindBase(const GameState& g, Team team) {
        if (const Building* hall = FindHall(g, team)) return hall;
        const Building* any = nullptr;
        for (const auto& b : g.buildings) if (b.team == team && (!any || (b.complete && !any->complete))) any = &b;
        return any;
    }
    class Thinker {
    public:
        Thinker(GameState& g, AiPlayer& ai, const AiScript& script, const Building& hall)
            : g_(g), ai_(ai), script_(script), team_(ai.team), hallId_(hall.id), hallFp_(hall.fp),
            now_(static_cast<float>(g.tickCount) * kTickDt) {
            FloodFromHall();
        }
        void Run() {
            WatchSites();
            RunPlan();
            AssignBuilders();
            AssignGatherers();
            RallyNewUnits();
            Defend();
            Attack();
        }
    private:
        GameState& g_;
        AiPlayer& ai_;
        const AiScript& script_;
        Team team_;
        EntityId hallId_;
        Footprint hallFp_;
        float now_;
        ResourceCost reserved_;
        std::vector<char> reach_;

        bool Mine(const Unit& u) const { return u.team == team_ && u.IsAlive() && u.state != UnitState::Dead; }
        bool Reachable(int r, int c) const {
            return r >= 0 && c >= 0 && r < g_.map.rows && c < g_.map.cols && reach_[static_cast<size_t>(r) * static_cast<size_t>(g_.map.cols) + static_cast<size_t>(c)];
        }
        void FloodFromHall() {
            const TileMap& m = g_.map;
            reach_.assign(static_cast<size_t>(m.rows) * static_cast<size_t>(m.cols), 0);
            std::vector<int> stack;
            auto visit = [&](int r, int c) {
                if (!m.IsWalkableTile(r, c)) return;
                char& cell = reach_[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
                if (cell) return;
                cell = 1;
                stack.push_back(r * m.cols + c);
            };
            ForRing(hallFp_.row, hallFp_.col, hallFp_.w, hallFp_.h, visit);
            while (!stack.empty()) {
                const int r = stack.back() / m.cols, c = stack.back() % m.cols;
                stack.pop_back();
                visit(r - 1, c); visit(r + 1, c); visit(r, c - 1); visit(r, c + 1);
            }
        }
        // Di vong quanh vien ngoai cua khoi, theo thu tu lien tiep.
        template <class F>
        static void ForRing(int row, int col, int w, int h, F f) {
            for (int c = col - 1; c <= col + w; ++c) f(row - 1, c);
            for (int r = row; r <= row + h; ++r) f(r, col + w);
            for (int c = col + w - 1; c >= col - 1; --c) f(row + h, c);
            for (int r = row + h - 1; r >= row; --r) f(r, col - 1);
        }
        bool ReachableAround(const Footprint& fp) const {
            bool ok = false;
            ForRing(fp.row, fp.col, fp.w, fp.h, [&](int r, int c) { ok = ok || Reachable(r, c); });
            return ok;
        }

        // ----- Tien -----
        bool Affordable(const ResourceCost& c) const {
            return (c.gold == 0 || c.gold + reserved_.gold <= g_.Gold(team_)) &&
                (c.wood == 0 || c.wood + reserved_.wood <= g_.Wood(team_)) &&
                (c.food == 0 || c.food + reserved_.food <= g_.Food(team_));
        }
        // De danh tien cho viec dung truoc trong kich ban, tru khi ban do khong con cho lay thu dang thieu.
        void Reserve(const ResourceCost& c) {
            if (c.gold > g_.Gold(team_) && !HasSource(ResourceKind::Gold)) return;
            if (c.wood > g_.Wood(team_) && !HasSource(ResourceKind::Wood)) return;
            if (c.food > g_.Food(team_) && !HasSource(ResourceKind::Food)) return;
            reserved_ += c;
        }

        // ----- Kich ban -----
        int CountUnitType(int type) const {
            int n = 0;
            for (const auto& u : g_.units) if (Mine(u) && u.typeId == type) ++n;
            for (const auto& b : g_.buildings) {
                if (b.team != team_) continue;
                for (const auto& q : b.queue) if (q.unitType == type) ++n;
            }
            return n;
        }
        int CountBuildingType(int type) const {
            return static_cast<int>(std::count_if(g_.buildings.begin(), g_.buildings.end(),
                [&](const Building& b) { return b.team == team_ && b.typeId == type; }));
        }
        int OpenSites() const {
            return static_cast<int>(std::count_if(g_.buildings.begin(), g_.buildings.end(),
                [&](const Building& b) { return b.team == team_ && !b.complete; }));
        }
        int WorkerCount() const {
            return static_cast<int>(std::count_if(g_.units.begin(), g_.units.end(), [&](const Unit& u) { return Mine(u) && u.IsWorker(); }));
        }
        bool AgeUpFundedNow() const {
            const int next = g_.Age(team_) + 1;
            const AgeLevel* a = g_.ages.Find(next);
            if (!a || a->locked || IsTeamAgingUp(g_, team_)) return false;
            const bool due = std::any_of(script_.tasks.begin(), script_.tasks.end(), [&](const AiTask& t) {
                return t.time <= now_ && t.action == AiAction::AgeUp && t.count >= next;
            });
            return due && CountedAgeBuildings(g_, team_, next) >= a->NeededTypes() && CanAfford(g_, team_, ResourceCost{ a->gold, a->wood, a->food });
        }
        void RunPlan() {
            const bool holdHall = AgeUpFundedNow();
            for (int t = 0; t < g_.buildingTypes.Count(); ++t) if (g_.buildingTypes.Get(t).ageUp) { Build(t, 1); break; }
            if (script_.autoHouse) KeepHousing();
            for (const auto& t : script_.tasks) {
                if (t.time > now_) break;
                switch (t.action) {
                case AiAction::Train: Train(t, holdHall); break;
                case AiAction::Build: Build(g_.buildingTypes.IndexOf(t.type), t.count); break;
                case AiAction::AgeUp: AgeUp(t.count); break;
                case AiAction::Gather:
                case AiAction::Attack: break;
                }
            }
        }
        void KeepHousing() {
            const int cap = SupplyCap(g_, team_);
            if (cap >= script_.maxPop || SupplyUsed(g_, team_) + 2 < cap) return;
            const int house = g_.buildingTypes.IndexOf("House");
            if (house < 0) return;
            for (const auto& b : g_.buildings) if (b.team == team_ && !b.complete && b.typeId == house) return;
            Build(house, CountBuildingType(house) + 1);
        }
        void Train(const AiTask& t, bool holdHall) {
            const int type = g_.unitTypes.IndexOf(t.type);
            if (type < 0) return;
            const UnitType& ut = g_.unitTypes.Get(type);
            for (int have = CountUnitType(type); have < t.count; ++have) {
                if (SupplyUsed(g_, team_) + ut.supply > std::min(script_.maxPop, SupplyCap(g_, team_))) return;
                const Building* best = nullptr;
                for (const auto& b : g_.buildings) {
                    if (b.team != team_ || !b.complete || b.agingUp || b.queue.size() >= 2 || !CanProduce(g_, b, type)) continue;
                    if (holdHall && IsHall(g_, b)) continue;
                    if (!best || b.queue.size() < best->queue.size()) best = &b;
                }
                if (!best) return;
                if (!Affordable(TrainCost(ut))) { Reserve(TrainCost(ut)); return; }
                if (EnqueueUnit(g_, best->id, type) != EnqueueResult::Ok) return;
            }
        }
        void AgeUp(int target) {
            if (g_.Age(team_) >= target) return;
            const AgeUpResult r = CheckAgeUp(g_, hallId_);
            if (r == AgeUpResult::Ok) { StartAgeUp(g_, hallId_); return; }
            const AgeLevel* a = g_.ages.Find(g_.Age(team_) + 1);
            const bool saving = r == AgeUpResult::QueueBusy || r == AgeUpResult::NotEnoughFood || r == AgeUpResult::NotEnoughGold || r == AgeUpResult::NotEnoughWood;
            if (a && saving) Reserve(ResourceCost{ a->gold, a->wood, a->food });
        }
        void Build(int type, int count) {
            if (type < 0 || CountBuildingType(type) >= count || OpenSites() >= 2 || WorkerCount() == 0) return;
            if (!IsBuildingUnlocked(g_, type, team_) || MissingPrerequisite(g_, type, team_) >= 0) return;
            const ResourceCost cost = BuildCost(g_.buildingTypes.Get(type));
            if (!Affordable(cost)) { Reserve(cost); return; }
            int row = 0, col = 0;
            if (FindSpot(type, row, col)) PlaceBuilding(g_, type, row, col, team_, false);
        }

        // ----- Cho dat nha -----
        const Building* NearestDepot(float x, float y, unsigned cargo) const { return FindNearestDepot(g_, team_, x, y, cargo); }
        // Kho phu dat canh nguon tai nguyen con xa kho; loai khac dat quanh nha chinh.
        void DepotAnchor(const BuildingType& type, int& row, int& col, int& radius) const {
            float best = 1e30f;
            for (const auto& n : g_.resources) {
                const unsigned cargo = CargoBit(n.kind, n.carcass);
                if (n.carcass || n.Depleted() || n.kind == ResourceKind::Stone || !(type.accepts & cargo) || !ReachableAround(n.fp)) continue;
                const float fromHall = std::hypot(n.fp.CenterX() - hallFp_.CenterX(), n.fp.CenterY() - hallFp_.CenterY());
                if (fromHall > static_cast<float>(kAiGatherRange) * g_.map.tileSize) continue;
                const Building* depot = NearestDepot(n.fp.CenterX(), n.fp.CenterY(), cargo);
                const bool served = depot && depot->fp.DistanceToPoint(n.fp.CenterX(), n.fp.CenterY()) < 4.0f * g_.map.tileSize;
                const float score = fromHall + (served ? 1e6f : 0.0f) + (n.kind == ResourceKind::Gold ? 256.0f : 0.0f);
                if (score < best) { best = score; row = n.fp.row; col = n.fp.col; radius = 6; }
            }
        }
        bool FindSpot(int typeIndex, int& outRow, int& outCol) const {
            const BuildingType& type = g_.buildingTypes.Get(typeIndex);
            const bool depot = type.IsDropoff() && !type.ageUp;
            int row = hallFp_.row + hallFp_.h / 2, col = hallFp_.col + hallFp_.w / 2;
            int radius = type.shore ? kAiDockRadius : kAiBuildRadius;
            if (depot) DepotAnchor(type, row, col, radius);
            float best = 1e30f;
            for (int r = row - radius - type.height + 1; r <= row + radius; ++r) {
                for (int c = col - radius - type.width + 1; c <= col + radius; ++c) {
                    const float d = std::hypot(static_cast<float>(r) + static_cast<float>(type.height - 1) * 0.5f - static_cast<float>(row),
                        static_cast<float>(c) + static_cast<float>(type.width - 1) * 0.5f - static_cast<float>(col));
                    if (d >= best || Contains(ai_.badSpots, SpotKey(r, c)) || !SpotFits(type, depot, r, c)) continue;
                    if (CheckPlacement(g_, typeIndex, r, c, team_) != PlaceResult::Ok) continue;
                    best = d;
                    outRow = r;
                    outCol = c;
                }
            }
            return best < 1e30f;
        }
        
        EntityId SpotKey(int r, int c) const { return static_cast<EntityId>(r * g_.map.cols + c); }
        // Chua loi di quanh nha va khong bit duong: phan di duoc quanh vien phai lien mot khuc va toi duoc tu nha chinh.
        bool SpotFits(const BuildingType& type, bool depot, int row, int col) const {
            for (const auto& b : g_.buildings) {
                if (row <= b.fp.row + b.fp.h && b.fp.row <= row + type.height && col <= b.fp.col + b.fp.w && b.fp.col <= col + type.width) return false;
            }
            std::vector<char> walk;
            bool open = true, reached = false;
            ForRing(row, col, type.width, type.height, [&](int r, int c) {
                walk.push_back(g_.map.IsWalkableTile(r, c));
                open = open && walk.back();
                reached = reached || Reachable(r, c);
            });
            if (!reached || (!depot && !type.shore && !open)) return false;
            int groups = 0;
            for (size_t i = 0; i < walk.size(); ++i) if (walk[i] && !walk[(i + walk.size() - 1) % walk.size()]) ++groups;
            return groups <= 1;
        }

        // ----- Mong va tho xay -----
        void WatchSites() {
            std::vector<AiSite> next;
            std::vector<EntityId> giveUp;
            for (const auto& b : g_.buildings) {
                if (b.team != team_ || b.complete) continue;
                AiSite s{ b.id, b.progress, 0.0f };
                for (const auto& old : ai_.sites) {
                    if (old.id == b.id && old.progress == b.progress) s.stalled = old.stalled + kAiThinkInterval;
                }
                if (s.stalled >= kAiSiteStall) {
                    giveUp.push_back(b.id);
                    ai_.badSpots.push_back(SpotKey(b.fp.row, b.fp.col));
                }
                else next.push_back(s);
            }
            for (EntityId id : giveUp) CancelConstruction(g_, id);
            ai_.sites = std::move(next);
        }
        void AssignBuilders() {
            const int perSite = std::max(1, std::min(script_.builders, WorkerCount() / 2));
            for (const auto& b : g_.buildings) {
                if (b.team != team_ || b.complete) continue;
                int building = 0;
                for (const auto& u : g_.units) if (Mine(u) && u.job.kind == JobKind::Build && u.job.target == b.id) ++building;
                for (; building < perSite; ++building) {
                    Unit* best = nullptr;
                    float bestDist = 1e30f;
                    for (auto& u : g_.units) {
                        if (!Mine(u) || !u.IsWorker() || u.job.kind == JobKind::Build) continue;
                        const float d = b.fp.DistanceToPoint(u.x, u.y) + (u.carrying > 0 ? 128.0f : 0.0f);
                        if (d < bestDist) { bestDist = d; best = &u; }
                    }
                    if (!best) return;
                    OrderBuild(*best, b.id);
                }
            }
        }

        // ----- Khai thac -----
        bool Dangerous(float x, float y) const {
            for (const auto& u : g_.units) {
                if (u.team == Team::Neutral && u.IsAlive() && u.temper == Temper::Normal && std::hypot(u.x - x, u.y - y) < 5.0f * g_.map.tileSize) return true;
            }
            for (const auto& b : g_.buildings) {
                if (!AreAllied(b.team, team_) && b.fp.DistanceToPoint(x, y) < 6.0f * g_.map.tileSize) return true;
            }
            return false;
        }
        float SourceScore(float x, float y, unsigned cargo, const Unit* worker) const {
            const Building* depot = NearestDepot(x, y, cargo);
            if (!depot) return 1e30f;
            const float carry = depot->fp.DistanceToPoint(x, y);
            if (carry > static_cast<float>(kAiGatherRange) * g_.map.tileSize || Dangerous(x, y)) return 1e30f;
            return carry * 2.0f + (worker ? std::hypot(worker->x - x, worker->y - y) * 0.5f : 0.0f);
        }
        const ResourceNode* BestNode(ResourceKind kind, const Unit* worker) const {
            const ResourceNode* best = nullptr;
            float bestScore = 1e30f;
            for (const auto& n : g_.resources) {
                if (n.kind != kind || n.Depleted() || !ReachableAround(n.fp)) continue;
                float score = SourceScore(n.fp.CenterX(), n.fp.CenterY(), CargoBit(n.kind, n.carcass), worker);
                if (score >= bestScore) continue;
                if (worker) {
                    for (const auto& u : g_.units) if (Mine(u) && u.id != worker->id && u.job.kind == JobKind::Gather && u.job.target == n.id) score += 64.0f;
                }
                if (score < bestScore) { bestScore = score; best = &n; }
            }
            return best;
        }
        const Unit* BestGame(const Unit* worker) const {
            const Unit* best = nullptr;
            float bestScore = 1e30f;
            for (const auto& a : g_.units) {
                if (a.team != Team::Neutral || !a.IsAlive() || a.temper != Temper::Flee || a.foodYield <= 0) continue;
                if (!Reachable(static_cast<int>(a.y / g_.map.tileSize), static_cast<int>(a.x / g_.map.tileSize))) continue;
                float score = SourceScore(a.x, a.y, kCargoMeat, worker);
                for (const auto& u : g_.units) if (Mine(u) && u.attackTargetId == a.id) score -= 192.0f;
                if (score < bestScore) { bestScore = score; best = &a; }
            }
            return bestScore < 1e29f ? best : nullptr;
        }
        bool HasSource(ResourceKind kind) const {
            return BestNode(kind, nullptr) != nullptr || (kind == ResourceKind::Food && BestGame(nullptr) != nullptr);
        }
        bool SendToGather(Unit& u, ResourceKind kind) {
            if (const ResourceNode* n = BestNode(kind, &u)) return OrderGather(u, n->id);
            if (kind != ResourceKind::Food) return false;
            const Unit* prey = BestGame(&u);
            if (!prey) return false;
            u.CancelJob();
            u.OrderAttack(prey->id);
            return true;
        }
        // Tra ve loai tai nguyen tho dang lay, -1 = ranh, -2 = dang ban viec khac.
        int WorkOf(const Unit& u) const {
            if (u.job.kind == JobKind::Build) return -2;
            if (u.job.kind == JobKind::Gather) {
                const ResourceNode* n = g_.FindResource(u.job.target);
                return static_cast<int>(n ? n->kind : u.job.resource);
            }
            if (u.HasTarget()) {
                const Unit* prey = g_.FindUnit(u.attackTargetId);
                return prey && prey->team == Team::Neutral ? static_cast<int>(ResourceKind::Food) : -2;
            }
            return -1;
        }
        void AssignGatherers() {
            const AiTask* plan = nullptr;
            for (const auto& t : script_.tasks) if (t.time <= now_ && t.action == AiAction::Gather) plan = &t;
            float share[kResourceKindCount] = {};
            float total = 0.0f;
            for (int pass = 0; pass < 2 && total <= 0.0f; ++pass) {
                for (int k = 0; k < kResourceKindCount; ++k) {
                    const ResourceKind kind = static_cast<ResourceKind>(k);
                    float want = plan && pass == 0 ? static_cast<float>(plan->share[k]) : (kind == ResourceKind::Stone ? 0.0f : 1.0f);
                    if (want > 0.0f && !HasSource(kind)) want = 0.0f;
                    share[k] = want;
                    total += want;
                }
            }
            int busy[kResourceKindCount] = {};
            int workers = 0;
            std::vector<EntityId> idle;
            for (const auto& u : g_.units) {
                if (!Mine(u) || !u.IsWorker()) continue;
                const int work = WorkOf(u);
                if (work == -2) continue;
                ++workers;
                if (work >= 0) ++busy[work];
                else idle.push_back(u.id);
            }
            auto gap = [&](int k) { return share[k] / total * static_cast<float>(workers) - static_cast<float>(busy[k]); };
            auto neediest = [&] {
                int best = -1;
                for (int k = 0; k < kResourceKindCount; ++k) if (share[k] > 0.0f && (best < 0 || gap(k) > gap(best))) best = k;
                return best;
            };
            for (EntityId id : idle) {
                Unit& u = *g_.FindUnit(id);
                if (u.carrying > 0) {
                    if (const Building* depot = NearestDepot(u.x, u.y, CargoOf(u))) { OrderReturnCargo(u, depot->id); continue; }
                }
                if (total <= 0.0f) continue;
                const int k = neediest();
                if (SendToGather(u, static_cast<ResourceKind>(k))) ++busy[k];
            }
            if (!idle.empty() || total <= 0.0f) return;
            const int need = neediest();
            if (gap(need) < 1.0f) return;
            for (auto& u : g_.units) {
                if (!Mine(u) || !u.IsWorker() || u.carrying > 0) continue;
                const int work = WorkOf(u);
                if (work < 0 || work == need || gap(work) > -0.5f) continue;
                SendToGather(u, static_cast<ResourceKind>(need));
                return;
            }
        }

        // ----- Quan doi -----
        bool Military(const Unit& u) const { return Mine(u) && !u.IsWorker(); }
        bool NearestVictim(float x, float y, bool naval, Waypoint& out) const {
            float bestDist = 1e30f;
            for (const auto& u : g_.units) {
                if (AreAllied(u.team, team_) || u.team == Team::Neutral || !u.IsAlive() || (u.naval && !naval)) continue;
                const float d = std::hypot(u.x - x, u.y - y);
                if (d < bestDist) { bestDist = d; out = { u.x, u.y }; }
            }
            for (const auto& b : g_.buildings) {
                if (AreAllied(b.team, team_) || b.team == Team::Neutral) continue;
                const float d = b.fp.DistanceToPoint(x, y);
                if (d < bestDist) { bestDist = d; out = { b.x, b.y }; }
            }
            return bestDist < 1e30f;
        }
        // Cac o trong gan diem tap ket (phia truoc nha chinh, huong ve doi thu), khong sat cong trinh.
        std::vector<Waypoint> RallySpots(size_t want) const {
            const float ts = g_.map.tileSize;
            float gx = hallFp_.CenterX(), gy = hallFp_.CenterY();
            float dx = g_.map.WorldW() * 0.5f - gx, dy = g_.map.WorldH() * 0.5f - gy;
            const float len = std::max(1.0f, std::hypot(dx, dy));
            gx += dx / len * 6.0f * ts;
            gy += dy / len * 6.0f * ts;
            std::vector<std::pair<float, Waypoint>> spots;
            for (int r = 0; r < g_.map.rows; ++r) {
                for (int c = 0; c < g_.map.cols; ++c) {
                    if (!Reachable(r, c)) continue;
                    const Waypoint p{ (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
                    const float d = std::hypot(p.x - gx, p.y - gy);
                    if (d > 10.0f * ts) continue;
                    const bool nearBuilding = std::any_of(g_.buildings.begin(), g_.buildings.end(), [&](const Building& b) { return b.fp.DistanceToPoint(p.x, p.y) < ts; });
                    if (!nearBuilding) spots.push_back({ d, p });
                }
            }
            std::sort(spots.begin(), spots.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            if (spots.size() > want) spots.resize(want);
            std::vector<Waypoint> out;
            for (const auto& s : spots) out.push_back(s.second);
            return out;
        }
        void RallyNewUnits() {
            ai_.known.erase(std::remove_if(ai_.known.begin(), ai_.known.end(), [&](EntityId id) { return !g_.FindUnit(id); }), ai_.known.end());
            std::vector<Waypoint> spots;
            for (auto& u : g_.units) {
                if (!Mine(u) || Contains(ai_.known, u.id)) continue;
                ai_.known.push_back(u.id);
                if (u.IsWorker()) { u.hasHome = false; continue; }
                if (u.naval) continue;
                if (spots.empty()) spots = RallySpots(48);
                if (spots.empty()) continue;
                u.hasHome = true;
                u.home = spots[static_cast<size_t>(ai_.ralliedCount++) % spots.size()];
            }
        }
        void Defend() {
            const Unit* threat = nullptr;
            float bestDist = kAiDefendRadius;
            for (const auto& u : g_.units) {
                if (AreAllied(u.team, team_) || u.team == Team::Neutral || !u.IsAlive() || u.naval) continue;
                for (const auto& b : g_.buildings) {
                    if (b.team != team_) continue;
                    const float d = b.fp.DistanceToPoint(u.x, u.y);
                    if (d < bestDist) { bestDist = d; threat = &u; }
                }
            }
            if (!threat) return;
            const float tx = threat->x, ty = threat->y;
            for (auto& u : g_.units) {
                if (!Military(u) || u.naval || u.HasTarget() || u.IsAttackMoving() || Contains(ai_.wave, u.id)) continue;
                OrderAttackMoveTo(g_, u, tx, ty);
            }
        }
        void SendAtVictim(Unit& u) {
            Waypoint goal{ 0.0f, 0.0f };
            if (!NearestVictim(u.x, u.y, u.naval, goal)) return;
            if (u.naval && !NearestWater(goal.x, goal.y, goal)) return;
            OrderAttackMoveTo(g_, u, goal.x, goal.y);
        }
        bool NearestWater(float x, float y, Waypoint& out) const {
            const float ts = g_.map.tileSize;
            float best = 1e30f;
            for (int r = 0; r < g_.map.rows; ++r) {
                for (int c = 0; c < g_.map.cols; ++c) {
                    if (!g_.map.IsNavigableTile(r, c)) continue;
                    const Waypoint p{ (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
                    const float d = std::hypot(p.x - x, p.y - y);
                    if (d < best) { best = d; out = p; }
                }
            }
            return best < 1e30f;
        }
        void Attack() {
            auto& wave = ai_.wave;
            wave.erase(std::remove_if(wave.begin(), wave.end(), [&](EntityId id) {
                const Unit* u = g_.FindUnit(id);
                return !u || !Mine(*u);
            }), wave.end());
            // Con it qua hoac het doi thu thi rut: tha ra, linh tu ve diem tap ket.
            Waypoint nearest{ 0.0f, 0.0f };
            const bool victims = NearestVictim(hallFp_.CenterX(), hallFp_.CenterY(), false, nearest);
            if (!victims || static_cast<int>(wave.size()) * 4 <= ai_.waveStart) { wave.clear(); ai_.waveStart = 0; }
            for (EntityId id : wave) {
                Unit& u = *g_.FindUnit(id);
                if (!u.HasTarget() && !u.IsAttackMoving() && u.state != UnitState::Attack) SendAtVictim(u);
            }
            if (victims) LaunchWave();
        }
        // Den gio va du quan thi xuat dot moi; dot truoc con dang danh thi dot nay la tiep vien.
        void LaunchWave() {
            auto& wave = ai_.wave;
            const AiTask* task = nullptr;
            int index = 0;
            for (; index < static_cast<int>(script_.tasks.size()); ++index) {
                if (index >= ai_.nextAttack && script_.tasks[static_cast<size_t>(index)].action == AiAction::Attack) {
                    task = &script_.tasks[static_cast<size_t>(index)];
                    break;
                }
            }
            if (!task && (script_.attackRepeat <= 0.0f || ai_.lastAttackSize == 0)) return;
            const float due = task ? task->time : ai_.nextRepeat;
            if (now_ < due) return;
            int size = task ? task->count : ai_.lastAttackSize + script_.attackGrow;
            if (now_ > due + kAiAttackPatience) size = std::max(1, size / 2);
            std::vector<std::pair<float, EntityId>> land;
            std::vector<EntityId> ships;
            for (const auto& u : g_.units) {
                if (!Military(u) || Contains(wave, u.id)) continue;
                if (u.naval) ships.push_back(u.id);
                else land.push_back({ hallFp_.DistanceToPoint(u.x, u.y), u.id });
            }
            const int spare = static_cast<int>(land.size()) - script_.defenders;
            if (spare < size) return;
            const size_t before = wave.size();
            std::sort(land.begin(), land.end());
            for (size_t i = static_cast<size_t>(script_.defenders); i < land.size(); ++i) wave.push_back(land[i].second);
            wave.insert(wave.end(), ships.begin(), ships.end());
            ai_.waveStart = static_cast<int>(wave.size());
            ai_.lastAttackSize = task ? task->count : size;
            ai_.nextAttack = index + 1;
            ai_.nextRepeat = now_ + script_.attackRepeat;
            ++ai_.wavesSent;
            for (size_t i = before; i < wave.size(); ++i) SendAtVictim(*g_.FindUnit(wave[i]));
        }
    };
}
namespace {
    int FindScript(const GameState& g, const std::string& name) {
        for (size_t i = 0; i < g.aiScripts.size(); ++i) if (!name.empty() && g.aiScripts[i].name == name) return static_cast<int>(i);
        return -1;
    }
    // @nation trong map thang nuoc boc san.
    int EnemyScript(const GameState& g) {
        const int fromMap = FindScript(g, g.map.enemyNation);
        return fromMap >= 0 ? fromMap : FindScript(g, g.aiNation);
    }
    bool StartAi(GameState& g, AiPlayer& ai, int script) {
        if (g.aiScripts.empty() || !FindHall(g, ai.team)) return false;
        ai.script = std::max(0, script);
        ai.active = true;
        g.Gold(ai.team) = g.map.startGold;
        g.Food(ai.team) = g.map.startFood;
        g.Wood(ai.team) = g.map.startWood;
        g.Stone(ai.team) = g.map.startStone;
        for (auto& u : g.units) {
            if (u.team != ai.team) continue;
            ai.known.push_back(u.id);
            if (u.IsWorker()) u.hasHome = false;
        }
        return true;
    }
    // Phe co can cu do PlaceTeamHalls dat. Khong co nha chinh (map het cho) thi bo qua.
    void StartExtraAi(GameState& g, std::vector<AiPlayer>& list, Team team, const std::string& nation, int slot) {
        AiPlayer ai;
        ai.team = team;
        // Lech nhip suy nghi de cac phe khong cung tinh trong mot tick.
        ai.thinkTimer = kAiThinkInterval * static_cast<float>(slot + 1) / static_cast<float>(kMaxAllies + kMaxEnemies);
        if (!StartAi(g, ai, FindScript(g, nation))) return;
        // Map khong cho von (vd. Map01) thi van can du tien de lap nghiep.
        g.Gold(team) = std::max(g.Gold(team), kExtraMinGold);
        g.Food(team) = std::max(g.Food(team), kExtraMinFood);
        g.Wood(team) = std::max(g.Wood(team), kExtraMinWood);
        SDL_Log("%s choi nuoc %s.", IsAllyTeam(team) ? "Mot dong minh" : "Mot phe dich nua", NationTitle(g, nation).c_str());
        list.push_back(std::move(ai));
    }
    void UpdateOne(GameState& g, AiPlayer& ai, float dt) {
        if (!ai.active) return;
        ai.thinkTimer -= dt;
        if (ai.thinkTimer > 0.0f) return;
        ai.thinkTimer = kAiThinkInterval;
        const Building* hall = FindBase(g, ai.team);
        if (!hall) return;
        Thinker(g, ai, g.aiScripts[static_cast<size_t>(ai.script)], *hall).Run();
    }
}
void AssignNationBonuses(GameState& g) {
    for (auto& b : g.bonus) b = NationBonus{};
    if (g.aiScripts.empty()) return;
    // AI khong tim thay nuoc thi choi kich ban dau tien, nen diem manh cung lay theo do.
    auto assign = [&](Team team, int script) { g.bonus[static_cast<int>(team)] = g.aiScripts[static_cast<size_t>(std::max(0, script))].bonus; };
    const int mine = FindScript(g, g.playerNation);
    if (mine >= 0) assign(Team::Player, mine);
    for (int i = 0; i < kMaxAllies && i < static_cast<int>(g.allyNations.size()); ++i) assign(AllyTeam(i), FindScript(g, g.allyNations[static_cast<size_t>(i)]));
    for (int i = 0; i < kMaxEnemies - 1 && i < static_cast<int>(g.extraEnemyNations.size()); ++i) assign(EnemyTeam(i + 1), FindScript(g, g.extraEnemyNations[static_cast<size_t>(i)]));
    // Phe dich chi dung gac (khong co nha chinh) thi khong thuoc nuoc nao.
    const bool enemyHall = std::any_of(g.map.buildings.begin(), g.map.buildings.end(), [&](const BuildingSpawn& s) {
        const int type = g.buildingTypes.IndexOf(s.type);
        return s.team == Team::Enemy && type >= 0 && g.buildingTypes.Get(type).ageUp;
    });
    if (enemyHall) assign(Team::Enemy, EnemyScript(g));
}
void ResetAiPlayer(GameState& g) {
    g.enemyAi = AiPlayer{};
    if (StartAi(g, g.enemyAi, EnemyScript(g))) SDL_Log("Phe dich choi nuoc %s.", EnemyNationTitle(g).c_str());
    g.allyAis.clear();
    g.extraEnemyAis.clear();
    for (int i = 0; i < kMaxAllies && i < static_cast<int>(g.allyNations.size()); ++i) StartExtraAi(g, g.allyAis, AllyTeam(i), g.allyNations[static_cast<size_t>(i)], i);
    for (int i = 0; i < kMaxEnemies - 1 && i < static_cast<int>(g.extraEnemyNations.size()); ++i) {
        StartExtraAi(g, g.extraEnemyAis, EnemyTeam(i + 1), g.extraEnemyNations[static_cast<size_t>(i)], kMaxAllies + i);
    }
}
void UpdateAiPlayer(GameState& g, float dt) {
    if (g.result != MatchResult::Playing) return;
    UpdateOne(g, g.enemyAi, dt);
    for (auto& ai : g.allyAis) UpdateOne(g, ai, dt);
    for (auto& ai : g.extraEnemyAis) UpdateOne(g, ai, dt);
}
std::string EnemyNationTitle(const GameState& g) {
    return g.enemyAi.active ? g.aiScripts[static_cast<size_t>(g.enemyAi.script)].DisplayName() : std::string();
}
std::string NationTitle(const GameState& g, const std::string& name) {
    const int i = FindScript(g, name);
    return i >= 0 ? g.aiScripts[static_cast<size_t>(i)].DisplayName() : name;
}
