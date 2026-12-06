#pragma once
#include "game/GameState.h"

// ===========================================================================
// Hàng đợi yêu cầu tìm đường.
//
// Mọi nơi cần đường đi (lệnh đi, đuổi theo mục tiêu, tính lại khi bị chặn, AI về chỗ cũ) không gọi A* ngay
// mà xếp một PathRequest vào g.pathQueue. Mỗi tick, ProcessPathRequests phục vụ theo thứ tự đến trước
// phục vụ trước, trong ngân sách kMaxPathRequestsPerTick yêu cầu / kPathNodeBudgetPerTick ô A*.
// Nhờ vậy một lệnh cho hàng trăm lính trên bản đồ lớn được dàn ra vài tick thay vì làm khựng một khung hình.
//
// Mỗi lính chỉ có tối đa MỘT yêu cầu còn hiệu lực: xếp yêu cầu mới hoặc đổi lệnh làm yêu cầu cũ lỗi thời
// (so số hiệu Unit::pathTicket) và nó bị bỏ qua khi tới lượt mà không tốn ngân sách.
// ===========================================================================

// ---- Đường vòng khi lính chạm nhau (xem game/Movement.cpp) ----
// Lính KHÔNG đẩy nhau. Chạm lính khác giữa đường thì lính dừng lại và xin đường mới; yêu cầu đó (PathRequest::avoidUnits) được phục vụ
// bằng A* biết tránh vật cản (Pathfinder::Find có tham số obstacles). Vật cản là: lính vừa chặn đường (kể cả khi nó đang đi) và mọi lính
// ĐỨNG YÊN trong bán kính kAvoidScanRadius quanh lính xin đường (lính đang đi sẽ tự dời chỗ, không đáng tránh).
constexpr float kAvoidScanRadius = 4.0f * 64.0f; // chỉ xét lính trong bán kính này (4 ô), cộng với vài lính chặn đường gần đây (Unit::bumpHistory)
constexpr float kAvoidMargin = 4.0f;             // chừa thêm quanh hai hit box chạm nhau (px) để đường vòng không sượt sát
constexpr int kAvoidMaxObstacles = 24;           // tối đa ngần vật cản mỗi lần tìm đường (gần nhất trước)
constexpr float kAvoidSideOffset = 40.0f;        // lệch ngang bao nhiêu thì vật cản "ảo" bên trái lính chặn đường nằm (xem .cpp: luật bên phải)
// Đường vòng không được dài hơn đường thẳng (không tránh lính) quá kAvoidDetourRatio lần + kAvoidDetourSlack px: vòng nửa bản đồ chỉ để
// tránh vài lính đứng chắn một khe hẹp là tệ hơn đứng chờ họ đi khỏi (hoặc tạm xuyên qua: xem Movement.cpp).
constexpr float kAvoidDetourRatio = 1.5f;
constexpr float kAvoidDetourSlack = 192.0f;
// Đang ĐUỔI THEO mục tiêu mà mục tiêu bị lính đứng yên vây kín (không với tới đúng chỗ): vẫn nhận đường tới điểm gần nhất nếu nó gần hơn chỗ đang đứng ít nhất ngần này.
constexpr float kAvoidPartialGain = 16.0f;
constexpr float kAvoidSqueezeTime = 1.5f;        // không tìm được đường vòng: lính được lách qua lính chắn đường (trượt quanh hit box của nó) ngần giây

// Xếp một yêu cầu tìm đường tới (goalX, goalY) cho `u`. Thay thế yêu cầu cũ (nếu có) của lính này.
// Lính đang trong giai đoạn "vừa chạm lính khác" (Unit::avoidTimer > 0) thì yêu cầu mang cờ avoidUnits.
void RequestPath(GameState& g, Unit& u, float goalX, float goalY, PathPurpose purpose);

// Lệnh đi: hủy lệnh cũ, ghi nhớ đích rồi xếp yêu cầu tìm đường. Lính đứng chờ tới khi có đường (thường là tick kế tiếp).
void OrderMoveTo(GameState& g, Unit& u, float goalX, float goalY);

// Lệnh Attack-move: như OrderMoveTo nhưng lính vào chế độ AttackMove (Unit::combatMode): gặp kẻ địch trong tầm phát hiện
// thì dừng lại đánh, xong thì đi tiếp tới (goalX, goalY) (xem AutoAcquireTarget trong game/Ai.cpp).
void OrderAttackMoveTo(GameState& g, Unit& u, float goalX, float goalY);

// Phục vụ hàng đợi trong ngân sách của MỘT tick. Gọi ở đầu mỗi tick (xem StepSimulation).
void ProcessPathRequests(GameState& g);
