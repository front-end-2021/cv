#pragma once
#include <cstdint>
#include "TileMap.h"

// Bộ sinh bản đồ ngẫu nhiên. Điều kiện bắt buộc: KHÔNG CÓ VÙNG NÀO BỊ CÔ LẬP, tức là hai ô đi được bất kỳ đều có đường đi tới nhau.
//
// "Đi được" ở đây là đúng thứ game dùng (TileMap::IsWalkableTile): không phải nước/đá, và không bị công trình / mỏ / cây chiếm.
// A* (PathGrid.h) chỉ cho bước chéo khi cả hai ô kề cạnh cũng đi được, nên hai ô tới được nhau trong game khi và chỉ khi chúng
// liên thông THEO 4 HƯỚNG. Điều kiện trên được hiểu theo đúng nghĩa đó, và được giữ cả sau khi đặt mỏ, cây, công trình lên bản đồ:
// bộ sinh không đặt vật nào làm đứt liên thông (nên hành lang 1 ô không bao giờ bị cây chặn mất).
//
// Cùng `seed` và cùng tham số luôn ra cùng một bản đồ (chỉ dùng số nguyên, không phụ thuộc máy hay trình biên dịch).

constexpr int kMinMapGenSide = 16;    // cạnh nhỏ nhất (ô): còn chỗ cho hai căn cứ cách nhau
constexpr int kMaxMapGenSide = 256;   // cạnh lớn nhất (ô)

struct MapGenParams {
    std::uint32_t seed = 1;
    int rows = 32;                    // kMinMapGenSide .. kMaxMapGenSide
    int cols = 48;

    // Tỉ lệ ô của cả bản đồ (0..1). Giá trị quá lớn bị cắt bớt để bản đồ luôn còn đủ đất: nước + đá tối đa 65%.
    float water = 0.14f;              // nước (tối đa 50%)
    float rock = 0.05f;               // đá (tối đa 30%)
    float desert = 0.18f;             // sa mạc (tối đa 60%)
    float dirt = 0.08f;               // các mảng đất (tối đa 40%); ven nước còn có thêm đất tự nhiên
    float forest = 0.07f;             // ô có cây lấy gỗ (tối đa 25%)

    int mines = 5;                    // số mỏ vàng (tối đa 16); bản đồ nhỏ có thể đặt được ít hơn
    int fruitTrees = 8;               // số cây lấy quả (tối đa 64)
    int startGold = 300;              // vàng ban đầu của phe ta
    int startFood = 200;              // thức ăn ban đầu của phe ta
    int startWood = 200;              // gỗ ban đầu của phe ta
};

// Thống kê của lần sinh gần nhất, để kiểm thử và ghi log.
struct MapGenStats {
    int regionsBeforeFix = 0;         // số vùng đi được rời nhau của địa hình thô, trước khi lấp / nối
    int islandsFilled = 0;            // vùng nhỏ bị lấp thành nước hoặc đá
    int bridgesCarved = 0;            // số lần bắc cầu / đục lối nối một vùng lớn vào vùng khác
    int bridgeTiles = 0;              // tổng số ô nước/đá đã đổi thành đất để làm cầu
    int mines = 0;
    int woodTrees = 0;
    int fruitTrees = 0;
};

// Tạo map vào `out`: địa hình (cỏ, đất, nước, đá, sa mạc), một Townhall + 4 thợ + 4 lính của phe ta ở một góc,
// vài kẻ địch ở góc đối diện, mỏ vàng, rừng cây gỗ và cây lấy quả. Hai căn cứ luôn nằm trên đất trống và tới được nhau.
// Dùng được thẳng với InitializeWorld. Trả về false (và để nguyên `out`) nếu cạnh bản đồ ngoài khoảng cho phép
// [kMinMapGenSide, kMaxMapGenSide]. Các tham số khác nằm ngoài khoảng thì được cắt về giới hạn.
// Giả định Townhall rộng 3x3 ô như Data/buildings.txt; đổi kích thước đó thì vẫn chơi được nhưng cần sinh lại và kiểm tra lại.
bool GenerateRandomMap(const MapGenParams& params, TileMap& out, MapGenStats* stats = nullptr);

// Số vùng đi được rời nhau (liên thông 4 hướng, tính cả ô bị công trình / mỏ / cây chiếm là vật cản). 0 nếu không có ô nào đi được.
int CountWalkableRegions(const TileMap& map);

// true nếu mọi ô đi được đều tới được nhau (không quá một vùng). Bản đồ không có ô đi được nào cũng coi là liên thông.
inline bool IsFullyConnected(const TileMap& map) { return CountWalkableRegions(map) <= 1; }
