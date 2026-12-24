#include "MapGen.h"
#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>
#include <vector>
namespace {
    constexpr int kDirRow[4] = { -1, 1, 0, 0 };
    constexpr int kDirCol[4] = { 0, 0, -1, 1 };
    constexpr int kMinIslandTiles = 10;
    constexpr int kBaseTownhallTiles = 3;
    std::size_t Idx(int row, int col, int cols) { return static_cast<std::size_t>(row) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(col); }
    std::uint32_t Mix(std::uint32_t x) {
        x ^= x >> 16; x *= 0x85EBCA6BU;
        x ^= x >> 13; x *= 0xC2B2AE35U;
        x ^= x >> 16;
        return x;
    }
    std::uint32_t Hash3(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        return Mix(a * 0x9E3779B1U + Mix(b + 0x7F4A7C15U) + Mix(c * 0x85EBCA77U + 0x165667B1U));
    }
    class Rng {
    public:
        explicit Rng(std::uint32_t seed) : state_(Mix(seed ^ 0xA5A5A5A5U)) {}
        std::uint32_t Next() { state_ += 0x9E3779B9U; return Mix(state_); }
        int Int(int lo, int hi) {
            if (hi <= lo) return lo;
            return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1));
        }
        bool Chance(int percent) { return static_cast<int>(Next() % 100U) < percent; }
        template <class T> void Shuffle(std::vector<T>& v) {
            for (std::size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[static_cast<std::size_t>(Next() % static_cast<std::uint32_t>(i))]);
        }
    private:
        std::uint32_t state_;
    };
    constexpr std::int64_t kOne = 65536;
    std::int64_t Lattice(int gx, int gy, std::uint32_t seed) {
        return static_cast<std::int64_t>(Hash3(static_cast<std::uint32_t>(gx), static_cast<std::uint32_t>(gy), seed) & 0xFFFFU);
    }
    std::int64_t Smooth(std::int64_t t) { return ((t * t / kOne) * (3 * kOne - 2 * t)) / kOne; }
    std::int64_t Lerp(std::int64_t a, std::int64_t b, std::int64_t t) { return a + (b - a) * t / kOne; }
    int ValueNoise(int x, int y, int cell, std::uint32_t seed) {
        const int gx = x / cell, gy = y / cell;
        const std::int64_t fx = Smooth(static_cast<std::int64_t>(x % cell) * kOne / cell);
        const std::int64_t fy = Smooth(static_cast<std::int64_t>(y % cell) * kOne / cell);
        const std::int64_t top = Lerp(Lattice(gx, gy, seed), Lattice(gx + 1, gy, seed), fx);
        const std::int64_t bottom = Lerp(Lattice(gx, gy + 1, seed), Lattice(gx + 1, gy + 1, seed), fx);
        return static_cast<int>(Lerp(top, bottom, fy));
    }
    int Fractal(int x, int y, int baseCell, std::uint32_t seed) {
        int sum = 0;
        for (int octave = 0; octave < 3; ++octave) {
            const int cell = std::max(2, baseCell >> octave);
            sum += ValueNoise(x, y, cell, seed + static_cast<std::uint32_t>(octave) * 0x1000193U) * (4 >> octave);
        }
        return sum / 7;
    }
    std::vector<std::uint32_t> MakeKeys(int rows, int cols, int baseCell, std::uint32_t seed) {
        std::vector<std::uint32_t> key(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols));
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const std::size_t i = Idx(r, c, cols);
                key[i] = (static_cast<std::uint32_t>(Fractal(c, r, baseCell, seed)) << 10) | (Hash3(static_cast<std::uint32_t>(i), seed, 77U) & 1023U);
            }
        }
        return key;
    }
    std::vector<std::size_t> PickByKey(const std::vector<std::uint32_t>& key, const std::vector<char>& candidate, std::size_t count, bool lowest) {
        std::vector<std::size_t> idx;
        for (std::size_t i = 0; i < key.size(); ++i) {
            if (candidate[i]) idx.push_back(i);
        }
        std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
            if (key[a] != key[b]) return lowest ? key[a] < key[b] : key[a] > key[b];
            return a < b;
         });
        if (idx.size() > count) idx.resize(count);
        return idx;
    }
    struct Regions {
        std::vector<int> label;
        std::vector<int> size;
        int count = 0;
    };
    Regions LabelRegions(const TileMap& m) {
        Regions reg;
        const int rows = m.rows, cols = m.cols;
        reg.label.assign(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols), -1);
        std::vector<int> queue;
        for (int start = 0; start < rows * cols; ++start) {
            if (reg.label[static_cast<std::size_t>(start)] != -1 || !m.IsWalkableTile(start / cols, start % cols)) continue;
            const int id = reg.count++;
            reg.size.push_back(0);
            queue.clear();
            queue.push_back(start);
            reg.label[static_cast<std::size_t>(start)] = id;
            for (std::size_t head = 0; head < queue.size(); ++head) {
                const int cur = queue[head];
                ++reg.size[static_cast<std::size_t>(id)];
                const int r = cur / cols, c = cur % cols;
                for (int d = 0; d < 4; ++d) {
                    const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                    if (!m.IsWalkableTile(nr, nc)) continue;
                    const std::size_t ni = Idx(nr, nc, cols);
                    if (reg.label[ni] != -1) continue;
                    reg.label[ni] = id;
                    queue.push_back(static_cast<int>(ni));
                }
            }
        }
        return reg;
    }
    MapGenParams ClampParams(MapGenParams p) {
        auto clampf = [](float v, float hi) { return v < 0.0f ? 0.0f : (v > hi ? hi : v); };
        p.water = clampf(p.water, 0.50f);
        p.rock = clampf(p.rock, 0.30f);
        if (p.water + p.rock > 0.65f) p.rock = 0.65f - p.water;
        p.desert = clampf(p.desert, 0.60f);
        p.dirt = clampf(p.dirt, 0.40f);
        p.forest = clampf(p.forest, 0.25f);
        p.mines = std::clamp(p.mines, 0, 16);
        p.fruitTrees = std::clamp(p.fruitTrees, 0, 64);
        p.quarries = std::clamp(p.quarries, 0, 16);
        p.startGold = std::max(0, p.startGold);
        p.startFood = std::max(0, p.startFood);
        p.startWood = std::max(0, p.startWood);
        p.startStone = std::max(0, p.startStone);
        return p;
    }
    void CarveRiver(std::vector<Tile>& data, std::vector<char>& unassigned, int rows, int cols, std::uint32_t seed) {
        const bool horizontal = cols >= rows;
        const int length = horizontal ? cols : rows;
        const int across = horizontal ? rows : cols;
        const int width = std::max(2, across / 16);
        const int amp = across / 4;
        const int cell = std::max(6, length / 3);
        const std::uint32_t s = Hash3(seed, 9U, 0U);
        auto at = [&](int t, int a) -> std::size_t { return horizontal ? Idx(a, t, cols) : Idx(t, a, cols); };
        std::vector<int> lo(static_cast<std::size_t>(length)), hi(static_cast<std::size_t>(length));
        int prev = -1;
        for (int t = 0; t < length; ++t) {
            const int n = ValueNoise(t, 7, cell, s);
            const int center = across / 2 + (n - 32768) * amp / 32768;
            const int from = std::min(prev < 0 ? center : prev, center) - width / 2;
            const int to = std::max(prev < 0 ? center : prev, center) + (width - width / 2) - 1;
            lo[static_cast<std::size_t>(t)] = std::max(0, from);
            hi[static_cast<std::size_t>(t)] = std::min(across - 1, to);
            for (int a = lo[static_cast<std::size_t>(t)]; a <= hi[static_cast<std::size_t>(t)]; ++a) {
                data[at(t, a)] = Tile::Water;
                unassigned[at(t, a)] = 0;
            }
            prev = center;
        }
        const int fords = std::max(2, length / 24);
        for (int f = 1; f <= fords; ++f) {
            const int t0 = f * length / (fords + 1);
            for (int t = std::max(0, t0 - 1); t <= std::min(length - 1, t0); ++t) {
                const int from = std::max(0, std::min(lo[static_cast<std::size_t>(t)], t > 0 ? lo[static_cast<std::size_t>(t - 1)] : across) - 1);
                const int to = std::min(across - 1, std::max(hi[static_cast<std::size_t>(t)], t > 0 ? hi[static_cast<std::size_t>(t - 1)] : 0) + 1);
                for (int a = from; a <= to; ++a) {
                    if (data[at(t, a)] == Tile::Water) data[at(t, a)] = Tile::Dirt;
                }
            }
        }
    }
    void DrawRockLines(std::vector<Tile>& data, std::vector<char>& unassigned, int rows, int cols, std::size_t target, std::uint32_t seed) {
        if (target == 0) return;
        Rng rng(seed);
        auto blocked = [&](int r, int c) {
            if (r < 0 || r >= rows || c < 0 || c >= cols) return true;
            const Tile t = data[Idx(r, c, cols)];
            return t == Tile::Water || t == Tile::Rock;
        };
        auto safe = [&](int r, int c) {
            static constexpr int kRingRow[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
            static constexpr int kRingCol[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
            bool walk[8];
            int walkable = 0;
            for (int k = 0; k < 8; ++k) {
                walk[k] = !blocked(r + kRingRow[k], c + kRingCol[k]);
                walkable += walk[k] ? 1 : 0;
            }
            if (walkable == 8) return true;
            int runsWithEdge = 0;
            for (int k = 0; k < 8; ++k) {
                if (!walk[k] || walk[(k + 7) % 8]) continue;
                bool hasEdge = false;
                for (int j = k; j < k + 8 && walk[j % 8]; ++j) hasEdge = hasEdge || (j % 2 == 0);
                if (hasEdge) ++runsWithEdge;
            }
            return runsWithEdge <= 1;
        };
        std::vector<int> inLine(data.size(), 0);
        std::vector<std::size_t> line;
        constexpr int kRecent = 4;
        constexpr int kClearance = 2;
        auto clearAround = [&](int r, int c) {
            for (int rr = r - kClearance; rr <= r + kClearance; ++rr) {
                for (int cc = c - kClearance; cc <= c + kClearance; ++cc) {
                    if (rr < 0 || rr >= rows || cc < 0 || cc >= cols) return false;
                    if (!blocked(rr, cc)) continue;
                    const int pos = inLine[Idx(rr, cc, cols)];
                    if (pos == 0 || static_cast<int>(line.size()) - pos >= kRecent) return false;
                }
            }
            return true;
        };
        static constexpr int kHeadRow[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
        static constexpr int kHeadCol[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
        const int side = std::min(rows, cols);
        const int minLen = 4, maxLen = std::max(8, side / 3);
        std::size_t placed = 0;
        const std::size_t maxAttempts = target * 8 + 64;
        for (std::size_t attempt = 0; attempt < maxAttempts && placed < target; ++attempt) {
            int r = rng.Int(0, rows - 1), c = rng.Int(0, cols - 1);
            if (blocked(r, c) || !unassigned[Idx(r, c, cols)] || !clearAround(r, c)) continue;
            int heading = rng.Int(0, 7);
            const int length = rng.Int(minLen, maxLen);
            line.clear();
            auto put = [&](int rr, int cc) {
                if (blocked(rr, cc) || !unassigned[Idx(rr, cc, cols)] || !clearAround(rr, cc) || !safe(rr, cc)) return false;
                const std::size_t i = Idx(rr, cc, cols);
                data[i] = Tile::Rock;
                line.push_back(i);
                inLine[i] = static_cast<int>(line.size());
                return true;
            };
            put(r, c);
            while (static_cast<int>(line.size()) < length && placed + line.size() < target) {
                if (rng.Chance(25)) heading = (heading + (rng.Chance(50) ? 1 : 7)) % 8;
                const int dr = kHeadRow[heading], dc = kHeadCol[heading];
                if (dr != 0 && dc != 0) {
                    if (!put(r + dr, c)) break;
                    r += dr;
                    if (static_cast<int>(line.size()) >= length) break;
                    if (!put(r, c + dc)) break;
                    c += dc;
                } else {
                    if (!put(r + dr, c + dc)) break;
                    r += dr; c += dc;
                }
            }
            for (std::size_t i : line) inLine[i] = 0;
            if (static_cast<int>(line.size()) < 3) {
                for (std::size_t i : line) data[i] = Tile::Grass;
                continue;
            }
            for (std::size_t i : line) unassigned[i] = 0;
            placed += line.size();
        }
    }
    std::vector<Tile> GenerateTerrain(int rows, int cols, const MapGenParams& p) {
        const std::size_t total = static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols);
        const int side = std::min(rows, cols);
        auto countOf = [&](float fraction) { return static_cast<std::size_t>(fraction * static_cast<float>(total) + 0.5f); };
        std::vector<Tile> data(total, Tile::Grass);
        std::vector<char> unassigned(total, 1);
        auto assign = [&](const std::vector<std::size_t>& picked, Tile t) {
            for (std::size_t i : picked) { data[i] = t; unassigned[i] = 0; }
            };
        if (p.river) CarveRiver(data, unassigned, rows, cols, p.seed);
        assign(PickByKey(MakeKeys(rows, cols, std::max(4, side / 3), Hash3(p.seed, 1U, 0U)), unassigned, countOf(p.water), true), Tile::Water);
        DrawRockLines(data, unassigned, rows, cols, countOf(p.rock), Hash3(p.seed, 2U, 0U));
        assign(PickByKey(MakeKeys(rows, cols, std::max(6, side / 2), Hash3(p.seed, 3U, 0U)), unassigned, countOf(p.desert), false), Tile::Desert);
        assign(PickByKey(MakeKeys(rows, cols, std::max(3, side / 5), Hash3(p.seed, 4U, 0U)), unassigned, countOf(p.dirt), false), Tile::Dirt);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const std::size_t i = Idx(r, c, cols);
                if (data[i] != Tile::Grass) continue;
                bool nearWater = false;
                for (int d = 0; d < 4 && !nearWater; ++d) {
                    const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                    nearWater = nr >= 0 && nr < rows && nc >= 0 && nc < cols && data[Idx(nr, nc, cols)] == Tile::Water;
                }
                if (nearWater && (Hash3(static_cast<std::uint32_t>(i), p.seed, 5U) & 1U)) data[i] = Tile::Dirt;
            }
        }
        return data;
    }
    struct BasePlan {
        int half = 3;
        int pr = 0, pc = 0;
        int er = 0, ec = 0;
    };
    BasePlan PlanBases(int rows, int cols, Rng& rng) {
        BasePlan b;
        b.half = std::clamp(std::min(rows, cols) / 6, 3, 5);
        const int loR = b.half + 1, hiR = rows - b.half - 2;
        const int loC = b.half + 1, hiC = cols - b.half - 2;
        b.pr = loR + rng.Int(0, (hiR - loR) / 4);
        b.pc = loC + rng.Int(0, (hiC - loC) / 4);
        b.er = hiR - rng.Int(0, (hiR - loR) / 4);
        b.ec = hiC - rng.Int(0, (hiC - loC) / 4);
        if (rng.Chance(50)) { b.pc = cols - 1 - b.pc; b.ec = cols - 1 - b.ec; }
        if (rng.Chance(50)) { b.pr = rows - 1 - b.pr; b.er = rows - 1 - b.er; }
        return b;
    }
    void CarveClearing(std::vector<Tile>& data, int rows, int cols, int cr, int cc, int half) {
        for (int r = std::max(0, cr - half); r <= std::min(rows - 1, cr + half); ++r) {
            for (int c = std::max(0, cc - half); c <= std::min(cols - 1, cc + half); ++c) data[Idx(r, c, cols)] = Tile::Grass;
        }
    }
    void FillIsland(TileMap& m, const Regions& reg, int id) {
        std::vector<std::size_t> tiles;
        int water = 0, rock = 0;
        for (std::size_t i = 0; i < reg.label.size(); ++i) {
            if (reg.label[i] != id) continue;
            tiles.push_back(i);
            const int r = static_cast<int>(i) / m.cols, c = static_cast<int>(i) % m.cols;
            for (int d = 0; d < 4; ++d) {
                const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                if (nr < 0 || nr >= m.rows || nc < 0 || nc >= m.cols) continue;
                const Tile t = m.data[Idx(nr, nc, m.cols)];
                if (t == Tile::Water) ++water;
                else if (t == Tile::Rock) ++rock;
            }
        }
        const Tile fill = rock > water ? Tile::Rock : Tile::Water;
        for (std::size_t i : tiles) m.data[i] = fill;
    }
    int BridgeIsland(TileMap& m, const Regions& reg, int id, Rng& rng) {
        const int cols = m.cols;
        const std::size_t total = reg.label.size();
        std::vector<int> dist(total, INT_MAX), parent(total, -1);
        std::vector<char> closed(total, 0);
        std::deque<std::size_t> queue;
        for (std::size_t i = 0; i < total; ++i) {
            if (reg.label[i] == id) { dist[i] = 0; queue.push_back(i); }
        }
        int order[4] = { 0, 1, 2, 3 };
        for (int i = 3; i > 0; --i) std::swap(order[i], order[rng.Int(0, i)]);
        long long target = -1;
        while (!queue.empty()) {
            const std::size_t cur = queue.front();
            queue.pop_front();
            if (closed[cur]) continue;
            closed[cur] = 1;
            const int r = static_cast<int>(cur) / cols, c = static_cast<int>(cur) % cols;
            if (reg.label[cur] != -1 && reg.label[cur] != id) { target = static_cast<long long>(cur); break; }
            for (int k = 0; k < 4; ++k) {
                const int d = order[k];
                const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                if (nr < 0 || nr >= m.rows || nc < 0 || nc >= cols) continue;
                const std::size_t ni = Idx(nr, nc, cols);
                const int cost = m.IsWalkableTile(nr, nc) ? 0 : 1;
                if (dist[cur] + cost >= dist[ni]) continue;
                dist[ni] = dist[cur] + cost;
                parent[ni] = static_cast<int>(cur);
                if (cost == 0) queue.push_front(ni); else queue.push_back(ni);
            }
        }
        if (target < 0) return 0;
        int changed = 0;
        for (int cur = static_cast<int>(target); cur != -1; cur = parent[static_cast<std::size_t>(cur)]) {
            const std::size_t i = static_cast<std::size_t>(cur);
            if (!m.IsWalkableTile(cur / cols, cur % cols)) { m.data[i] = Tile::Dirt; ++changed; }
        }
        return changed;
    }
    void ConnectRegions(TileMap& m, Rng& rng, MapGenStats& st) {
        const int limit = m.rows * m.cols;
        for (int iter = 0; iter < limit; ++iter) {
            const Regions reg = LabelRegions(m);
            if (iter == 0) st.regionsBeforeFix = reg.count;
            if (reg.count <= 1) return;
            int largest = 0;
            for (int i = 1; i < reg.count; ++i) {
                if (reg.size[static_cast<std::size_t>(i)] > reg.size[static_cast<std::size_t>(largest)]) largest = i;
            }
            bool filled = false;
            for (int i = 0; i < reg.count; ++i) {
                if (i == largest || reg.size[static_cast<std::size_t>(i)] >= kMinIslandTiles) continue;
                FillIsland(m, reg, i);
                ++st.islandsFilled;
                filled = true;
            }
            if (filled) continue;
            int smallest = -1;
            for (int i = 0; i < reg.count; ++i) {
                if (i == largest) continue;
                if (smallest < 0 || reg.size[static_cast<std::size_t>(i)] < reg.size[static_cast<std::size_t>(smallest)]) smallest = i;
            }
            const int bridged = BridgeIsland(m, reg, smallest, rng);
            if (bridged > 0) {
                st.bridgeTiles += bridged; ++st.bridgesCarved;
            }
        }
    }
    class Builder {
    public:
        Builder(TileMap& map, Rng& rng) : m_(map), rng_(rng),
            reserved_(static_cast<std::size_t>(map.rows)* static_cast<std::size_t>(map.cols), 0),
            seen_(static_cast<std::size_t>(map.rows)* static_cast<std::size_t>(map.cols), 0) {
            queue_.reserve(reserved_.size());
            candidates_.reserve(reserved_.size());
        }
        void Reserve(int cr, int cc, int half) {
            for (int r = std::max(0, cr - half); r <= std::min(m_.rows - 1, cr + half); ++r) {
                for (int c = std::max(0, cc - half); c <= std::min(m_.cols - 1, cc + half); ++c) {
                    reserved_[Idx(r, c, m_.cols)] = 1;
                }
            }
        }
        bool Place(int w, int h, int r, int c, bool ignoreReserved = false) {
            if (r < 0 || c < 0 || r + h > m_.rows || c + w > m_.cols) return false;
            for (int rr = r; rr < r + h; ++rr) {
                for (int cc = c; cc < c + w; ++cc) {
                    if (!m_.IsWalkableTile(rr, cc)) return false;
                    if (!ignoreReserved && reserved_[Idx(rr, cc, m_.cols)]) return false;
                }
            }
            if (w == 1 && h == 1) {
                if (!LocalSafe(r, c)) return false;
                m_.SetOccupied(r, c, true);
                return true;
            }
            m_.SetFootprintOccupied(r, c, w, h, true);
            if (!Connected()) {
                m_.SetFootprintOccupied(r, c, w, h, false);
                return false;
            }
            return true;
        }
        template <class Accept>
        bool PlaceNear(int w, int h, int cr, int cc, int dmin, int dmax, Accept accept, int& outRow, int& outCol) {
            candidates_.clear();
            const int rStart = std::max(0, cr - dmax);
            const int rEnd = std::min(m_.rows - h, cr + dmax);
            const int cStart = std::max(0, cc - dmax);
            const int cEnd = std::min(m_.cols - w, cc + dmax);
            for (int r = rStart; r <= rEnd; ++r) {
                for (int c = cStart; c <= cEnd; ++c) {
                    const int d = std::max(std::abs(r - cr), std::abs(c - cc));
                    if (d >= dmin && d <= dmax && accept(r, c)) {
                        candidates_.emplace_back(r, c);
                    }
                }
            }
            rng_.Shuffle(candidates_);
            for (const auto& rc : candidates_) {
                if (!Place(w, h, rc.first, rc.second)) continue;
                outRow = rc.first;
                outCol = rc.second;
                return true;
            }
            return false;
        }
        bool Walk(int r, int c) const { return m_.IsWalkableTile(r, c); }
        Tile TileAt(int r, int c) const { return m_.data[Idx(r, c, m_.cols)]; }
        bool WaterNear(int r, int c, int radius) const {
            for (int rr = std::max(0, r - radius); rr <= std::min(m_.rows - 1, r + radius); ++rr) {
                for (int cc = std::max(0, c - radius); cc <= std::min(m_.cols - 1, c + radius); ++cc) {
                    if (TileAt(rr, cc) == Tile::Water) return true;
                }
            }
            return false;
        }
        bool Connected() const {
            const int rows = m_.rows, cols = m_.cols;
            const int total = rows * cols;
            int walkable = 0, first = -1;
            for (int i = 0; i < total; ++i) {
                if (!m_.IsWalkableTile(i / cols, i % cols)) continue;
                ++walkable;
                if (first < 0) first = i;
            }
            if (walkable == 0) return false;

            std::fill(seen_.begin(), seen_.end(), '\0');
            queue_.clear();
            queue_.push_back(first);
            seen_[static_cast<std::size_t>(first)] = 1;
            for (std::size_t head = 0; head < queue_.size(); ++head) {
                const int r = queue_[head] / cols, c = queue_[head] % cols;
                for (int d = 0; d < 4; ++d) {
                    const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                    if (!m_.IsWalkableTile(nr, nc)) continue;
                    const std::size_t ni = Idx(nr, nc, cols);
                    if (seen_[ni]) continue;
                    seen_[ni] = 1;
                    queue_.push_back(static_cast<int>(ni));
                }
            }
            return static_cast<int>(queue_.size()) == walkable;
        }
    private:
        bool LocalSafe(int r, int c) const {
            static constexpr int kRingRow[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
            static constexpr int kRingCol[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
            bool walk[8];
            int walkable = 0;
            for (int k = 0; k < 8; ++k) {
                walk[k] = Walk(r + kRingRow[k], c + kRingCol[k]);
                walkable += walk[k] ? 1 : 0;
            }
            if (walkable == 8) return true;
            int runsWithEdge = 0;
            for (int k = 0; k < 8; ++k) {
                if (!walk[k] || walk[(k + 7) % 8]) continue;
                bool hasEdge = false;
                for (int j = k; walk[j % 8] && j < k + 8; ++j) hasEdge = hasEdge || (j % 2 == 0);
                if (hasEdge) ++runsWithEdge;
            }
            return runsWithEdge <= 1;
        }
        TileMap& m_;
        Rng& rng_;
        std::vector<char> reserved_;
        mutable std::vector<char> seen_;
        mutable std::vector<int> queue_;
        std::vector<std::pair<int, int>> candidates_;
    };
    SpawnPoint MakeSpawn(int row, int col, float tileSize, const char* type) {
        return { { (static_cast<float>(col) + 0.5f) * tileSize, (static_cast<float>(row) + 0.5f) * tileSize }, type };
    }
}
const char* MapSizeName(MapSize size) {
    switch (size) {
        case MapSize::Small:  return "Small";
        case MapSize::Large:  return "Large";
        case MapSize::Huge:   return "Huge";
        case MapSize::Gigantic: return "Gigantic";
        case MapSize::Medium:
        default:              return "Medium";
    }
}
const char* MapThemeName(MapTheme theme) {
    switch (theme) {
        case MapTheme::Desert: return "Desert";
        case MapTheme::Lakes:  return "Rivers & lakes";
        case MapTheme::Forest:
        default:               return "Forest";
    }
}
MapGenParams MakeMapGenParams(MapSize size, MapTheme theme, std::uint32_t seed) {
    MapGenParams p;
    p.seed = seed;
    switch (size) {
    case MapSize::Small:    p.rows = 36;  p.cols = 54;  break;
    case MapSize::Large:    p.rows = 72;  p.cols = 108; break;
    case MapSize::Huge:     p.rows = 96;  p.cols = 144; break;
    case MapSize::Gigantic: p.rows = 128; p.cols = 192; break;
    case MapSize::Medium:
    default:                p.rows = 48;  p.cols = 72;  break;
    }
    const float area = static_cast<float>(p.rows * p.cols) / static_cast<float>(32 * 48);
    auto scaled = [&](int medium) { return std::max(1, static_cast<int>(static_cast<float>(medium) * area + 0.5f)); };
    p.mines = scaled(5);
    p.quarries = scaled(3);
    p.fruitTrees = scaled(8);
    p.enemyBase = true;
    switch (theme) {
    case MapTheme::Desert:
        p.water = 0.04f; p.rock = 0.08f; p.desert = 0.50f; p.dirt = 0.06f; p.forest = 0.03f;
        p.fruitTrees = std::max(2, p.fruitTrees / 2);
        p.quarries = scaled(4);
        break;
    case MapTheme::Lakes:
        p.water = 0.18f; p.rock = 0.03f; p.desert = 0.04f; p.dirt = 0.10f; p.forest = 0.06f;
        p.river = true;
        p.fruitTrees = scaled(10);
        break;
    case MapTheme::Forest:
    default:
        p.water = 0.06f; p.rock = 0.04f; p.desert = 0.03f; p.dirt = 0.08f; p.forest = 0.18f;
        p.fruitTrees = scaled(10);
        break;
    }
    return p;
}
int CountWalkableRegions(const TileMap& map) {
    if (map.Empty()) return 0;
    return LabelRegions(map).count;
}
bool GenerateRandomMap(const MapGenParams& requested, TileMap& out, MapGenStats* stats) {
    if (requested.rows < kMinMapGenSide || requested.rows > kMaxMapGenSide || requested.cols < kMinMapGenSide || requested.cols > kMaxMapGenSide) return false;

    const MapGenParams p = ClampParams(requested);
    const int rows = p.rows, cols = p.cols;
    const std::size_t total = static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols);

    Rng rng(p.seed);
    MapGenStats st;
    TileMap m;
    m.rows = rows; m.cols = cols;
    m.data = GenerateTerrain(rows, cols, p);

    const BasePlan base = PlanBases(rows, cols, rng);
    CarveClearing(m.data, rows, cols, base.pr, base.pc, base.half);
    CarveClearing(m.data, rows, cols, base.er, base.ec, base.half);
    ConnectRegions(m, rng, st);

    Builder b(m, rng);
    b.Reserve(base.pr, base.pc, 3);
    b.Reserve(base.er, base.ec, p.enemyBase ? 3 : 2);

    TileMap result;
    result.rows = rows; result.cols = cols;
    result.startGold = p.startGold;
    result.startFood = p.startFood;
    result.startWood = p.startWood;
    result.startStone = p.startStone;

    const int townR = base.pr - kBaseTownhallTiles / 2, townC = base.pc - kBaseTownhallTiles / 2;
    if (b.Place(kBaseTownhallTiles, kBaseTownhallTiles, townR, townC, true)) {
        result.buildings.push_back({ "Townhall", townR, townC, Team::Player });
    }
    std::vector<char> usedSpawn(total, 0);
    for (int k = 0; k < 3; ++k) {
        result.spawns.push_back(MakeSpawn(base.pr + 2, base.pc - 2 + k, m.tileSize, "Worker"));
        usedSpawn[Idx(base.pr + 2, base.pc - 2 + k, cols)] = 1;
    }
    if (p.enemyBase) {
        const int hallR = base.er - kBaseTownhallTiles / 2, hallC = base.ec - kBaseTownhallTiles / 2;
        if (b.Place(kBaseTownhallTiles, kBaseTownhallTiles, hallR, hallC, true)) {
            result.buildings.push_back({ "Townhall", hallR, hallC, Team::Enemy });
            for (int k = 0; k < 3; ++k) {
                result.enemySpawns.push_back(MakeSpawn(base.er + 2, base.ec - 2 + k, m.tileSize, "Worker"));
                usedSpawn[Idx(base.er + 2, base.ec - 2 + k, cols)] = 1;
            }
        }
    }
    {
        std::vector<std::pair<int, int>> cells;
        for (int r = base.er - 2; r <= base.er + 2; ++r) {
            for (int c = base.ec - 2; c <= base.ec + 2; ++c) {
                if (b.Walk(r, c) && !usedSpawn[Idx(r, c, cols)]) cells.emplace_back(r, c);
            }
        }
        rng.Shuffle(cells);
        const std::size_t want = p.enemyBase ? std::size_t{ 2 } : static_cast<std::size_t>(std::clamp(3 + static_cast<int>(total) / 600, 3, 8));
        for (std::size_t i = 0; i < cells.size() && i < want; ++i) {
            result.enemySpawns.push_back(MakeSpawn(cells[i].first, cells[i].second, m.tileSize, i % 3 == 2 ? "Archer" : "Soldier"));
        }
    }
    auto landOk = [&](int r, int c) {
        const Tile t = b.TileAt(r, c);
        return t == Tile::Grass || t == Tile::Dirt;
    };
    std::vector<std::pair<int, int>> minePos;
    auto addMine = [&](int r, int c, int amount) {
        result.mines.push_back({ r, c, amount });
        minePos.emplace_back(r, c);
    };
    auto mineLandOk = [&](int rr, int cc, int gap) {
        for (const auto& mp : minePos) {
            if (std::max(std::abs(rr - mp.first), std::abs(cc - mp.second)) < gap) return false;
        }
        for (int dr = 0; dr < kMineTiles; ++dr) {
            for (int dc = 0; dc < kMineTiles; ++dc) {
                if (!landOk(rr + dr, cc + dc)) return false;
            }
        }
        return true;
     };
    const int nearMines = std::min(p.mines, 2);
    for (int i = 0; i < nearMines; ++i) {
        int r = 0, c = 0;
        auto spacedNear = [&](int rr, int cc) { return mineLandOk(rr, cc, 3); };
        if (b.PlaceNear(kMineTiles, kMineTiles, base.pr, base.pc, 4, 9, spacedNear, r, c)) {
            addMine(r, c, kDefaultMineAmount);
        }
    }
    for (int i = 0; p.enemyBase && i < nearMines; ++i) {
        int r = 0, c = 0;
        auto spacedNear = [&](int rr, int cc) { return mineLandOk(rr, cc, 3); };
        if (b.PlaceNear(kMineTiles, kMineTiles, base.er, base.ec, 4, 9, spacedNear, r, c)) addMine(r, c, kDefaultMineAmount);
    }
    for (int i = nearMines; i < p.mines; ++i) {
        int r = 0, c = 0;
        auto spacedFar = [&](int rr, int cc) { return mineLandOk(rr, cc, 6); };
        if (b.PlaceNear(kMineTiles, kMineTiles, rows / 2, cols / 2, 0, std::max(rows, cols), spacedFar, r, c)) {
            addMine(r, c, rng.Int(4, 8) * 250);
        }
    }
    auto addPlant = [&](ResourceKind kind, int r, int c) {
        result.plants.push_back({ kind, r, c, DefaultResourceAmount(kind) });
    };
    const int nearFruit = std::min(p.fruitTrees, 4);
    for (int i = 0; i < nearFruit; ++i) {
        int r = 0, c = 0;
        if (b.PlaceNear(1, 1, base.pr, base.pc, 4, 8, landOk, r, c)) addPlant(ResourceKind::Food, r, c);
    }
    for (int i = 0; p.enemyBase && i < nearFruit; ++i) {
        int r = 0, c = 0;
        if (b.PlaceNear(1, 1, base.er, base.ec, 4, 8, landOk, r, c)) addPlant(ResourceKind::Food, r, c);
    }
    for (int i = nearFruit; i < p.fruitTrees; ++i) {
        int r = 0, c = 0;
        auto byWater = [&](int rr, int cc) { return b.Walk(rr, cc) && b.TileAt(rr, cc) != Tile::Rock && b.WaterNear(rr, cc, 2); };
        const int far = std::max(rows, cols);
        if (b.PlaceNear(1, 1, rows / 2, cols / 2, 0, far, byWater, r, c) || b.PlaceNear(1, 1, rows / 2, cols / 2, 0, far, landOk, r, c)) {
            addPlant(ResourceKind::Food, r, c);
        }
    }
    {
        const int target = static_cast<int>(p.forest * static_cast<float>(total) + 0.5f);
        int placed = 0;
        auto treeOk = [&](int r, int c) {
            const Tile t = b.TileAt(r, c);
            return t == Tile::Grass || t == Tile::Dirt || (t == Tile::Desert && b.WaterNear(r, c, 2));
        };
        for (int pass = 0; pass < 3 && placed < target; ++pass) {
            const int clusters = std::max(2, (target - placed) / 18);
            const int perCluster = (target - placed + clusters - 1) / clusters;
            for (int k = 0; k < clusters && placed < target; ++k) {
                int cr = -1, cc = -1;
                for (int attempt = 0; attempt < 50 && cr < 0; ++attempt) {
                    const int r = rng.Int(0, rows - 1), c = rng.Int(0, cols - 1);
                    if (b.Walk(r, c) && treeOk(r, c)) { cr = r; cc = c; }
                }
                if (cr < 0) continue;
                const int radius = rng.Int(2, 4);
                int got = 0;
                for (int attempt = 0; attempt < perCluster * 6 && got < perCluster && placed < target; ++attempt) {
                    const int r = cr + (rng.Int(-radius, radius) + rng.Int(-radius, radius)) / 2;
                    const int c = cc + (rng.Int(-radius, radius) + rng.Int(-radius, radius)) / 2;
                    if (r < 0 || r >= rows || c < 0 || c >= cols || !b.Walk(r, c) || !treeOk(r, c)) continue;
                    if (!b.Place(1, 1, r, c)) continue;
                    addPlant(ResourceKind::Wood, r, c);
                    ++got;
                    ++placed;
                }
            }
        }
    }
    {
        auto farFrom = [](int r, int c, int br, int bc) { return std::max(std::abs(r - br), std::abs(c - bc)); };
        auto addAnimal = [&](const char* type, int minBase, int maxBase, bool nearEnemy = false) {
            for (int attempt = 0; attempt < 300; ++attempt) {
                const int r = rng.Int(0, rows - 1), c = rng.Int(0, cols - 1);
                int d = farFrom(r, c, base.pr, base.pc), other = farFrom(r, c, base.er, base.ec);
                if (nearEnemy) std::swap(d, other);
                if (d < minBase || d > maxBase || other < 5) continue;
                if (!b.Walk(r, c) || usedSpawn[Idx(r, c, cols)]) continue;
                usedSpawn[Idx(r, c, cols)] = 1;
                result.animalSpawns.push_back(MakeSpawn(r, c, m.tileSize, type));
                return;
            }
         };
        const int far = std::max(rows, cols);
        const int deer = std::clamp(static_cast<int>(total) / 400, 2, 6);
        const int lions = std::clamp(static_cast<int>(total) / 1200, 1, 3);
        const int elephants = std::clamp(static_cast<int>(total) / 1500, 1, 2);
        const int wildMin = std::max(6, std::min(rows, cols) / 2);
        for (int i = 0; i < deer; ++i) addAnimal("Deer", 5, 12);
        for (int i = 0; p.enemyBase && i < deer; ++i) addAnimal("Deer", 5, 12, true);
        for (int i = 0; i < lions; ++i) addAnimal("Lion", wildMin, far);
        for (int i = 0; i < elephants; ++i) addAnimal("Elephant", wildMin, far);
    }
    {
        std::vector<std::pair<int, int>> mineSites = minePos;
        auto rockNear = [&](int r0, int c0, int radius) {
            for (int rr = std::max(0, r0 - radius); rr <= std::min(rows - 1, r0 + radius); ++rr) {
                for (int cc = std::max(0, c0 - radius); cc <= std::min(cols - 1, c0 + radius); ++cc) {
                    if (b.TileAt(rr, cc) == Tile::Rock) return true;
                }
            }
            return false;
        };
        auto quarryOk = [&](int rr, int cc, int gap, bool wantRock) {
            for (int dr = 0; dr < kQuarryTiles; ++dr) {
                for (int dc = 0; dc < kQuarryTiles; ++dc) {
                    if (usedSpawn[Idx(rr + dr, cc + dc, cols)]) return false;
                }
            }
            for (const auto& mp : mineSites) {
                if (std::max(std::abs(rr - mp.first), std::abs(cc - mp.second)) < gap) return false;
            }
            return !wantRock || rockNear(rr, cc, 3);
        };
        auto addQuarry = [&](int amount, int centerR, int centerC, int dmin, int dmax, int gap) {
            int r = 0, c = 0;
            for (int pass = 0; pass < 2; ++pass) {
                auto accept = [&](int rr, int cc) { return quarryOk(rr, cc, gap, pass == 0); };
                if (b.PlaceNear(kQuarryTiles, kQuarryTiles, centerR, centerC, dmin, dmax, accept, r, c)) {
                    result.mines.push_back({ r, c, amount, ResourceKind::Stone });
                    mineSites.emplace_back(r, c);
                    return;
                }
            }
        };
        const int nearQuarries = std::min(p.quarries, 1);
        for (int i = 0; i < nearQuarries; ++i) addQuarry(kDefaultQuarryAmount, base.pr, base.pc, 5, 11, 3);
        for (int i = nearQuarries; i < p.quarries; ++i) addQuarry(rng.Int(4, 8) * 250, rows / 2, cols / 2, 0, std::max(rows, cols), 6);
    }
    if (!b.Connected()) return false;
    m.ClearOccupancy();
    result.data = std::move(m.data);
    for (const auto& pl : result.plants) {
        if (pl.kind == ResourceKind::Wood) ++st.woodTrees; else ++st.fruitTrees;
    }
    for (const auto& mn : result.mines) {
        if (mn.kind == ResourceKind::Stone) ++st.quarries; else ++st.mines;
    }
    out = std::move(result);
    if (stats) *stats = st;
    return true;
}
