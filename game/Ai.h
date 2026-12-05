#pragma once
#include "game/GameState.h"

// ===========================================================================
// "Bộ não" tự chọn mục tiêu. DÙNG CHUNG cho mọi Unit:
//   - Kẻ địch (Team::Enemy): do AI điều khiển, lúc nào cũng được tự chọn mục tiêu.
//   - Lính phe ta: chỉ tự vệ khi đang đứng yên, không phá lệnh đi của người chơi.
//   Tầm nhìn: kẻ địch chỉ tự phát hiện lính phe ta khi có ĐƯỜNG NHÌN tới nó (công trình, cây, đá che: xem Sight.h), như lính phe ta bị che trong sương mù. Đánh trả kẻ vừa
//   đánh mình và đi giúp đồng bọn bị đánh thì không cần đường nhìn (đã biết kẻ đó ở đâu).
//   Gọi đồng bọn: lính địch bị đánh thì mọi đồng bọn đang rảnh trong bán kính kCallForHelpRadius quanh nó đều quay sang đánh kẻ vừa đánh (CallForHelp).
//   Hai chế độ do người chơi đặt (Unit::combatMode):
//   - Hold: chỉ đánh kẻ đã nằm trong tầm đánh, không đuổi theo; mục tiêu bước ra khỏi tầm thì bỏ.
//   - AttackMove: vừa đi tới đích vừa tự chọn mục tiêu như lính đứng yên; xong mục tiêu thì đi tiếp (OrderAttackMoveTo),
//     tới đích (hoặc không đi tiếp được) thì về chế độ Normal.
// Kết quả luôn là gọi Unit::OrderAttack(..., automatic = true) / OrderMove: phần đuổi theo, đánh, animation... đã có sẵn trong Simulation.cpp, không viết lại cho từng phe.
// ===========================================================================
constexpr float kLeashFactor = 1.5f;      // đuổi theo mục tiêu tự chọn quá AggroRange * hệ số này thì bỏ cuộc
constexpr float kScanInterval = 0.2f;     // giây giữa hai lần quét tìm kẻ địch
constexpr float kHomeArriveDist = 40.0f;  // cách chỗ cũ dưới mức này thì coi như đã về tới
constexpr float kUnreachableMemory = 4.0f;// giây: đã biết không có đường lại gần một mục tiêu thì không tự chọn lại nó chừng này thời gian
constexpr float kCallForHelpRadius = 384.0f; // pixel (6 ô): đồng bọn cách lính địch bị đánh (tâm - tâm) không quá chừng này thì nghe tiếng gọi
constexpr float kCalledLeash = kCallForHelpRadius * kLeashFactor; // lính được gọi tới giúp chỉ bỏ cuộc khi mục tiêu chạy xa hơn chừng này (kLeashFactor * AggroRange lớn hơn thì dùng cái đó)

// Kẻ thù còn sống gần nhất trong bán kính `radius` (tính theo khoảng cách tâm), bỏ qua `ignore` nếu có. Lính phe ta không thấy kẻ đang khuất trong sương mù (game/Fog.h); lính địch không thấy kẻ bị công trình / cây / đá che (Sight.h). Con trỏ chỉ dùng tạm.
Unit* FindNearestFoe(GameState& g, const Unit& self, float radius, EntityId ignore = kNoEntity);

// Kẻ thù còn sống gần nhất (theo khoảng cách tâm) mà `self` đánh tới được mà KHÔNG phải di chuyển (Unit::InAttackRange, đo bằng hit box), bỏ qua `ignore` nếu có. Dành cho lính đang giữ vị trí. Cũng bỏ qua kẻ đang khuất như trên. Con trỏ chỉ dùng tạm.
Unit* FindFoeInReach(GameState& g, const Unit& self, EntityId ignore = kNoEntity);

// Lính địch `victim` vừa bị `attackerId` (lính phe khác, còn sống) đánh: mọi đồng bọn còn sống, không đang có mục tiêu hay giữ vị trí, biết đánh (AggroRange > 0), cách `victim` không quá
// kCallForHelpRadius và cách kẻ đó không quá kCalledLeash đều quay sang đánh kẻ đó (kể cả khi không nhìn thấy nó: được gọi chứ không tự thấy) và được đuổi xa hơn bình thường (Unit::calledToHelp);
// đánh xong thì tự về chỗ cũ như mọi lần. Đồng bọn đang có mục tiêu thì không bị đổi mục tiêu. Trả về số đồng bọn hưởng ứng.
// AutoAcquireTarget gọi hàm này một lần cho mỗi lần bị đánh (Entity::helpCallPending), kể cả khi đòn đó giết chết nạn nhân. Lính phe ta không gọi đồng bọn: trả về 0.
int CallForHelp(GameState& g, const Unit& victim, EntityId attackerId);

void AutoAcquireTarget(GameState& g, Unit& u, float dt);

// ---- Lính đánh xa lùi lại giữ khoảng cách ("thả diều") ----
constexpr float kKiteTriggerGap = 100.0f;   // kẻ địch áp sát tới khoảng hở (cạnh - cạnh hit box) dưới mức này thì lùi
constexpr float kKiteStep = 96.0f;         // mỗi lần lùi bao xa (pixel, 1,5 ô)
constexpr float kKiteMinCooldown = 0.3f;   // chỉ lùi khi còn ít nhất chừng này giây hồi chiêu (sắp bắn được thì đứng lại bắn)

// Gọi mỗi tick cho mỗi lính, TRƯỚC phần đuổi theo mục tiêu (game/Simulation.cpp). `target` là mục tiêu đang đánh (có thể nullptr).
// Lính đánh xa (Unit::IsRanged) đang có mục tiêu, không giữ vị trí, không theo lệnh đi, không đang giương cung (đã nhả tên thì
// bỏ phần thu đòn còn lại để lùi ngay: Unit::CancelAttackRecovery), vừa bắn xong (còn
// >= kKiteMinCooldown giây hồi chiêu) mà có kẻ địch còn sống áp sát (khoảng hở < kKiteTriggerGap) thì lùi thẳng ra xa kẻ đó
// kKiteStep pixel (thử lệch hướng tới ±70° nếu bị tường / mép bản đồ / công trình chặn), miễn chỗ mới vẫn bắn tới mục tiêu.
// Bước lùi là đường đi một mốc trong Unit::path với Unit::kiting = true: không xin đường, không bỏ mục tiêu, hồi chiêu xong
// mà mục tiêu còn trong tầm thì đứng lại bắn ngay. Bị dồn vào góc (không hướng nào lùi được) thì đứng bắn tại chỗ.
// Mục tiêu ra khỏi tầm trong lúc lùi thì thôi lùi để phần đuổi theo làm việc.
void UpdateKiting(GameState& g, Unit& u, const Unit* target);