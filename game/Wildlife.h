#pragma once
#include "game/GameState.h"

// ===========================================================================
// Thú hoang: đơn vị phe Team::Neutral đặt bằng "@animal <cột> <hàng> <Loại>" trong file map (game/World.cpp).
//
//   - Mỗi loại (Data/units.txt) có `food` (thức ăn trong xác), `decay` (thức ăn mất đi mỗi giây khi đã thành xác)
//     và `temper` (tính khí):
//       Deer      temper flee   : không đánh ai; bị đánh thì bỏ chạy kFleeDistance ra xa kẻ đánh (FleeFrom).
//       Lion      temper normal : như lính địch của MỌI phe: tự săn ai lọt vào AggroRange, bị đánh thì đánh trả.
//       Elephant  temper defend : không tự gây sự; bị đánh thì đánh trả và đuổi tới kDefendLeash. Trâu nhưng chậm.
//   - Lính (cả phe ta lẫn AI địch) không TỰ chọn đánh thú hiền (Unit::IsPassiveAnimal); sư tử thì có. Người chơi
//     muốn săn thì chuột phải lên con thú (lệnh đánh bình thường).
//   - Thú chết thì để lại XÁC (SpawnCarcasses): nguồn thức ăn 1x1 ô CHIẾM Ô như cây (không đi qua, không xây đè được;
//     không che tầm nhìn), ở ô nó ngã xuống hoặc ô trống gần nhất (CanHoldCarcass). Thợ lấy thịt như hái cây quả (chuột phải
//     lên xác, đứng ở ô kề bên) rồi mang về kho thành thức ăn. Thợ nào ra đòn kết liễu mà đang rảnh thì tự đi lấy thịt luôn.
//     Xác hết thịt thì biến mất và trả ô lại.
//     Thú bị QUÂN (lính, cung thủ, lính địch...) kết liễu thì xác thối luôn, không để lại gì (Unit::killedByMilitary).
//     Thợ giết, thú săn thú (sư tử giết nai), hoặc chết không rõ ai giết thì vẫn để xác.
//   - Thú săn mồi (thú temper normal, như sư tử) tự săn cả thú hiền biết chạy (temper flee, như nai) dù cùng phe Neutral;
//     không đụng tới thú temper defend (voi). IsPrey quyết định.
//   - Xác hao dần theo thời gian (UpdateCarcassDecay), dù có ai lấy hay không; hết thì biến mất.
//   - Thú không tính vào thắng / thua và không chọn được.
// ===========================================================================
constexpr float kFleeDistance = 256.0f;       // thú hiền bị đánh thì chạy xa chừng này (pixel, 4 ô)
constexpr float kDefendLeash = 384.0f;        // thú temper defend đuổi kẻ đánh nó tối đa chừng này (pixel, 6 ô)
constexpr int   kCarcassSearchRadius = 3;     // tìm ô đặt xác trong bán kính (ô) quanh chỗ thú ngã xuống; không có ô nào hợp thì mất xác

// `hunter` có được TỰ chọn đánh `o` không (dùng cho mọi lần tự chọn mục tiêu, game/Ai.cpp): khác phe và `o` không phải thú hiền;
// riêng thú săn mồi (thú temper normal) còn săn được thú temper flee dù cùng phe. Không xét còn sống / tầm nhìn / khoảng cách.
bool IsPrey(const Unit& hunter, const Unit& o);

// Cho `u` (thú hiền) chạy ra xa `threat` khoảng kFleeDistance: thẳng ra xa trước, bị chặn thì lệch dần sang hai bên.
// Chỗ chạy tới thành "nhà" mới (không quay lại chỗ vừa bị đánh). false nếu không tìm được chỗ nào.
bool FleeFrom(GameState& g, Unit& u, const Unit& threat);

// Ô (row, col) đặt xác được không: đi được và chưa bị chiếm (IsWalkableTile), không có lính còn sống nào đang đè lên ô
// (nếu không lính sẽ kẹt trong vật cản), và chặn ô này không cắt rời các ô đi được quanh nó (không bịt cầu hẹp, khe đá, lối 1 ô).
bool CanHoldCarcass(const GameState& g, int row, int col);

// Thú vừa chết (còn chưa để xác) thì đặt xác (trừ khi bị quân giết: xác thối luôn); thợ kết liễu nó mà đang rảnh thì giao việc lấy thịt. Gọi mỗi tick sau phần đánh nhau.
// Trả về số xác vừa đặt.
int SpawnCarcasses(GameState& g);

// Xác mất `decayPerSec` thức ăn mỗi giây (cộng dồn phần lẻ). Xác cạn được RemoveDepletedResources dọn đi.
void UpdateCarcassDecay(GameState& g, float dt);