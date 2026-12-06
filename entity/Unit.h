#pragma once
#include <cstdint>
#include <vector>
#include "../Common.h"
#include "../Path.h"
#include "Entity.h"
#include "Animation.h"
#include "UnitType.h"

// Việc thợ đang làm (xem game/Work.cpp). Lệnh của người chơi (đi, đánh) xóa việc này; lệnh đi do chính việc
// này phát ra (đi tới mỏ, kho, công trình) thì không.
enum class JobKind : std::uint8_t {
	None,    // rảnh
	Gather,  // đào mỏ rồi mang về kho, lặp mãi tới khi hết mỏ quanh đó
	Build    // đi tới công trình đang xây dở rồi xây
};

// Chế độ chiến đấu do người chơi đặt bằng các lệnh D (Hold) / A + click (xem game/Orders.h). Chỉ ảnh hưởng cách lính tự chọn
// mục tiêu và có đuổi theo hay không (xem AutoAcquireTarget trong game/Ai.cpp). Mọi lệnh đi hoặc đánh MỚI của người chơi,
// và lệnh Stop, đưa lính về Normal.
enum class CombatMode : std::uint8_t {
	Normal,      // mặc định: theo lệnh đi; đứng yên thì tự vệ trong tầm phát hiện (AggroRange)
	Hold,        // giữ vị trí: không bao giờ rời chỗ để đuổi theo ai, chỉ đánh kẻ lọt vào tầm đánh (Range)
	AttackMove   // đi tới attackMoveGoal; gặp kẻ địch trong tầm phát hiện thì dừng lại đánh, xong thì đi tiếp
};

struct WorkJob {
	JobKind kind = JobKind::None;
	EntityId target = kNoEntity;   // Gather: mỏ đang đào; Build: công trình đang xây
	EntityId depot = kNoEntity;    // Gather: kho đang đi tới để nộp hàng
	bool returning = false;        // Gather: đang mang hàng về kho (false: đang đi đào / đang đào)
	ResourceKind resource = ResourceKind::Gold; // Gather: loại tài nguyên đang đào (nhớ lại để mỏ/cây cạn rồi vẫn biết tìm tiếp đúng loại)
	bool moveIssued = false;       // đã ra lệnh đi tới chỗ làm việc mà chưa thấy tới nơi
	int failures = 0;              // số lần đi mà không tới được chỗ làm việc; đủ kJobMaxFailures thì bỏ việc
	bool blockedByUnits = false;   // chuyến đi vừa rồi bị DỪNG vì lính khác chắn chỗ làm việc quá lâu (chỗ đó đang có người): thử điểm khác, chưa tính là thất bại
	int softFailures = 0;          // số lần liên tiếp như vậy; đủ kJobMaxSoftFailures thì tính là một thất bại thật
	float retryTimer = 0.0f;       // giây phải chờ trước khi thử đi lại
};

// Một Unit dùng cho CẢ HAI PHE. Kẻ địch chính là Unit có team = Team::Enemy:
// dùng chung state machine, lệnh, di chuyển, đuổi theo, đánh, animation và cách vẽ.
// Điểm khác nhau là loại đơn vị (UnitType), màu vẽ và việc ai ra lệnh (người chơi hay AI: xem game/Ai.cpp).
class Unit : public Entity {
public:
	Path path;                   // Các điểm mốc còn phải đi (A* đã làm mượt); lấy mốc ở đầu ra là O(1)

	// ---- Lệnh đi (khác với đuổi theo mục tiêu: xem attackTargetId) ----
	bool hasMoveGoal = false;    // true từ lúc nhận lệnh đi tới lúc tới nơi / bỏ cuộc / bị đổi lệnh
	Waypoint moveGoal{ 0.0f, 0.0f }; // đích CUỐI CÙNG của lệnh đi; dùng để tính lại đường khi bị chặn

	// ---- Yêu cầu tìm đường đang chờ (xem game/PathService.h) ----
	bool pathPending = false;    // đã xếp yêu cầu, chưa có kết quả
	std::uint32_t pathTicket = 0;// số hiệu yêu cầu còn hiệu lực; kết quả mang số khác là của lệnh cũ và bị bỏ

