#pragma once
#include <cstdint>
#include <vector>
#include "game/GameState.h"

// ===========================================================================
// Lệnh từ bàn phím và chế độ đặt nhà. Tách khỏi SDL (chỉ nhận dữ liệu thuần) để kiểm thử được không cần cửa sổ; main.cpp chỉ việc đổi phím / chuột thành các lời gọi này.
//
//   B               đang chọn công trình huấn luyện được: huấn luyện LÍNH ĐÁNH GẦN (Barracks: Soldier) - xem dòng "B / A / C" bên dưới.
//                   Không thì: vào chế độ đặt nhà (cần đang chọn ít nhất một thợ). Khi ĐANG đặt nhà thì B không thoát chế độ mà chọn Barracks (xem dòng N / E / B)
//   B / A / C       đang chọn công trình huấn luyện được (đã xây xong): huấn luyện đơn vị theo VAI TRÒ, không phụ thuộc thứ tự trong Data/buildings.txt:
//                     B = lính đánh gần (không phải thợ, đạn bay projectile = 0; Barracks: Soldier)
//                     A = lính bắn xa   (projectile > 0; Barracks: Archer)
//                     C = thợ           (buildspeed > 0; Townhall: Worker)
//                   (xem kTrainMeleeHotkey / kTrainRangedHotkey / kTrainWorkerHotkey, TrainRoleOf, HandleTrainHotkey). Thay cho phím số 1 / 2 trước đây.
//                   Công trình đang chọn không huấn luyện được loại đó thì chỉ hiện thông báo. Mỗi vai trò có nhiều loại thì phím chọn loại đầu tiên (loại khác dùng nút Train trên HUD).
//                   Không chọn công trình huấn luyện được nào thì A / B làm việc cũ (Attack-move / Build); C không làm gì. Ctrl + phím không huấn luyện.
//   N / E / B       đang đặt nhà: chọn loại công trình thứ 1 / 2 / 3 trong Data/buildings.txt (mặc định Townhall / House / Barracks), không phân biệt hoa thường
//                   (xem kBuildingHotkeys). Phím chữ thay cho phím số 1 / 2 / 3 trước đây
//   1..9            gọi nhóm điều khiển n (chọn đúng các lính / công trình đã lưu trong nhóm), kể cả khi đang chọn công trình huấn luyện được:
//                   phím số không còn huấn luyện. Đang đặt nhà: phím số bị bỏ qua
//   Ctrl+1..9         lưu vùng chọn thành nhóm điều khiển n: các lính phe ta đang chọn, hoặc nếu không chọn lính nào thì các công trình phe ta đang chọn
//   số n, rồi Space   gọi nhóm n rồi giữ Space: camera nhảy tới thành viên đầu nhóm (lính hoặc công trình có id nhỏ nhất, xem FocusCameraOnSelection)
//   H                 camera về nhà chính (Townhall: xem FindMainBase), không đổi vùng chọn và không thoát chế độ đặt nhà / Attack-move
//   chuột trái        đang đặt nhà: đặt móng tại bóng mờ (xanh = được, đỏ = không)
//   chuột phải/Esc    đang đặt nhà: thoát chế độ
//   Delete/Backspace  đang đặt nhà: thoát chế độ; không thì: hủy công trình xây dở đang chọn (hoàn 75%), hoặc hủy đơn vị cuối hàng đợi của công trình đang chọn (hoàn đủ)
//   S               Stop: lính đang chọn bỏ mọi lệnh / việc đang làm và đứng lại
//   D               Hold position: lính đang chọn giữ vị trí, chỉ đánh kẻ trong tầm đánh, không đuổi theo (trước đây là H; H nhường cho "về nhà chính", xem kHoldHotkey / kHomeHotkey)
//   A               bật/tắt chế độ Attack-move (cần đang chọn lính); chuột trái: đi tới điểm đó và đánh mọi kẻ địch gặp trên đường (bấm lên kẻ địch thì tấn công thẳng kẻ đó); chuột phải/Esc: thoát chế độ
//   (đang đặt nhà: S và D bị bỏ qua, còn N / E / B là phím chọn loại công trình (A bị bỏ qua) chứ không ra lệnh Attack-move / Build / huấn luyện; vào chế độ đặt nhà, hoặc bấm S / D, thì thoát chế độ Attack-move)
// ===========================================================================

