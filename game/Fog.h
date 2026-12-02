#pragma once
#include <cstdint>
#include <vector>
#include "Common.h"
#include "entity/Footprint.h"

struct GameState;
class Unit;
class Building;

// ===========================================================================
// Fog of war (sương mù chiến trường) của PHE TA. Mỗi ô của bản đồ ở một trong ba trạng thái:
//   Unexplored: chưa từng nhìn thấy -> vẽ đen kịt, ẩn cả địa hình lẫn mỏ / công trình nằm trên đó
//   Explored:   từng nhìn thấy nhưng giờ không có ai nhìn -> vẽ mờ; thấy địa hình, mỏ và công trình địch đã từng thấy, KHÔNG thấy lính địch
//   Visible:    đang nằm trong tầm nhìn (Entity::Vision) của lính hoặc công trình phe ta -> vẽ rõ, thấy cả lính địch
//
// Cách tính (UpdateFog, mỗi tick mô phỏng): mọi ô Visible về Explored, rồi mỗi lính còn sống và mỗi công trình (cả móng đang xây) của phe ta
// làm các ô có TÂM nằm trong bán kính Vision quanh nó VÀ có đường nhìn tới (Sight.h) thành Visible. Tầm nhìn là hình tròn nhưng bị che: công trình (của cả hai phe),
// cây (gỗ và quả) và đá chặn đường nhìn nên phần nằm sau chúng vẫn tối (bản thân vật che thì thấy được); nước và mỏ vàng không che. Công trình phe ta nhìn ra từ
// trong lòng nó. Bán kính tối thiểu là một ô, nên ô lính đang đứng luôn Visible kể cả khi Vision = 0. Ô đã Explored không bao giờ quay về Unexplored (trừ khi dựng lại ván: ResetFog).
//
// Sương mù chỉ ảnh hưởng PHE TA: AI địch không có sương mù (nhưng cũng bị vật che chặn đường nhìn: lính địch chỉ tự phát hiện lính ta khi có đường nhìn, xem game/Ai.h). Nó có tác dụng ở năm nơi:
//   - vẽ: lớp phủ đen / mờ lên bản đồ, lính địch ngoài tầm nhìn và công trình địch chưa từng thấy không được vẽ (game/Render.cpp, game/Minimap.cpp)
//   - bấm chuột: không bấm trúng / tấn công được lính địch đang khuất (FindEnemyAt trong game/Orders.cpp)
//   - tự chọn mục tiêu của lính phe ta: không tự đánh lính địch mà phe ta không nhìn thấy (game/Ai.cpp)
//   - công trình địch: nhớ "đã từng thấy" (Building::seenByPlayer); đã thấy rồi thì còn vẽ (mờ) kể cả khi khuất
//   - đặt nhà: không đặt được lên ô chưa khám phá (CheckPlacement trong game/Construction.cpp)
//
// Tắt (FogOfWar::enabled = false, mặc định của GameState) thì MỌI hàm truy vấn bên dưới coi như thấy hết, nên code và test cũ không đổi gì.
// main.cpp bật sương mù khi khởi động game. Lưới được dựng lại mỗi ván mới (InitializeWorld gọi ResetFog).
// ===========================================================================

enum class FogState : std::uint8_t { Unexplored = 0, Explored = 1, Visible = 2 };

struct FogOfWar {
    bool enabled = false;
    int rows = 0;                   // kích thước lưới (khớp bản đồ lúc dựng; UpdateFog dựng lại nếu bản đồ đổi cỡ)
    int cols = 0;
    std::vector<FogState> cells;    // rows x cols, từng hàng một; rỗng = chưa dựng
};

// Dựng lại lưới theo bản đồ hiện tại: mọi ô Unexplored, mọi công trình địch về "chưa từng thấy". Nếu sương mù đang bật thì tính luôn tầm nhìn
// ban đầu (để khung hình đầu tiên đã thấy quanh lính xuất phát). Giữ nguyên cờ enabled.
void ResetFog(GameState& g);

// Bật / tắt sương mù. Bật lại thì giữ phần đã khám phá trước đó (nếu lưới còn khớp bản đồ) rồi tính lại tầm nhìn ngay.
void SetFogEnabled(GameState& g, bool enabled);

// Tính lại tầm nhìn từ lính và công trình phe ta (xem mô tả ở đầu file), và ghi nhớ công trình địch vừa được nhìn thấy. Gọi mỗi tick (game/Simulation.cpp).
// Không làm gì khi sương mù tắt.
void UpdateFog(GameState& g);

// Sương mù có đang có tác dụng không: đã bật VÀ lưới khớp bản đồ. Khi false mọi truy vấn dưới đây coi như thấy hết.
bool FogActive(const GameState& g);

// Trạng thái của ô (row, col). Sương mù không có tác dụng -> Visible; ô ngoài bản đồ -> Unexplored.
FogState FogAtTile(const GameState& g, int row, int col);
bool IsTileVisible(const GameState& g, int row, int col);
bool IsTileExplored(const GameState& g, int row, int col);    // Explored hoặc Visible

// Điểm thế giới (wx, wy) có đang nằm trong ô Visible không (ngoài bản đồ -> không, trừ khi sương mù không có tác dụng).
bool IsPointVisible(const GameState& g, float wx, float wy);

// Lính này có được vẽ / bấm trúng / tự đánh được bởi phe ta không: lính phe ta luôn có; lính địch chỉ khi đứng trên ô Visible.
bool IsUnitVisibleToPlayer(const GameState& g, const Unit& u);
// Công trình phe ta luôn có; công trình địch có khi đã từng được nhìn thấy (còn vẽ, mờ, cả lúc khuất).
bool IsBuildingVisibleToPlayer(const GameState& g, const Building& b);

// Hình chữ nhật ô (công trình, mỏ) có ít nhất một ô đã khám phá / đang nhìn thấy không.
bool IsFootprintExplored(const GameState& g, const Footprint& fp);
bool IsFootprintVisible(const GameState& g, const Footprint& fp);