	// ---- Mục tiêu đã biết là không với tới (xem game/PathService.cpp, game/Ai.cpp) ----
	EntityId unreachableTargetId = kNoEntity; // bộ tự chọn mục tiêu bỏ qua kẻ này, tránh xin đường vô ích liên tục
	float unreachableTimer = 0.0f;            // giây còn lại của khoảng "bỏ qua" đó

	// ---- Được đồng bọn gọi tới giúp (xem game/Ai.h, CallForHelp) ----
	// ---- Lùi lại giữ khoảng cách (chỉ lính đánh xa; xem UpdateKiting trong game/Ai.h) ----
	bool kiting = false;         // `path` hiện tại là bước lùi tránh kẻ địch áp sát, không phải đường đuổi theo mục tiêu

	bool calledToHelp = false;   // đang đuổi theo mục tiêu do được gọi tới giúp: được phép chạy xa hơn bình thường (kCalledLeash). ClearTarget() xóa cờ này

	// ---- Phát hiện kẹt (xem game/Movement.cpp) ----
	float stuckTimer = 0.0f;     // thời gian đã trôi trong cửa sổ theo dõi hiện tại
	float stuckRefX = 0.0f;      // vị trí đầu cửa sổ: so với chỗ đang đứng để biết lính có nhích được không
	float stuckRefY = 0.0f;
	int hardStuckWindows = 0;    // số cửa sổ liên tiếp gần như không nhích
	int poorWindows = 0;         // số cửa sổ liên tiếp tiến độ kém (nhích dưới 30% quãng đường đáng lẽ đi)
	int unstickCount = 0;        // số lần đã tính lại đường vì kẹt mà vẫn chưa thoát
	int blockedTicks = 0;        // số tick liên tiếp bị TƯỜNG chặn không bước được

	// ---- Chạm lính khác (xem game/Movement.cpp): lính KHÔNG đẩy nhau; hit box chạm hit box thì bước đi bị chặn và lính tìm đường vòng ----
	int unitBlockTicks = 0;      // số tick liên tiếp bị LÍNH KHÁC chặn (gần như không nhích nổi)
	float unitBlockTime = 0.0f;  // giây liên tiếp bị lính khác chặn; quá lâu mà không có đường vòng thì tạm xuyên qua (ghostTimer)
	EntityId bumpId = kNoEntity; // lính vừa chặn đường: đường vòng luôn tránh nó (kể cả khi nó đang đi) và lách về bên phải
	EntityId bumpHistory[4] = { kNoEntity, kNoEntity, kNoEntity, kNoEntity }; // vài lính chặn đường gần đây (cả cái vừa rồi): đường vòng luôn tránh tất cả, kẻo tránh cái này lại đâm cái kia rồi quay lại mãi
	int bumpHistoryNext = 0;
	void ClearBumpMemory() { for (EntityId& id : bumpHistory) id = kNoEntity; bumpHistoryNext = 0; bumpId = kNoEntity; avoidCount = 0; }
	void RememberBump(EntityId id) {
		for (EntityId h : bumpHistory) if (h == id) return;
		bumpHistory[bumpHistoryNext] = id;
		bumpHistoryNext = (bumpHistoryNext + 1) % 4;
	}
	int avoidCount = 0;          // số lần đã tìm đường vòng mà vẫn chưa thoát
	float avoidTimer = 0.0f;     // > 0: mọi yêu cầu tìm đường của lính này (kể cả đuổi theo) tránh lính đứng yên gần đó
	float avoidCooldown = 0.0f;  // giãn cách giữa hai lần tìm đường vòng
	float avoidEpisode = 0.0f;   // giây liên tục lính này còn "đang tránh lính khác" (avoidTimer > 0) mà chưa thoát: quá lâu (cứ lách rồi lại chạm) thì xử lý như bị chặn quá lâu
	float ghostTimer = 0.0f;     // > 0: tạm xuyên qua lính khác (lối hẹp không có đường vòng)
	float squeezeTimer = 0.0f;   // > 0: không có đường vòng nên được LÁCH qua lính chắn đường (trượt quanh hit box của nó về bên phải), vẫn không đẩy ai