// Vào chế độ đặt nhà với loại công trình `buildingType` (-1 = loại đầu tiên). false (kèm thông báo) nếu không đang chọn thợ nào hoặc loại không có.
bool BeginPlacement(GameState& g, int buildingType = -1);
void CancelPlacement(GameState& g);

// Cập nhật bóng mờ theo vị trí chuột (tọa độ màn hình): bám vào lưới ô, tâm công trình ở gần con trỏ nhất, rồi kiểm tra đặt được không (g.placement.status). Gọi mỗi khung hình khi đang đặt nhà.
void UpdatePlacement(GameState& g, float mouseX, float mouseY);

// Đặt móng tại bóng mờ hiện tại và giao các thợ đang chọn đi xây. Thành công thì thoát chế độ đặt nhà và trả về true; thất bại thì ở lại chế độ đặt nhà, hiện thông báo lý do.
bool ConfirmPlacement(GameState& g);

// ---- Lệnh cho lính: Stop / Hold position / Attack-move (phần tính toán nằm ở game/Orders.h) ----

// Vào chế độ chờ chọn điểm Attack-move. false (kèm thông báo) nếu không đang chọn lính phe ta nào.
bool BeginAttackMoveMode(GameState& g);
void CancelAttackMoveMode(GameState& g);
// Chuột trái ở chế độ Attack-move tại điểm THẾ GIỚI (worldX, worldY): ra lệnh cho lính đang chọn rồi thoát chế độ.
// false nếu không ở chế độ này hoặc không còn lính nào để ra lệnh (khi đó vẫn thoát chế độ).
bool ConfirmAttackMove(GameState& g, float worldX, float worldY);

void HandleStopKey(GameState& g);
void HandleHoldKey(GameState& g);
void HandleAttackMoveKey(GameState& g);

// ---- Phím tắt có nhãn trên HUD (chữ thường; mã phím SDL của chữ cái chính là mã ASCII chữ thường) ----
// main.cpp và nhãn trên nút HUD đều lấy từ đây nên đổi phím chỉ sửa ở một chỗ. Phải khác nhau và khác S / A / B / N / E (xem test Hotkeys).
inline constexpr char kHoldHotkey = 'd';   // Hold position
inline constexpr char kHomeHotkey = 'h';   // camera về nhà chính
// Chữ HOA của phím, để ghi lên nút HUD.
constexpr char HotkeyLabel(char key) { return (key >= 'a' && key <= 'z') ? static_cast<char>(key - 'a' + 'A') : key; }

// Phím H: đưa camera về nhà chính của phe ta (FocusCameraOnMainBase) cho cửa sổ rộng windowW x windowH. Chỉ dời camera: không đổi vùng chọn, không thoát chế độ đặt nhà / Attack-move.
// Phe ta không có nhà chính (map không có Townhall, hoặc đã mất) thì camera giữ nguyên và hiện thông báo. Trả về true nếu đã dời camera.
bool HandleHomeKey(GameState& g, int windowW, int windowH);

void HandleBuildKey(GameState& g);

// ---- Chọn loại công trình khi đang đặt nhà: phím chữ n / e / b (hoặc nút trên HUD) ----

// Phím chọn loại công trình thứ i (từ 0) trong Data/buildings.txt: phần tử i ứng với loại thứ i (0 = Townhall, 1 = House, 2 = Barracks).
// Loại nào ở ngoài mảng này (bảng có nhiều hơn 3 loại) không có phím tắt, chỉ chọn được bằng nút trên HUD. Muốn đổi phím thì sửa ở đây.
inline constexpr char kBuildingHotkeys[] = { 'n', 'e', 'b' };
inline constexpr int kBuildingHotkeyCount = static_cast<int>(sizeof(kBuildingHotkeys));

