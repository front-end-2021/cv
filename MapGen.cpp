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
    constexpr int kMinIslandTiles = 10;   // vùng đi được nhỏ hơn mức này thì lấp luôn thay vì bắc cầu tới
    constexpr int kBaseTownhallTiles = 3; // Townhall 3x3 ô (Data/buildings.txt)

    std::size_t Idx(int row, int col, int cols) { return static_cast<std::size_t>(row) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(col); }

    // ---------------------------------------------------------------------------------------------------------
    // Số ngẫu nhiên và nhiễu: chỉ dùng số nguyên để cùng seed luôn ra cùng bản đồ trên mọi máy / trình biên dịch.
    // ---------------------------------------------------------------------------------------------------------
    std::uint32_t Mix(std::uint32_t x) {            // hàm trộn bit (bước cuối của murmur3)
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
        int Int(int lo, int hi) {                    // số nguyên trong [lo, hi]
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

    constexpr std::int64_t kOne = 65536;             // 1.0 dạng số cố định Q16

    std::int64_t Lattice(int gx, int gy, std::uint32_t seed) {
        return static_cast<std::int64_t>(Hash3(static_cast<std::uint32_t>(gx), static_cast<std::uint32_t>(gy), seed) & 0xFFFFU);
    }
    std::int64_t Smooth(std::int64_t t) { return ((t * t / kOne) * (3 * kOne - 2 * t)) / kOne; }
    std::int64_t Lerp(std::int64_t a, std::int64_t b, std::int64_t t) { return a + (b - a) * t / kOne; }

    // Nhiễu giá trị 0..65535 tại ô (x, y); `cell` là kích thước (ô) của một ô lưới thô: càng lớn mảng càng to.
    int ValueNoise(int x, int y, int cell, std::uint32_t seed) {
        const int gx = x / cell, gy = y / cell;
        const std::int64_t fx = Smooth(static_cast<std::int64_t>(x % cell) * kOne / cell);
        const std::int64_t fy = Smooth(static_cast<std::int64_t>(y % cell) * kOne / cell);
        const std::int64_t top = Lerp(Lattice(gx, gy, seed), Lattice(gx + 1, gy, seed), fx);
        const std::int64_t bottom = Lerp(Lattice(gx, gy + 1, seed), Lattice(gx + 1, gy + 1, seed), fx);
        return static_cast<int>(Lerp(top, bottom, fy));
    }

    // Ba lớp nhiễu chồng nhau (mảng to, vừa, nhỏ) để đường bờ gồ ghề tự nhiên.
    int Fractal(int x, int y, int baseCell, std::uint32_t seed) {
        int sum = 0;
        for (int octave = 0; octave < 3; ++octave) {
            const int cell = std::max(2, baseCell >> octave);
            sum += ValueNoise(x, y, cell, seed + static_cast<std::uint32_t>(octave) * 0x1000193U) * (4 >> octave);
        }
        return sum / 7;
    }

    // Khoá sắp xếp cho từng ô: giá trị nhiễu, thêm vài bit băm để hai ô gần như không bao giờ trùng khoá.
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

    // `count` ô (trong số ô candidate) có khoá thấp nhất (lowest) hoặc cao nhất: nhờ vậy tỉ lệ từng loại địa hình đúng như yêu cầu.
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

    // ---------------------------------------------------------------------------------------------------------
    // Vùng đi được (liên thông 4 hướng)
    // ---------------------------------------------------------------------------------------------------------
    struct Regions {
        std::vector<int> label;   // vùng của từng ô, -1 = không đi được
        std::vector<int> size;    // số ô của từng vùng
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

    // ---------------------------------------------------------------------------------------------------------
    // Địa hình
    // ---------------------------------------------------------------------------------------------------------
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
        p.startGold = std::max(0, p.startGold);
        p.startFood = std::max(0, p.startFood);
        p.startWood = std::max(0, p.startWood);
        return p;
    }

    std::vector<Tile> GenerateTerrain(int rows, int cols, const MapGenParams& p) {
        const std::size_t total = static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols);
        const int side = std::min(rows, cols);
        auto countOf = [&](float fraction) { return static_cast<std::size_t>(fraction * static_cast<float>(total) + 0.5f); };

        std::vector<Tile> data(total, Tile::Grass);
        std::vector<char> unassigned(total, 1);   // ô còn là cỏ trống chưa được gán loại nào
        auto assign = [&](const std::vector<std::size_t>& picked, Tile t) {
            for (std::size_t i : picked) { data[i] = t; unassigned[i] = 0; }
            };

        // Mỗi loại dùng một trường nhiễu riêng (kích thước mảng khác nhau) nên vị trí không phụ thuộc nhau.
        assign(PickByKey(MakeKeys(rows, cols, std::max(4, side / 3), Hash3(p.seed, 1U, 0U)), unassigned, countOf(p.water), true), Tile::Water);
        assign(PickByKey(MakeKeys(rows, cols, std::max(3, side / 4), Hash3(p.seed, 2U, 0U)), unassigned, countOf(p.rock), false), Tile::Rock);
        assign(PickByKey(MakeKeys(rows, cols, std::max(6, side / 2), Hash3(p.seed, 3U, 0U)), unassigned, countOf(p.desert), false), Tile::Desert);
        assign(PickByKey(MakeKeys(rows, cols, std::max(3, side / 5), Hash3(p.seed, 4U, 0U)), unassigned, countOf(p.dirt), false), Tile::Dirt);

        // Bờ nước: một nửa số ô cỏ sát nước thành đất, như các map có sẵn.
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

    // Vị trí hai căn cứ: phe ta ở một góc, kẻ địch ở góc đối diện (góc chọn ngẫu nhiên); `half` là nửa cạnh khoảng đất trống quanh mỗi căn cứ.
    struct BasePlan {
        int half = 3;
        int pr = 0, pc = 0;   // tâm căn cứ phe ta (hàng, cột)
        int er = 0, ec = 0;   // tâm khu kẻ địch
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
        if (rng.Chance(50)) { b.pc = cols - 1 - b.pc; b.ec = cols - 1 - b.ec; }   // lật trái-phải (khoảng [lo, hi] đối xứng nên vẫn hợp lệ)
        if (rng.Chance(50)) { b.pr = rows - 1 - b.pr; b.er = rows - 1 - b.er; }   // lật trên-dưới
        return b;
    }

    // Làm phẳng hình vuông (2*half+1) ô quanh (cr, cc) thành cỏ: chỗ dựng căn cứ luôn có đất trống.
    void CarveClearing(std::vector<Tile>& data, int rows, int cols, int cr, int cc, int half) {
        for (int r = std::max(0, cr - half); r <= std::min(rows - 1, cr + half); ++r) {
            for (int c = std::max(0, cc - half); c <= std::min(cols - 1, cc + half); ++c) data[Idx(r, c, cols)] = Tile::Grass;
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Nối các vùng cô lập
    // ---------------------------------------------------------------------------------------------------------
    // Lấp vùng nhỏ `id`: đổi thành loại vật cản (nước / đá) chiếm nhiều nhất quanh nó.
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

    // Đục lối ngắn nhất (qua nước / đá) từ vùng `id` tới một vùng đi được khác rồi đổi các ô cản dọc đường thành đất (cầu, đường đèo).
    // Tìm bằng BFS 0-1: đi qua ô đã đi được tốn 0, qua ô cản tốn 1. Trả về số ô đã đổi.
    int BridgeIsland(TileMap& m, const Regions& reg, int id, Rng& rng) {
        const int cols = m.cols;
        const std::size_t total = reg.label.size();
        std::vector<int> dist(total, INT_MAX), parent(total, -1);
        std::vector<char> closed(total, 0);
        std::deque<std::size_t> queue;
        for (std::size_t i = 0; i < total; ++i) {
            if (reg.label[i] == id) { dist[i] = 0; queue.push_back(i); }
        }
        int order[4] = { 0, 1, 2, 3 };    // thứ tự thử 4 hướng, xáo mỗi lần để các cây cầu không cùng một kiểu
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

    // Lặp tới khi chỉ còn một vùng: vùng nhỏ thì lấp, vùng lớn (nhỏ nhất trước) thì nối vào vùng gần nhất.
    // Mỗi vòng giảm ít nhất một vùng nên chắc chắn dừng.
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
            if (filled) continue;   // đếm lại vùng rồi mới tính tiếp

            int smallest = -1;
            for (int i = 0; i < reg.count; ++i) {
                if (i == largest) continue;
                if (smallest < 0 || reg.size[static_cast<std::size_t>(i)] < reg.size[static_cast<std::size_t>(smallest)]) smallest = i;
            }
            st.bridgeTiles += BridgeIsland(m, reg, smallest, rng);
            ++st.bridgesCarved;
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Đặt mỏ, cây, công trình mà không làm đứt liên thông
    // ---------------------------------------------------------------------------------------------------------
    class Builder {
    public:
        Builder(TileMap& map, Rng& rng) : m_(map), rng_(rng), reserved_(static_cast<std::size_t>(map.rows)* static_cast<std::size_t>(map.cols), 0) {}

        // Cấm đặt cây / mỏ trong hình vuông (2*half+1) ô quanh (cr, cc): chỗ để công trình và lính xuất phát.
        void Reserve(int cr, int cc, int half) {
            for (int r = std::max(0, cr - half); r <= std::min(m_.rows - 1, cr + half); ++r) {
                for (int c = std::max(0, cc - half); c <= std::min(m_.cols - 1, cc + half); ++c) reserved_[Idx(r, c, m_.cols)] = 1;
            }
        }

        // Chiếm hình chữ nhật w x h ô, góc trên-trái (r, c), nếu các ô đều đi được, không nằm trong vùng cấm và việc chiếm
        // KHÔNG làm đứt liên thông của các ô đi được còn lại. Ngược lại giữ nguyên bản đồ và trả về false.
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

        // Thử đặt khối w x h ở một ô ngẫu nhiên cách (cr, cc) từ dmin tới dmax ô (khoảng cách Chebyshev của góc trên-trái), thoả `accept`.
        template <class Accept>
        bool PlaceNear(int w, int h, int cr, int cc, int dmin, int dmax, Accept accept, int& outRow, int& outCol) {
            std::vector<std::pair<int, int>> candidates;
            for (int r = std::max(0, cr - dmax); r <= std::min(m_.rows - h, cr + dmax); ++r) {
                for (int c = std::max(0, cc - dmax); c <= std::min(m_.cols - w, cc + dmax); ++c) {
                    const int d = std::max(std::abs(r - cr), std::abs(c - cc));
                    if (d >= dmin && d <= dmax) candidates.emplace_back(r, c);
                }
            }
            rng_.Shuffle(candidates);
            for (const auto& rc : candidates) {
                if (!accept(rc.first, rc.second)) continue;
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

        // Mọi ô đi được còn lại có tới được nhau không (BFS từ một ô bất kỳ).
        bool Connected() const {
            const int rows = m_.rows, cols = m_.cols;
            int walkable = 0, first = -1;
            for (int i = 0; i < rows * cols; ++i) {
                if (!m_.IsWalkableTile(i / cols, i % cols)) continue;
                ++walkable;
                if (first < 0) first = i;
            }
            if (walkable == 0) return false;
            std::vector<char> seen(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols), 0);
            std::vector<int> queue{ first };
            seen[static_cast<std::size_t>(first)] = 1;
            for (std::size_t head = 0; head < queue.size(); ++head) {
                const int r = queue[head] / cols, c = queue[head] % cols;
                for (int d = 0; d < 4; ++d) {
                    const int nr = r + kDirRow[d], nc = c + kDirCol[d];
                    if (!m_.IsWalkableTile(nr, nc)) continue;
                    const std::size_t ni = Idx(nr, nc, cols);
                    if (seen[ni]) continue;
                    seen[ni] = 1;
                    queue.push_back(static_cast<int>(ni));
                }
            }
            return static_cast<int>(queue.size()) == walkable;
        }

    private:
        // Điều kiện đủ để chiếm ô (r, c) mà không làm đứt liên thông: các ô đi được liền kề (4 hướng) của nó đều nằm trong CÙNG MỘT
        // đoạn liền mạch của vòng 8 ô quanh nó, nên đi vòng qua vòng đó là nối được chúng với nhau mà không cần ô (r, c).
        // Kiểm tra O(1) thay vì quét cả bản đồ; nếu vòng bị đứt thì từ chối (hơi cẩn thận dư, nhưng rừng không bao giờ bịt kín đường đi).
        bool LocalSafe(int r, int c) const {
            static const int kRingRow[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };   // vòng quanh ô theo chiều kim đồng hồ; chỉ số chẵn là 4 ô kề cạnh,
            static const int kRingCol[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };   // chỉ số lẻ là 4 ô chéo. Hai ô liên tiếp trên vòng luôn kề cạnh nhau.
            bool walk[8];
            int walkable = 0;
            for (int k = 0; k < 8; ++k) {
                walk[k] = Walk(r + kRingRow[k], c + kRingCol[k]);
                walkable += walk[k] ? 1 : 0;
            }
            if (walkable == 8) return true;
            int runsWithEdge = 0;
            for (int k = 0; k < 8; ++k) {
                if (!walk[k] || walk[(k + 7) % 8]) continue;   // k không phải đầu một đoạn
                bool hasEdge = false;
                for (int j = k; walk[j % 8] && j < k + 8; ++j) hasEdge = hasEdge || (j % 2 == 0);
                if (hasEdge) ++runsWithEdge;
            }
            return runsWithEdge <= 1;
        }

        TileMap& m_;
        Rng& rng_;
        std::vector<char> reserved_;
    };

    SpawnPoint MakeSpawn(int row, int col, float tileSize, const char* type) {
        return { { (static_cast<float>(col) + 0.5f) * tileSize, (static_cast<float>(row) + 0.5f) * tileSize }, type };
    }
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

    // 1. Địa hình thô, rồi hai khoảng đất trống cho hai căn cứ.
    TileMap m;
    m.rows = rows;
    m.cols = cols;
    m.data = GenerateTerrain(rows, cols, p);
    const BasePlan base = PlanBases(rows, cols, rng);
    CarveClearing(m.data, rows, cols, base.pr, base.pc, base.half);
    CarveClearing(m.data, rows, cols, base.er, base.ec, base.half);

    // 2. Gộp mọi vùng đi được thành một. Sau bước này địa hình đã liên thông; các bước sau chỉ chiếm ô khi chắc chắn không làm đứt nó.
    ConnectRegions(m, rng, st);

    // 3. Vật thể. Mỏ và cây quả (cần cho kinh tế) đặt trước, rừng đặt sau cùng.
    Builder b(m, rng);
    b.Reserve(base.pr, base.pc, 3);   // Townhall + hai hàng lính xuất phát phải còn trống
    b.Reserve(base.er, base.ec, 2);

    TileMap result;
    result.rows = rows;
    result.cols = cols;
    result.startGold = p.startGold;
    result.startFood = p.startFood;
    result.startWood = p.startWood;

    const int townR = base.pr - kBaseTownhallTiles / 2, townC = base.pc - kBaseTownhallTiles / 2;
    if (b.Place(kBaseTownhallTiles, kBaseTownhallTiles, townR, townC, true)) {
        result.buildings.push_back({ "Townhall", townR, townC, Team::Player });
    }

    std::vector<char> usedSpawn(total, 0);
    for (int k = 0; k < 4; ++k) {
        result.spawns.push_back(MakeSpawn(base.pr + 2, base.pc - 2 + k, m.tileSize, "Worker"));
        usedSpawn[Idx(base.pr + 2, base.pc - 2 + k, cols)] = 1;
    }
    for (int k = 0; k < 4; ++k) {
        result.spawns.push_back(MakeSpawn(base.pr + 3, base.pc - 2 + k, m.tileSize, "Soldier"));
        usedSpawn[Idx(base.pr + 3, base.pc - 2 + k, cols)] = 1;
    }

    // Kẻ địch: 3-8 con tuỳ cỡ bản đồ (1/3 là Archer), đứng rải trong khu đất trống của chúng.
    {
        std::vector<std::pair<int, int>> cells;
        for (int r = base.er - 2; r <= base.er + 2; ++r) {
            for (int c = base.ec - 2; c <= base.ec + 2; ++c) {
                if (b.Walk(r, c) && !usedSpawn[Idx(r, c, cols)]) cells.emplace_back(r, c);
            }
        }
        rng.Shuffle(cells);
        const std::size_t want = static_cast<std::size_t>(std::clamp(3 + static_cast<int>(total) / 600, 3, 8));
        for (std::size_t i = 0; i < cells.size() && i < want; ++i) {
            // Cứ 3 kẻ địch thì 1 là cung thủ (đánh xa), còn lại là Grunt (đánh gần).
            result.enemySpawns.push_back(MakeSpawn(cells[i].first, cells[i].second, m.tileSize, i % 3 == 2 ? "Archer" : "Grunt"));
        }
    }

    auto landOk = [&](int r, int c) { const Tile t = b.TileAt(r, c); return t == Tile::Grass || t == Tile::Dirt; };

    // Mỏ vàng: tối đa 2 mỏ gần căn cứ phe ta, còn lại rải khắp bản đồ và cách nhau.
    std::vector<std::pair<int, int>> minePos;
    auto addMine = [&](int r, int c, int amount) {
        result.mines.push_back({ r, c, amount });
        minePos.emplace_back(r, c);
        };
    const int nearMines = std::min(p.mines, 2);
    for (int i = 0; i < nearMines; ++i) {
        int r = 0, c = 0;
        auto spaced = [&](int rr, int cc) {
            for (const auto& mp : minePos) { if (std::max(std::abs(rr - mp.first), std::abs(cc - mp.second)) < 3) return false; }
            return landOk(rr, cc) && landOk(rr + 1, cc + 1);
            };
        if (b.PlaceNear(kMineTiles, kMineTiles, base.pr, base.pc, 4, 9, spaced, r, c)) addMine(r, c, kDefaultMineAmount);
    }
    for (int i = nearMines; i < p.mines; ++i) {
        int r = 0, c = 0;
        auto spaced = [&](int rr, int cc) {
            for (const auto& mp : minePos) { if (std::max(std::abs(rr - mp.first), std::abs(cc - mp.second)) < 6) return false; }
            return landOk(rr, cc) && landOk(rr + 1, cc + 1);
            };
        if (b.PlaceNear(kMineTiles, kMineTiles, rows / 2, cols / 2, 0, std::max(rows, cols), spaced, r, c)) addMine(r, c, rng.Int(4, 8) * 250);
    }

    // Cây lấy quả: tối đa 4 cây ở vườn gần căn cứ, còn lại ưu tiên chỗ gần nước (ốc đảo, bờ hồ).
    auto addPlant = [&](ResourceKind kind, int r, int c) {
        result.plants.push_back({ kind, r, c, DefaultResourceAmount(kind) });
        };
    const int nearFruit = std::min(p.fruitTrees, 4);
    for (int i = 0; i < nearFruit; ++i) {
        int r = 0, c = 0;
        if (b.PlaceNear(1, 1, base.pr, base.pc, 4, 8, landOk, r, c)) addPlant(ResourceKind::Food, r, c);
    }
    for (int i = nearFruit; i < p.fruitTrees; ++i) {
        int r = 0, c = 0;
        auto byWater = [&](int rr, int cc) { return b.Walk(rr, cc) && b.TileAt(rr, cc) != Tile::Rock && b.WaterNear(rr, cc, 2); };
        const int far = std::max(rows, cols);
        if (b.PlaceNear(1, 1, rows / 2, cols / 2, 0, far, byWater, r, c) || b.PlaceNear(1, 1, rows / 2, cols / 2, 0, far, landOk, r, c)) {
            addPlant(ResourceKind::Food, r, c);
        }
    }

    // Rừng: các cụm cây gỗ quanh những tâm ngẫu nhiên (mật độ dày ở giữa cụm). Cây không mọc trên sa mạc trừ khi sát nước (cây cọ ở ốc đảo).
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

    // Thú hoang (game/Wildlife.h): vài con nai cách căn cứ 5-12 ô (nguồn thức ăn đầu ván), sư tử và voi ở xa hơn (cách >= nửa cạnh ngắn của map, ít nhất 6 ô).
    // Chỉ là điểm xuất phát của đơn vị (không chiếm ô), đứng trên ô đi được, không trùng nhau, không sát căn cứ địch.
    {
        auto farFrom = [](int r, int c, int br, int bc) { return std::max(std::abs(r - br), std::abs(c - bc)); };
        auto addAnimal = [&](const char* type, int minBase, int maxBase) {
            for (int attempt = 0; attempt < 300; ++attempt) {
                const int r = rng.Int(0, rows - 1), c = rng.Int(0, cols - 1);
                const int d = farFrom(r, c, base.pr, base.pc);
                if (d < minBase || d > maxBase || farFrom(r, c, base.er, base.ec) < 5) continue;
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
        for (int i = 0; i < lions; ++i) addAnimal("Lion", wildMin, far);
        for (int i = 0; i < elephants; ++i) addAnimal("Elephant", wildMin, far);
    }

    // 4. Kiểm lần cuối (chỉ để chắc ăn: các bước trên đã giữ liên thông). Có vật chiếm ô lúc này, đúng như trong game.
    if (!b.Connected() || CountWalkableRegions(m) != 1) return false;

    m.ClearOccupancy();   // InitializeWorld tự dựng lại lớp ô bị chiếm từ danh sách công trình / mỏ / cây
    result.data = std::move(m.data);
    for (const auto& pl : result.plants) {
        if (pl.kind == ResourceKind::Wood) ++st.woodTrees; else ++st.fruitTrees;
    }
    st.mines = static_cast<int>(result.mines.size());
    out = std::move(result);
    if (stats) *stats = st;
    return true;
}
