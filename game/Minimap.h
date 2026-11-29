#pragma once
#include <SDL3/SDL.h>
#include <vector>
#include "game/GameState.h"

// ===========================================================================
// Minimap: bản đồ thu nhỏ ở góc trái bảng đáy HUD (vị trí do game/Hud.cpp quyết định: BuildHudLayout / HudMinimapView).
//   - Vẽ: địa hình, mỏ, công trình, lính (phe ta vàng, lính đang chọn xanh sáng, địch đỏ) và khung trắng là vùng camera đang nhìn thấy.
//     Có sương mù (game/Fog.h): ô chưa khám phá đen kịt, ô đã khám phá mà đang khuất thì mờ; mỏ chưa khám phá, công trình địch chưa từng thấy
//     và lính địch ngoài tầm nhìn không được vẽ.
//     Có cảnh báo bị tấn công (game/Alerts.h): chấm đỏ nháy kèm vòng vuông loe ra tại mỗi chỗ phe ta vừa bị đánh.
//   - Chuột trái bấm / kéo: đưa camera tới điểm đó. Đang đặt nhà thì cũng được (cuộn tới chỗ muốn xây rồi đặt).
//     Đang chờ chọn điểm Attack-move: chuột trái bấm lên minimap là Attack-move tới điểm đó, camera đứng yên.
//   - Chuột phải: ra lệnh như chuột phải trên thế giới (đi / tấn công / đào / đặt điểm tập kết) tại điểm tương ứng.
//   - Chuột đang nằm trên minimap (hoặc đang kéo) thì camera không cuộn bằng mép cửa sổ (xem UpdateGameFrame).
//
// Phần tính toán (khung, đổi tọa độ, bấm, kéo, chia địa hình) chỉ dùng kiểu SDL_FRect nên test được không cần cửa sổ;
// DrawMinimap dùng cùng những hàm đó nên hình vẽ và vùng bấm không thể lệch nhau.
// ===========================================================================

constexpr float kMinimapMinSide = 48.0f;    // hộp chứa minimap có cạnh ngắn hơn ngần này thì ẩn minimap (cửa sổ quá nhỏ)

// Khung minimap trên màn hình. Mọi tọa độ là pixel cửa sổ; x, y, w, h của rect luôn là số nguyên để các ô địa hình khít nhau, không hở không chồng.
struct MinimapView {
    bool visible = false;               // false: không vẽ, không bấm được
    SDL_FRect rect{ 0.0f, 0.0f, 0.0f, 0.0f };   // vùng bản đồ thu nhỏ
    float scaleX = 0.0f;                // pixel minimap / pixel thế giới (rect.w / bề rộng thế giới)
    float scaleY = 0.0f;                // (rect.h / bề cao thế giới) -- gần bằng scaleX, chỉ lệch do làm tròn rect về số nguyên
};

// Khung minimap vừa tỉ lệ bản đồ và nằm trọn trong hộp (boxX, boxY, boxW, boxH): dính mép trái hộp, canh giữa theo chiều dọc.
// visible = false nếu bản đồ rỗng hoặc hộp có cạnh ngắn hơn kMinimapMinSide.
MinimapView MakeMinimapView(const TileMap& map, float boxX, float boxY, float boxW, float boxH);

bool MinimapContains(const MinimapView& v, float x, float y);

// Điểm màn hình (x, y) -> tọa độ thế giới. Điểm nằm ngoài khung được kẹp vào mép khung (kéo chuột ra ngoài minimap vẫn có kết quả hợp lệ).
Waypoint MinimapToWorld(const MinimapView& v, float x, float y);
// Điểm thế giới -> điểm màn hình trên minimap (không kẹp).
SDL_FPoint WorldToMinimap(const MinimapView& v, float wx, float wy);
// Hình chữ nhật thế giới -> minimap, đã cắt vào khung. w = h = 0 nếu không giao với khung.
SDL_FRect WorldRectToMinimap(const MinimapView& v, float wx, float wy, float ww, float wh);
// Vùng camera đang nhìn thấy (phần cửa sổ phía trên HUD đáy), trên minimap, đã cắt vào khung.
SDL_FRect MinimapCameraRect(const GameState& g, const MinimapView& v, int windowW, int windowH);

// Đặt camera sao cho điểm thế giới (wx, wy) nằm giữa phần cửa sổ nhìn thấy được (trừ phần đáy bị HUD che), kẹp trong bản đồ.
void CenterCameraOn(GameState& g, float wx, float wy, int windowW, int windowH);

// ---- Chuột ----

// Chuột trái nhấn tại (x, y) trên màn hình. true nếu bấm trúng minimap (khi đó cú bấm đã được dùng hết); false nếu minimap ẩn hoặc bấm ngoài khung.
//   Đang chờ chọn điểm Attack-move: Attack-move tới điểm đó (camera đứng yên, không bắt đầu kéo).
//   Không thì: đưa camera tới điểm đó và bắt đầu kéo (g.minimapDragging).
bool MinimapLeftPress(GameState& g, const MinimapView& v, int windowW, int windowH, float x, float y);
// Gọi mỗi khung hình: đang kéo thì camera bám theo chuột (chuột ra ngoài khung thì kẹp vào mép). Minimap biến mất giữa lúc kéo (cửa sổ bị thu nhỏ) thì thôi kéo.
void UpdateMinimapDrag(GameState& g, const MinimapView& v, int windowW, int windowH, float mouseX, float mouseY);
// Nhả chuột trái (hoặc thả chuột khỏi cửa sổ): thôi kéo.
void EndMinimapDrag(GameState& g);
// Chuột phải tại (x, y): ra lệnh như IssueSmartOrder tại điểm thế giới tương ứng. true nếu bấm trúng minimap.
bool MinimapRightClick(GameState& g, const MinimapView& v, float x, float y);

// ---- Vẽ ----

// Một hình chữ nhật địa hình cùng loại trên minimap.
struct MinimapCell {
    SDL_FRect rect;
    Tile tile;
};
// Một hình chữ nhật sương mù cùng trạng thái trên minimap (chỉ ô chưa khám phá hoặc đang khuất; ô đang thấy không có hình nào).
struct MinimapFogCell {
    SDL_FRect rect;
    FogState state;
};
// Chia địa hình thành các hình chữ nhật cùng loại (gộp các ô liền nhau trên một hàng) phủ KÍN khung minimap, không hở, không chồng.
// Bản đồ lớn tới mức một ô nhỏ hơn 1 pixel thì lấy mẫu thưa (mỗi nhóm ô lấy ô đầu) để số hình chữ nhật không vượt quá số pixel.
std::vector<MinimapCell> BuildMinimapTerrain(const TileMap& map, const MinimapView& v);
// Các hình chữ nhật sương mù (ô Unexplored và Explored; bỏ qua ô Visible), chia theo CÙNG cách và cùng cạnh với BuildMinimapTerrain nên khít với địa hình bên dưới.
// Rỗng nếu sương mù không có tác dụng (game/Fog.h: FogActive) hoặc minimap ẩn.
std::vector<MinimapFogCell> BuildMinimapFog(const GameState& g, const MinimapView& v);

void DrawMinimap(SDL_Renderer* r, const GameState& g, const MinimapView& v, int windowW, int windowH);
