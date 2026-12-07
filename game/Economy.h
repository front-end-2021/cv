#pragma once
#include "game/GameState.h"

// ===========================================================================
// Kinh tế: vàng / gỗ / thức ăn và slot quân (supply).
//
// Mỗi phe có một kho vàng (GameState::gold). Vàng chỉ vào kho khi thợ NỘP hàng ở một công trình kho (xem game/Work.h), và chỉ ra khỏi kho ở hai chỗ: 
// đặt móng công trình (Entity::Cost của công trình) và đưa đơn vị vào hàng đợi sản xuất (TrainCost: vàng + gỗ + thức ăn). Hủy thì hoàn lại.
//
// Slot quân (Entity::Supply): mỗi đơn vị còn sống chiếm `Supply` slot, và đơn vị đang nằm trong hàng đợi sản xuất cũng chiếm chỗ trước.
// Tổng slot các công trình ĐÃ XÂY XONG cấp ra là giới hạn (Building::supplyProvided). Chỉ việc đưa thêm đơn vị vào hàng đợi mới bị giới hạn này chặn; quân có sẵn từ map vượt giới hạn thì vẫn ở đó.
// ===========================================================================

constexpr float kGatherPerSecond = 3.0f;   // vàng/giây một thợ đào được khi buildspeed = 100
constexpr float kWoodPerSecond = 2.0f;     // gỗ/giây một thợ chặt được khi buildspeed = 100 (chậm hơn đào vàng)
constexpr float kFoodPerSecond = 4.0f;     // thức ăn/giây một thợ hái được khi buildspeed = 100 (nhanh hơn đào vàng)
constexpr float kWorkReachSlack = 10.0f;   // dung sai (px) cộng vào tầm với của thợ: xem WorkReach() trong game/Work.h
constexpr float kApproachNudge = 8.0f;     // điểm thợ đứng làm việc được xích sát vào công trình/mỏ thêm ngần này so với tâm ô kề (px); xem FindApproachPoint
constexpr float kAutoMineRadius = 8.0f * 64.0f; // mỏ đang đào cạn thì thợ tự tìm mỏ khác trong bán kính này (px)
constexpr float kCancelRefundRatio = 0.5f;// hủy công trình xây dở: hoàn lại ngần này giá 0.75 thi` cao qua'
constexpr int kMaxQueueLength = 5;         // số đơn vị tối đa trong hàng đợi của một công trình
constexpr int kJobMaxFailures = 3;         // thợ đi tới chỗ làm việc thất bại ngần lần liên tiếp thì bỏ việc
constexpr float kJobRetryDelay = 0.5f;     // giây chờ giữa hai lần thợ thử đi lại
constexpr int kJobMaxSoftFailures = 12;    // thợ bị lính khác chắn chỗ làm việc ngần lần liên tiếp (mỗi lần đã chờ rồi thử điểm tiếp cận khác) thì tính là một thất bại thật

// Tốc độ thu hoạch (đơn vị/giây khi buildspeed = 100) của từng loại tài nguyên.
constexpr float GatherRate(ResourceKind kind) {
    return kind == ResourceKind::Wood ? kWoodPerSecond : (kind == ResourceKind::Food ? kFoodPerSecond : kGatherPerSecond);
}

bool CanAfford(const GameState& g, Team team, int cost);
// Trừ `cost` vàng. false (và không trừ gì) nếu không đủ.
bool Spend(GameState& g, Team team, int cost);
void Refund(GameState& g, Team team, int amount);

// Giá gồm nhiều loại tài nguyên (đơn vị: vàng + gỗ + thức ăn; xem khóa cost / woodcost / foodcost trong Data/units.txt).
struct ResourceCost {
    int gold = 0;
    int wood = 0;
    int food = 0;
    ResourceCost& operator+=(const ResourceCost& o) { gold += o.gold; wood += o.wood; food += o.food; return *this; }
};

// Giá huấn luyện một đơn vị loại `t`.
inline ResourceCost TrainCost(const UnitType& t) { return ResourceCost{ t.cost, t.woodCost, t.foodCost }; }

// Loại tài nguyên đầu tiên (thứ tự vàng, gỗ, thức ăn) mà phe `team` không đủ để trả `cost`; false nếu đủ hết.
bool FindShortfall(const GameState& g, Team team, const ResourceCost& cost, ResourceKind* missing = nullptr);
bool CanAfford(const GameState& g, Team team, const ResourceCost& cost);
// Trừ cả ba loại cùng lúc. false (và không trừ gì) nếu thiếu bất kỳ loại nào.
bool Spend(GameState& g, Team team, const ResourceCost& cost);
void Refund(GameState& g, Team team, const ResourceCost& cost);
// Chuỗi giá ngắn cho nút lệnh, bỏ các loại bằng 0: "3g 30f 30w" (g = vàng, f = thức ăn, w = gỗ).
std::string FormatCost(const ResourceCost& cost);

// Tổng slot quân đang chiếm: đơn vị còn sống + đơn vị đang chờ trong hàng đợi sản xuất.
int SupplyUsed(const GameState& g, Team team);
// Tổng slot các công trình đã xây xong cấp ra.
int SupplyCap(const GameState& g, Team team);

// Phe còn khả năng có thêm quân không: có công trình đã xây xong huấn luyện được đơn vị.
bool HasProductionBuilding(const GameState& g, Team team);