	int typeId = -1;             // chỉ số trong UnitTypeTable (-1 = chưa gán)
	// ---- Thú hoang (game/Wildlife.h); chép từ UnitType ----
	int foodYield = 0;            // > 0: chết thì để lại xác chứa chừng này thức ăn
	float foodDecay = 0.0f;       // thức ăn của xác mất đi mỗi giây
	Temper temper = Temper::Normal;
	bool hasBodyColor = false;    // màu thân riêng của loại (thay cho màu phe khi vẽ)
	Uint8 bodyR = 0, bodyG = 0, bodyB = 0;
	bool carcassSpawned = false;  // đã để lại xác (mỗi con chỉ một lần)
	EntityId killerId = kNoEntity;// kẻ ra đòn kết liễu (ApplyHit ghi); thợ giết thú thì tự đi lấy thịt
	bool killedByMilitary = false; // kẻ kết liễu là QUÂN (không phải thợ, không phải thú): thú chết kiểu này thì xác thối luôn, không để lại thức ăn

	float projectileSpeed = 0.0f; // > 0: đánh XA, khung trúng đòn bắn đạn bay với tốc độ này (pixel/giây; xem game/Projectile.h). 0: đánh gần

	// ---- Thợ (xem game/Work.h). Chỉ đơn vị có BuildSpeed > 0 mới làm việc được ----
	WorkJob job;                 // việc đang làm
	int carrying = 0;            // tài nguyên đang mang
	ResourceKind carryKind = ResourceKind::Gold; // loại tài nguyên đang mang (một chuyến chỉ mang một loại; chỉ có nghĩa khi carrying > 0)
	int carryCapacity = 10;      // mang tối đa bao nhiêu mỗi chuyến
	float gatherAccum = 0.0f;    // phần lẻ tài nguyên đã đào được nhưng chưa đủ 1 đơn vị

	// ---- State machine Idle / Walk / Attack / Dead ----
	UnitState state = UnitState::Idle;
	Facing facing = Facing::Down;
	Animator anim;
	ClipSet clips;               // clip của loại đơn vị này (ApplyType chép từ UnitType; chưa gán loại thì là mặc định)

	// ---- Lệnh tấn công (tham chiếu bằng ID, không dùng con trỏ) ----
	EntityId attackTargetId = kNoEntity; // kNoEntity = không có lệnh
	bool autoTarget = false;     // true: do AI / tự vệ chọn (có thể bỏ cuộc); false: người chơi ra lệnh
	float cooldownLeft = 0.0f;   // Thời gian còn lại trước khi được đánh tiếp
	float repathTimer = 0.0f;    // Giãn cách giữa hai lần tính lại đường khi đuổi mục tiêu
	float chaseGoalX = 0.0f;     // Vị trí mục tiêu lúc tính đường gần nhất (để biết nó có chạy đi không)
	float chaseGoalY = 0.0f;
	bool hitDone = false;        // Đòn đánh hiện tại đã gây sát thương chưa

	// ---- Chế độ chiến đấu (xem CombatMode; logic ở game/Ai.cpp) ----
	CombatMode combatMode = CombatMode::Normal;
	Waypoint attackMoveGoal{ 0.0f, 0.0f }; // AttackMove: đích cuối của lệnh; vẫn nhớ khi đang bận đánh giữa đường
	bool attackMoveEngaged = false;        // AttackMove: đang đuổi/đánh một mục tiêu tự chọn; xong thì đi tiếp tới attackMoveGoal

	// ---- Dành cho AI ----
	float scanTimer = 0.0f;      // Giãn cách giữa hai lần quét tìm kẻ địch
	bool hasHome = false;        // Có chỗ để quay về khi hết việc không
	Waypoint home{ 0.0f, 0.0f };

	Unit(float x, float y, float sz);

	// Nạp chỉ số của một loại đơn vị (HP đầy).
	void ApplyType(const UnitType& type, int typeIndex);

