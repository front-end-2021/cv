#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>
#include "../Common.h"
#include "Team.h"
#include "Animation.h"

// Tính khí của đơn vị khi bị đánh / gặp kẻ địch (khóa `temper` trong Data/units.txt). Lính thường để Normal.
enum class Temper : std::uint8_t {
    Normal,  // như lính: tự đánh kẻ địch trong AggroRange (> 0), bị đánh thì đánh trả
    Flee,    // không bao giờ đánh: bị đánh thì bỏ chạy ra xa kẻ đánh (thú hiền: Deer)
    Defend   // không tự gây sự (dù AggroRange = 0) nhưng bị đánh thì đánh trả và đuổi xa (kDefendLeash): Elephant
};

// Chỉ số của một LOẠI đơn vị. Đọc từ Data/units.txt, không nằm trong code.
struct UnitType {
    std::string name;
    int   hpMax = 100;
    int   armor = 1;
    int   shield = 0;
    int   damage = 10;
    float cooldown = 1.0f;     // giây giữa hai đòn
    float range = 20.0f;       // khoảng hở tối đa giữa hai cạnh hit box khi đánh (pixel)
    float moveSpeed = 300.0f;  // pixel/giây
    float aggroRange = 192.0f; // bán kính tự động phát hiện kẻ địch khi đứng yên (pixel)
    float vision = 320.0f;     // tầm nhìn (pixel)
    float hitSize = kHitBoxSize; // cạnh hit box (pixel): hình vuông NHỎ HƠN ô vẽ, neo sát chân, dùng cho mọi tương tác giữa các vật thể (xem Common.h, Entity::GetHitBox)
    // Tốc độ bay của đạn (pixel/giây). 0 = đánh GẦN: sát thương vào ngay ở khung trúng đòn.
    // > 0 = đánh XA: khung trúng đòn bắn ra một viên đạn đuổi theo mục tiêu, sát thương khi đạn tới nơi (game/Projectile.h).
    float projectileSpeed = 0.0f;

    // ---- Kinh tế (bước 4) ----
    int   cost = 0;            // vàng phải trả khi đưa vào hàng đợi sản xuất
    int   woodCost = 0;        // gỗ phải trả khi đưa vào hàng đợi sản xuất (khóa `woodcost`)
    int   foodCost = 0;        // thức ăn phải trả khi đưa vào hàng đợi sản xuất (khóa `foodcost`; khác khóa `food` = thức ăn trong xác)
    int   supply = 1;          // số slot quân chiếm giữ (xem game/Economy.h)
    float trainTime = 10.0f;   // giây để công trình huấn luyện xong một đơn vị loại này
    int   buildSpeed = 0;      // tốc độ làm việc theo %, 100 = bình thường. > 0 nghĩa là đây là THỢ (đào được, xây được); 0 = không làm việc
    int   carry = 10;          // lượng tài nguyên mang được mỗi chuyến (chỉ thợ dùng)

    // ---- Thú hoang (game/Wildlife.h) ----
    int   food = 0;            // > 0: chết thì để lại xác chứa chừng này thức ăn cho thợ lấy
    float foodDecay = 0.0f;    // thức ăn trong xác mất đi mỗi giây (thịt thối dần), dù có ai lấy hay không
    Temper temper = Temper::Normal;
    bool  hasColor = false;    // có ghi `color`: màu thân riêng (thú hoang); không ghi thì vẽ theo màu phe
    std::uint8_t colorR = 0, colorG = 0, colorB = 0;

    // ---- Animation ----
    ClipSet clips;             // số khung, fps, khung trúng đòn của từng trạng thái (mặc định: xem ClipSet trong Animation.h)
};

// Loại đơn vị mặc định khi file map không ghi rõ (@spawn / @enemy không có tên loại).
inline const char* DefaultTypeName(Team t) {
    return t == Team::Enemy ? "Grunt" : "Soldier";
}

// Bảng các loại đơn vị.
//
// Định dạng file (xem Data/units.txt):
//   # ghi chú
//   [TênLoại]            <- mở một loại mới (không chứa khoảng trắng, không trùng nhau)
//   hp = 100             <- khóa = giá trị; các khóa: hp armor shield damage cooldown range speed aggro vision hitbox
//                           cost woodcost foodcost supply traintime buildspeed carry projectile food decay temper color
//   walk.fps = 12        <- clip animation: <idle|walk|attack|dead>.frames (số nguyên 1..kMaxClipFrames) và
//                           <idle|walk|attack|dead>.fps (số > 0 và <= kMaxClipFps); riêng đòn đánh có thêm
//                           attack.hit = khung gây sát thương (từ 0, phải < attack.frames)
//   ...
// Khóa nào không ghi thì lấy giá trị mặc định trong struct UnitType.
class UnitTypeTable {
public:
    // Đọc từ file / luồng. Thất bại thì bảng cũ giữ nguyên và `error` (nếu có) cho biết lý do kèm số dòng.
    bool LoadFromFile(const std::string& path, std::string* error = nullptr);
    bool LoadFromStream(std::istream& in, std::string* error = nullptr);
    // Bảng dự phòng khi không có file (khớp với Data/units.txt mặc định).
    void LoadBuiltInDefaults();

    bool Empty() const { return types_.empty(); }
    int Count() const { return static_cast<int>(types_.size()); }
    const UnitType& Get(int index) const { return types_[static_cast<size_t>(index)]; }
    const std::vector<UnitType>& All() const { return types_; }
    // Chỉ số của loại tên `name`, -1 nếu không có.
    int IndexOf(const std::string& name) const;
    // Loại mặc định của phe (theo DefaultTypeName); nếu thiếu thì loại đầu tiên; -1 nếu bảng rỗng.
    int DefaultIndexFor(Team team) const;

private:
    std::vector<UnitType> types_;
};
