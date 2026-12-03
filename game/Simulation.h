#pragma once
#include "game/GameState.h"

// Chạy MỘT tick mô phỏng (dt luôn là kTickDt khi gọi từ UpdateGameFrame):
// ghi nhớ vị trí cũ để nội suy -> phục vụ hàng đợi tìm đường -> mỗi Unit (cả hai phe) tự chọn mục tiêu, làm việc
// (thợ), thi hành lệnh, di chuyển, chạy state machine (đòn trúng phe ta thì ghi cảnh báo bị tấn công: game/Alerts.h; lính đánh xa thì bắn đạn)
// -> đạn bay, trúng thì gây sát thương (game/Projectile.h) -> tách va chạm -> kẹp biên
// -> hàng đợi sản xuất, dọn mỏ cạn -> xóa xác -> tính lại sương mù (game/Fog.h) và già cảnh báo -> xét thắng/thua.
void StepSimulation(GameState& g, float dt);