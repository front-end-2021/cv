#pragma once
#include <cstdint>

// Điểm trong thế giới (pixel).
struct Waypoint {
    float x;
    float y;
};

// ---- Định danh đơn vị ----
// Các đơn vị tham chiếu tới nhau bằng ID (không dùng con trỏ) nên có thể sinh/xóa quân bất cứ lúc nào mà không sợ con trỏ treo. ID hợp lệ bắt đầu từ 1 và không bao giờ dùng lại.
using EntityId = std::uint32_t;
constexpr EntityId kNoEntity = 0;

constexpr float kSquareSize = 40.0f; // kích thước hitbox của một đơn vị (pixel)

// ---- Kinh tế & xây dựng ----
constexpr int kMineTiles = 2;                // mỏ tài nguyên chiếm kMineTiles x kMineTiles ô
constexpr int kDefaultMineAmount = 1500;     // lượng tài nguyên của mỏ khi file map không ghi

// ---- Tài nguyên trên bản đồ ----
// Mọi nguồn tài nguyên (mỏ vàng, cây lấy gỗ, cây lấy quả) đều là ResourceNode (entity/ResourceNode.h); `ResourceKind` cho biết nó cho ra thứ gì.
// Thợ mang đúng một loại tài nguyên mỗi chuyến và nộp vào kho của phe (GameState::Stock).
enum class ResourceKind : std::uint8_t {
    Gold,   // mỏ vàng (@mine)
    Wood,   // cây lấy gỗ (@tree)
    Food,   // cây lấy quả (@fruit)
    Count
};
constexpr int kResourceKindCount = static_cast<int>(ResourceKind::Count);

// Nguồn tài nguyên loại này có che tầm nhìn không (xem Sight.h): cây lấy gỗ và cây lấy quả có, mỏ vàng thì không (chỉ công trình, cây và đá che).
constexpr bool ResourceBlocksSight(ResourceKind kind) { return kind == ResourceKind::Wood || kind == ResourceKind::Food; }

constexpr int kTreeTiles = 1;                // cây (gỗ, quả) chiếm kTreeTiles x kTreeTiles ô; mỏ vàng thì kMineTiles
constexpr int kDefaultTreeAmount = 100;      // lượng gỗ của một cây khi file map không ghi
constexpr int kDefaultFruitAmount = 60;      // lượng quả của một cây quả khi file map không ghi

// Số ô mỗi cạnh mà một nguồn tài nguyên loại `kind` chiếm.
constexpr int ResourceTiles(ResourceKind kind) { return kind == ResourceKind::Gold ? kMineTiles : kTreeTiles; }
// Lượng mặc định của một nguồn tài nguyên loại `kind`.
constexpr int DefaultResourceAmount(ResourceKind kind) {
    return kind == ResourceKind::Wood ? kDefaultTreeAmount : (kind == ResourceKind::Food ? kDefaultFruitAmount : kDefaultMineAmount);
}
// Tên tài nguyên để hiện trên HUD ("Gold", "Wood", "Food").
constexpr const char* ResourceName(ResourceKind kind) {
    return kind == ResourceKind::Wood ? "Wood" : (kind == ResourceKind::Food ? "Food" : "Gold");
}

// ---- Mô phỏng chạy theo nhịp cố định, tách khỏi tốc độ khung hình ----
constexpr int   kTickRate = 30;                                 // số tick logic mỗi giây
constexpr float kTickDt = 1.0f / static_cast<float>(kTickRate); // thời gian của một tick (giây)
constexpr int   kMaxTicksPerFrame = 5;                          // chặn "vòng xoáy chết" khi máy quá chậm
constexpr float kMaxFrameDt = 0.25f;                            // một khung hình dài hơn mức này bị cắt bớt

// ---- Di chuyển & tìm đường ----
// Hitbox "phình" thêm 10% dùng khi KIỂM TRA đường đi (làm mượt đường, chọn điểm đích): lính đi sát tường vẫn không bị vẽ đè lên tường. Vẫn đủ nhỏ để chui qua khe 1 ô và đứng được sát mép bản đồ.
constexpr float kPathClearance = kSquareSize * 1.1f;
// Yêu cầu tìm đường được xếp hàng và phục vụ có ngân sách mỗi tick, để một lệnh cho cả đội quân đông trên bản đồ lớn không làm khựng một khung hình (xem game/PathService.h).
constexpr int kMaxPathRequestsPerTick = 16;   // số yêu cầu tối đa phục vụ mỗi tick
constexpr int kPathNodeBudgetPerTick = 3000;  // tổng số ô A* được mở mỗi tick (luôn phục vụ được ít nhất 1 yêu cầu)
constexpr int kGroupSearchMinUnits = 10;      // nhóm từ ngần này lính trở lên: một lần tìm đường chung (FlowField)
