#pragma once
#include "game/GameState.h"

// Di chuyển một Unit dọc theo u.path trong MỘT tick (không di chuyển khi đang ra đòn).
//  - Mỗi bước kiểm tra tường: bị chặn thì trượt dọc tường theo từng trục.
//  - Bị tường chặn liên tiếp, hoặc đứng yên quá lâu dù còn đường đi -> tính lại đường tới đích của
//    lệnh đi (PathPurpose::Unstick). Thử vài lần vẫn kẹt thì bỏ lệnh; kẹt gần đích thì coi như đã tới.
//  - Tới hết đường đi thì xóa lệnh đi (u.hasMoveGoal = false).
void MoveUnitAlongPath(GameState& g, Unit& u, float dt);

// Lính KHÔNG đẩy nhau (không còn bước "tách va chạm" sau khi di chuyển). Thay vào đó mỗi bước đi của MoveUnitAlongPath tự giữ cho hit box của lính
// không chồng lên hit box của lính khác (nhỏ hơn ô vẽ, neo sát chân: Entity::GetHitBox):
//  - Bước đi sắp làm hai hit box chồng nhau thì bị cắt lại đúng chỗ chúng chạm nhau; lính đã chạm sát vẫn được đi ra xa hoặc đi ngang.
//  - Bị lính khác chặn (gần như không nhích nổi) vài tick liên tiếp thì lính xin đường MỚI tránh lính chặn đường và mọi lính đứng yên gần đó
//    (PathRequest::avoidUnits, Pathfinder::Find với obstacles), đường vòng lách về bên phải. Sát đích rồi, hoặc đích đã có lính đứng yên: coi như đã tới.
//  - Không có đường vòng (lối hẹp, hai đoàn đối đầu) thì chờ kGhostAfter giây rồi tạm xuyên qua lính khác kGhostTime giây: không bao giờ kẹt cứng.
// Lính không đi (đứng yên, đang đánh, giữ vị trí) không bao giờ bị ai đẩy đi chỗ khác; chỉ tường và công trình dùng ô vẽ để chặn.
