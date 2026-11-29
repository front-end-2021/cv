#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include "Common.h"

struct GameState;

// ===========================================================================
// Thông báo bị tấn công: khi một lính (hoặc công trình) phe ta bị kẻ địch đánh trúng, người chơi được báo bằng
//   - dòng chữ đỏ ở giữa phía trên màn hình ("Your units are under attack!" / "Your building is under attack!") trong kAlertBannerTime giây (game/Hud.cpp)
//   - chấm đỏ nháy kèm vòng tròn loe ra trên minimap tại chỗ bị đánh (game/Minimap.cpp)
//   - vòng đỏ loe ra quanh chỗ bị đánh trên màn hình, hoặc mũi tên đỏ ở mép màn hình chỉ về hướng đó nếu chỗ đó đang ngoài màn hình (game/Render.cpp)
//   - phím Tab đưa camera tới chỗ bị đánh gần nhất (FocusCameraOnLastAlert)
//
// Mỗi chỗ bị đánh là MỘT cảnh báo (AttackAlert): các đòn trúng trong bán kính kAlertMergeRadius quanh một cảnh báo đang sống được gộp vào cảnh báo đó
// (làm nó trẻ lại, dời về chỗ vừa bị đánh), nên một trận đánh liên tục chỉ có một vòng nháy và một dòng chữ. Dòng chữ chỉ hiện khi có cảnh báo MỚI
// (chỗ khác, hoặc cùng chỗ nhưng đã yên hơn kAlertLifetime giây). Cảnh báo hết hạn sau kAlertLifetime giây kể từ đòn trúng gần nhất.
//
// Cảnh báo sinh ra trong mô phỏng (game/Simulation.cpp gọi RegisterAttackAlert ngay sau khi sát thương được áp dụng) và già đi theo tick (UpdateAlerts),
// nên test được bằng cách chạy StepSimulation, không cần cửa sổ. Hiện chỉ lính bị đánh được (công trình chưa bị tấn công được: xem mục 13 phần nợ kỹ thuật
// trong ROADMAP.md); khi làm xong thì gọi RegisterAttackAlert(..., isBuilding = true) ở chỗ công trình nhận sát thương.
// ===========================================================================

constexpr float kAlertLifetime = 5.0f;          // giây một cảnh báo còn hiện, tính từ đòn trúng gần nhất
constexpr float kAlertMergeRadius = 384.0f;     // pixel (6 ô): đòn trúng trong bán kính này của một cảnh báo đang sống thì gộp vào nó
constexpr float kAlertBannerTime = 3.0f;        // giây dòng chữ cảnh báo hiện
constexpr std::size_t kMaxAlerts = 8;           // số cảnh báo sống tối đa; đầy thì bỏ cái cũ nhất
constexpr float kAlertPingPeriod = 1.0f;        // giây một vòng loe ra của hiệu ứng nháy
constexpr float kAlertEdgeMargin = 24.0f;       // mũi tên chỉ hướng nằm cách mép vùng nhìn thấy ngần này pixel

struct AttackAlert {
    float x = 0.0f;         // nơi bị đánh gần nhất (tọa độ thế giới)
    float y = 0.0f;
    float age = 0.0f;       // giây kể từ đòn trúng gần nhất (tăng theo tick, xem UpdateAlerts)
    int hits = 1;           // số đòn đã gộp vào cảnh báo này
    bool building = false;  // đã có công trình bị đánh trong cảnh báo này
};

// Pha của hiệu ứng loe ra: 0 (vừa bắt đầu vòng) -> 1 (vòng loe hết cỡ), lặp lại mỗi kAlertPingPeriod giây. Một cảnh báo mới bắt đầu ở pha 0.
inline float AlertPhase(const AttackAlert& a) {
    const float t = a.age / kAlertPingPeriod;
    return t - std::floor(t);
}

// Độ đậm 1 -> 0 theo tuổi (mờ dần tới lúc hết hạn).
inline float AlertFade(const AttackAlert& a) {
    return std::clamp(1.0f - a.age / kAlertLifetime, 0.0f, 1.0f);
}

// Có một lính (isBuilding = false) hoặc công trình (true) phe ta vừa bị đánh trúng tại (x, y): tạo / làm mới cảnh báo, nhớ chỗ đó cho phím Tab,
// và hiện dòng chữ nếu là cảnh báo mới.
void RegisterAttackAlert(GameState& g, float x, float y, bool isBuilding);

// Gọi mỗi tick: cảnh báo già thêm dt giây, cái nào quá kAlertLifetime thì bị xóa; dòng chữ đếm lùi.
void UpdateAlerts(GameState& g, float dt);

// Xóa mọi cảnh báo và quên chỗ bị đánh gần nhất (ván mới).
void ClearAlerts(GameState& g);

// Đưa camera tới chỗ bị đánh gần nhất (phím Tab). false (kèm thông báo "No recent attacks") nếu ván này chưa lần nào phe ta bị đánh.
// Nhớ chỗ đó kể cả khi cảnh báo đã hết hạn.
bool FocusCameraOnLastAlert(GameState& g, int windowW, int windowH);

// Chỗ vẽ cảnh báo trên màn hình. Vùng nhìn thấy là hình chữ nhật (0, 0, viewW, viewH) (cửa sổ trừ phần đáy bị HUD che).
struct AlertMarker {
    bool onScreen = false;  // cảnh báo nằm trong vùng nhìn thấy: vẽ vòng quanh (x, y)
    float x = 0.0f;         // vị trí vẽ trên màn hình: chính điểm đó nếu onScreen, không thì điểm trên mép (lùi vào `margin`) gần hướng của cảnh báo nhất
    float y = 0.0f;
    float dirX = 0.0f;      // hướng (vector đơn vị) từ tâm vùng nhìn thấy tới cảnh báo; chỉ có nghĩa khi !onScreen (mũi tên chỉ theo hướng này)
    float dirY = 0.0f;
};
AlertMarker ComputeAlertMarker(const AttackAlert& a, float camX, float camY, float viewW, float viewH, float margin);