	// Lệnh. Luôn đi qua các hàm này để trạng thái và lệnh không bị lệch nhau.
	void OrderMove(std::vector<Waypoint> newPath);             // đi theo đường ĐÃ CÓ; hủy lệnh tấn công
	void StartMoveOrder(float goalX, float goalY);             // đi tới nơi, đường chưa có: dùng OrderMoveTo (game/PathService.h)
	void OrderAttack(EntityId target, bool automatic = false); // đuổi theo rồi đánh mục tiêu
	void ClearTarget();                                        // bỏ lệnh tấn công / lệnh đi và dừng lại
	// Stop (phím S): bỏ mọi lệnh đi / đánh / việc đang làm, về chế độ Normal và đứng lại; cắt ngang cả đòn đang ra.
	void OrderStop();
	// Hold position (phím D): như Stop nhưng vào chế độ Hold. Mục tiêu đang đánh (nếu có) được giữ lại tới khi nó ra
	// khỏi tầm đánh (AutoAcquireTarget sẽ bỏ nó, không đuổi theo).
	void OrderHold();
	// Vào chế độ AttackMove với đích (goalX, goalY). KHÔNG tự ra lệnh đi: gọi SAU OrderMoveTo / OrderMove
	// (xem OrderAttackMoveTo trong game/PathService.h).
	void EnterAttackMove(float goalX, float goalY);
	bool IsHolding() const { return combatMode == CombatMode::Hold; }
	bool IsAttackMoving() const { return combatMode == CombatMode::AttackMove; }
	// Về chế độ Normal (bỏ luôn việc "đang đánh giữa đường" của AttackMove).
	void ResetCombatMode() { combatMode = CombatMode::Normal; attackMoveEngaged = false; }
	// Bỏ yêu cầu tìm đường đang chờ (nếu có): kết quả của nó, khi tới, sẽ bị bỏ qua.
	void CancelPathRequest() { pathPending = false; ++pathTicket; }
	// Bắt đầu theo dõi tiến độ đi từ chỗ đang đứng (gọi mỗi khi có đường đi mới).
	void ResetProgressMonitor() { stuckTimer = 0.0f; stuckRefX = x; stuckRefY = y; hardStuckWindows = 0; poorWindows = 0; blockedTicks = 0; unitBlockTicks = 0; }
	bool HasTarget() const { return attackTargetId != kNoEntity; }
	bool IsWorker() const { return BuildSpeed > 0; }
	bool IsRanged() const { return projectileSpeed > 0.0f; }
	bool IsAnimal() const { return team == Team::Neutral; }
	// Thú hiền (Flee / Defend): không ai TỰ chọn đánh nó; chỉ đánh khi được người chơi ra lệnh (hoặc khi nó đánh mình trước).
	bool IsPassiveAnimal() const { return IsAnimal() && temper != Temper::Normal; }
	void CancelJob() { job = WorkJob{}; gatherAccum = 0.0f; }

	// Đã ra đòn xong (qua khung trúng đòn) mà animation đánh còn chạy nốt: bỏ phần thu đòn, về Idle để đi được ngay.
	// Không làm gì nếu chưa tới khung trúng đòn. Dùng cho lính đánh xa lùi lại sau khi nhả tên (game/Ai.h, UpdateKiting).
	void CancelAttackRecovery() { if (state == UnitState::Attack && hitDone) EnterState(UnitState::Idle); }

	bool InAttackRange(const Entity& t) const;
	// Đã chết và animation chết đã xong: không cần vẽ / xét nữa.
	bool IsGone() const;

	// Gọi mỗi tick SAU khi đã di chuyển. `target` là mục tiêu đã tra từ attackTargetId (nullptr nếu không có).
	// Quyết định chuyển trạng thái, cập nhật animation. Trả về true đúng 1 lần mỗi đòn đánh, tại khung trúng đòn.
	bool UpdateState(float dt, const Entity* target, bool targetInRange);

	// alpha: hệ số nội suy giữa tick trước và tick hiện tại. attackTarget chỉ dùng để vẽ đường nhắm khi debug.
	void Render(SDL_Renderer* r, float camX, float camY, float alpha, bool debug, const Entity* attackTarget) const;

private:
	void EnterState(UnitState s);
};