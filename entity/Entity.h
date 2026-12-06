#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "../Common.h"
#include "Team.h"

// Hình chữ nhật trong thế giới (pixel). Cạnh trái và trên thuộc hình, cạnh phải và dưới thì không (giống Footprint).
struct HitBox {
	float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
	float CenterX() const { return (left + right) * 0.5f; }
	float CenterY() const { return (top + bottom) * 0.5f; }
};

// Mọi thứ có thể xuất hiện và được chọn trong thế giới (hiện chỉ có Unit; sau này thêm công trình, mỏ...).
class Entity
{
public:
	EntityId id = kNoEntity; // do GameState cấp khi thêm vào thế giới
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	// Vị trí ở tick logic TRƯỚC. Khi vẽ nội suy giữa (prev -> hiện tại) để chuyển động mượt dù logic chỉ chạy 30 lần/giây.
	float prevX = 0.0f;
	float prevY = 0.0f;
	float squareSize;        // cạnh Ô VẼ (pixel): vẽ, chọn bằng chuột, va chạm với tường
	float hitSize;           // cạnh HIT BOX (pixel): tương tác với vật thể khác; nhỏ hơn ô vẽ, neo sát chân (xem GetHitBox)
	bool selected = false;
	Team team = Team::Player;

	Entity(float x, float y, float size);
	Entity(const Entity&) = default;
	Entity& operator=(const Entity&) = default;
	Entity(Entity&&) = default;
	Entity& operator=(Entity&&) = default;
	virtual ~Entity() = default; // Hàm hủy ảo bắt buộc khi dùng kế thừa

	// ---- Hit box: hình vuông cạnh hitSize, neo SÁT CHÂN ô vẽ ----
	// (x, y) là tâm ô vẽ; cạnh dưới hit box trùng cạnh dưới ô vẽ và hit box căn giữa theo chiều ngang, nên tâm hit box
	// nằm thấp hơn tâm ô vẽ (squareSize - hitSize) / 2. Mọi phép đo "gần nhau" giữa các vật thể (tầm đánh, tầm với của thợ,
	// đạn trúng, lính cản nhau) dùng hit box; ô vẽ chỉ còn để vẽ, chọn bằng chuột và va chạm với tường / công trình.
	float HitCenterX() const { return x; }
	float HitCenterY() const { return y + (squareSize - hitSize) * 0.5f; }
	HitBox GetHitBox() const {
		const float cy = HitCenterY(), h = hitSize * 0.5f;
		return { x - h, cy - h, x + h, cy + h };
	}
	// Khoảng cách giữa hai tâm hit box.
	float HitDistanceTo(const Entity& other) const { return std::hypot(other.HitCenterX() - HitCenterX(), other.HitCenterY() - HitCenterY()); }
	// Khoảng hở giữa hai hit box (cạnh - cạnh); mỗi hit box được xem như vòng tròn bán kính nửa cạnh, cùng quy ước với lính cản nhau
	// (game/Movement.cpp). <= 0 nghĩa là chạm / chồng nhau. Dùng cho tầm đánh: gap <= Range.
	float HitGapTo(const Entity& other) const { return HitDistanceTo(other) - (hitSize + other.hitSize) * 0.5f; }
	// Khoảng hở giữa hit box và một hình chữ nhật (công trình / mỏ / cây: xem Footprint); 0 nếu chạm hoặc chồng nhau.
	float HitGapToRect(float left, float top, float right, float bottom) const {
		const HitBox b = GetHitBox();
		const float dx = std::max({ left - b.right, 0.0f, b.left - right });
		const float dy = std::max({ top - b.bottom, 0.0f, b.top - bottom });
		return std::sqrt(dx * dx + dy * dy);
	}

	// Vị trí dùng để vẽ, alpha thuộc [0, 1] (0 = tick trước, 1 = tick hiện tại).
	float RenderX(float alpha) const { return prevX + (x - prevX) * alpha; }
	float RenderY(float alpha) const { return prevY + (y - prevY) * alpha; }
	// Ghi nhớ vị trí hiện tại làm "tick trước" (gọi ở đầu mỗi tick, hoặc sau khi dịch chuyển tức thời).
	void SnapPrevToCurrent() { prevX = x; prevY = y; }

	void RenderSelectionOutline(SDL_Renderer* r, const SDL_FRect& rect) const;
	// Thanh máu phía trên đầu; chỉ hiện khi đã bị thương hoặc đang được chọn.
	void RenderHealthBar(SDL_Renderer* r, const SDL_FRect& rect) const;

	// ---- Chỉ số (Unit::ApplyType nạp lại theo loại đơn vị) ----
	float MoveSpeed = 300.0f; // pixel/giây
	float Vision = 320.0f;    // Phạm vi nhìn (pixel), dành cho sương mù chiến trường
	float Detection = 0.0f;   // Phát hiện tàng hình (pixel)
	float AggroRange = 192.0f;// Bán kính tự động tìm kẻ địch khi đứng yên (pixel)

	int Cost = 0;             // Chi phí (vàng): đơn vị trả khi đưa vào hàng đợi sản xuất, công trình trả khi đặt móng (game/Economy.h)
	int Supply = 1;           // Số slot quân đội mà đơn vị chiếm giữ; tổng không được vượt tổng slot các công trình cấp (game/Economy.h)
	int BuildSpeed = 0;       // Tốc độ làm việc theo %, 100 = bình thường: tốc độ đào mỏ và xây công trình của thợ. 0 = không làm việc được

	int HpValue = 100;
	int HpMax = 100;
	int Armor = 1;
	int Shield = 0;

	int Damage = 10;          // Sát thương mỗi đòn
	float Cooldown = 1.0f;    // Thời gian giữa hai đòn đánh (giây)
	float Range = 20.0f;      // Tầm đánh = khoảng hở tối đa giữa hai cạnh hit box (pixel)

	float hurtTimer = 0.0f;   // > 0: vừa bị đánh, dùng để nháy sáng

	// Kẻ vừa đánh mình, dùng để đánh trả. Tự hết hạn sau kGrudgeTime giây để không giữ mãi mối thù với kẻ ở rất xa.
	EntityId lastAttackerId = kNoEntity;
	float grudgeTimer = 0.0f;
	static constexpr float kGrudgeTime = 4.0f;
	// true từ lúc bị đánh tới khi bộ não AI (game/Ai.cpp) xử lý xong: lính địch bị đánh dùng nó để gọi đồng bọn đang rảnh tới giúp (CallForHelp). Lính phe ta không dùng.
	bool helpCallPending = false;

	bool IsAlive() const { return HpValue > 0; }
	// Khiên đỡ trước; phần còn lại trừ giáp (tối thiểu 1) rồi mới trừ máu.
	void TakeDamage(int amount, EntityId attacker = kNoEntity);
	// Khoảng cách giữa hai tâm.
	float DistanceTo(const Entity& other) const;
};