// Phím (chữ HOA, để ghi trên nút HUD) của loại công trình `buildingType`; 0 nếu loại đó không có phím tắt.
char BuildingHotkeyLabel(int buildingType);
// Chọn loại công trình `buildingType` khi đang đặt nhà (bóng mờ đổi theo ở lần UpdatePlacement kế tiếp). Bỏ qua nếu không đang đặt nhà hoặc không có loại đó.
void ChooseBuildingType(GameState& g, int buildingType);
// Phím chữ `key` (ASCII, không phân biệt hoa thường) khi đang đặt nhà: n / e / b chọn loại công trình tương ứng.
// true nếu phím đã được dùng làm phím chọn công trình (kể cả khi bảng không có loại đó), để nơi gọi không xử lý tiếp (đặc biệt là B không được bật/tắt chế độ đặt nhà);
// false nếu không đang đặt nhà hoặc phím không phải phím chọn công trình.
bool HandleBuildingHotkey(GameState& g, char key);

// ---- Phím huấn luyện B / A / C (thay cho phím số) ----

// Vai trò của một loại đơn vị khi huấn luyện, lấy từ chỉ số trong Data/units.txt (không dựa vào tên): thợ (buildspeed > 0), lính bắn xa (projectile > 0), còn lại là lính đánh gần.
enum class TrainRole : std::uint8_t { Worker, Melee, Ranged };
inline constexpr char kTrainMeleeHotkey = 'b';    // lính đánh gần
inline constexpr char kTrainRangedHotkey = 'a';   // lính bắn xa
inline constexpr char kTrainWorkerHotkey = 'c';   // thợ
TrainRole TrainRoleOf(const UnitType& type);
// Phím (chữ thường) huấn luyện loại đơn vị `type`; dùng HotkeyLabel để ghi chữ hoa lên nút HUD.
char TrainHotkeyOf(const UnitType& type);
// Phím chữ `key` (ASCII, không phân biệt hoa thường): huấn luyện loại đầu tiên đúng vai trò trong TrainableUnitTypes (qua TrainOption).
// true nếu phím đã được dùng làm phím huấn luyện (kể cả khi công trình đang chọn không huấn luyện được loại đó: khi ấy chỉ hiện thông báo), để nơi gọi không xử lý tiếp;
// false nếu đang đặt nhà (A / B lúc đó chọn loại công trình), không phải phím huấn luyện, hoặc không chọn công trình huấn luyện được nào (A = Attack-move, B = Build như thường).
bool HandleTrainHotkey(GameState& g, char key);

// Phím số: gọi nhóm điều khiển `number` (xem bảng phím ở đầu file); đang đặt nhà thì bị bỏ qua. Không huấn luyện (xem HandleTrainHotkey).
void HandleNumberKey(GameState& g, int number);
// Huấn luyện loại đơn vị thứ `index` (từ 0) trong TrainableUnitTypes, ở công trình đang chọn có hàng đợi ngắn nhất; hiện thông báo nếu không được.
// Nút Train trên HUD và HandleTrainHotkey gọi hàm này. Bỏ qua nếu `index` ngoài danh sách.
void TrainOption(GameState& g, int index);
// Ctrl+số: lưu vùng chọn (lính, hoặc công trình nếu không chọn lính nào) thành nhóm điều khiển `number` (1..kControlGroupCount), kèm thông báo; không chọn gì của phe ta thì báo lỗi và giữ nguyên nhóm cũ.
void HandleSaveGroupKey(GameState& g, int number);
void HandleCancelKey(GameState& g);

// Các loại đơn vị mà bộ công trình đang chọn huấn luyện được (chỉ công trình đã xây xong), theo thứ tự xuất hiện đầu tiên, không trùng. 
// Nút Train thứ i trên HUD huấn luyện phần tử thứ i của danh sách này; phím B / A / C chọn phần tử theo vai trò (HandleTrainHotkey). Trả về chỉ số trong UnitTypeTable.
std::vector<int> TrainableUnitTypes(const GameState& g);
