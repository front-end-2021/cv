# Mini RTS

Game chiến thuật thời gian thực (RTS) cỡ nhỏ viết bằng **C++17** và **SDL3**. Bạn chỉ huy thợ và lính trên bản đồ ô vuông: khai thác vàng, chặt gỗ, hái quả, xây nhà, huấn luyện quân và tiêu diệt kẻ địch.

Phần logic game được tách khỏi SDL nên kiểm thử tự động được mà không cần mở cửa sổ (xem [Kiểm thử](#kiểm-thử)).

## Mục lục

- [Tính năng](#tính-năng)
- [Build và chạy](#build-và-chạy)
- [Điều khiển](#điều-khiển)
- [Luật chơi](#luật-chơi)
- [Bản đồ](#bản-đồ)
- [Bản đồ ngẫu nhiên](#bản-đồ-ngẫu-nhiên)
- [Dữ liệu đơn vị và công trình](#dữ-liệu-đơn-vị-và-công-trình)
- [Kiểm thử](#kiểm-thử)
- [Cấu trúc thư mục](#cấu-trúc-thư-mục)
- [Kiến trúc](#kiến-trúc)
- [Giới hạn hiện tại](#giới-hạn-hiện-tại)

## Tính năng

- **Bản đồ ô vuông** có năm loại địa hình: cỏ, đất, nước, đá, sa mạc. Bản đồ đọc từ file `.txt` hoặc sinh ngẫu nhiên.
- **Tìm đường**: A* trên lưới có tính kích thước thật của lính, FlowField cho cả nhóm đi chung, xếp đội hình tối ưu quãng đường.
- **Chiến đấu**: tấn công, Attack-move, Stop, Hold position. Lính phá được công trình địch.
- **Phe địch do AI điều khiển**: xây căn cứ, lên đời và kéo quân đi đánh theo kịch bản của từng nước (có sẵn 8 nước).
- **Chọn quân trước khi vào ván**: chọn 1 trong 8 nước, tối đa 4 đồng minh và 1-4 phe địch, đều do AI điều khiển.
- **Kinh tế**: bốn loại tài nguyên (vàng và đá từ mỏ, gỗ từ cây, thức ăn từ cây quả và thú săn), thợ khai thác rồi nộp về kho, giới hạn số quân (supply).
- **Xây dựng và sản xuất**: đặt móng, thợ xây dần, hàng đợi huấn luyện.
- **Giao diện**: thanh tài nguyên, bảng thông tin và thẻ lệnh, minimap, nhóm điều khiển 1-9, chọn cùng loại bằng bấm đúp.
- **Sương mù chiến trường** (chỉ ảnh hưởng phe bạn) và **cảnh báo bị tấn công**.
- **Chỉ số đơn vị và công trình** sửa được trong `Data/*.txt`, không cần biên dịch lại.

## Build và chạy

### Yêu cầu

- CMake 3.16 trở lên và trình biên dịch hỗ trợ C++17.
- Git và kết nối internet ở lần cấu hình đầu tiên: CMake tự tải **SDL3** (`release-3.2.0`) và **GoogleTest** (`v1.18.0`) bằng `FetchContent`. SDL3 được build tĩnh nên không cần copy `SDL3.dll`.
- Các cờ biên dịch riêng cho MSVC (`/utf-8 /W4`) đã có sẵn trong `CMakeLists.txt`.

### Lệnh build

```bash
cmake -S . -B build
cmake --build build --config Release
```

Tắt phần kiểm thử (không tải GoogleTest, build nhanh hơn):

```bash
cmake -S . -B build -DMINIRTS_BUILD_TESTS=OFF
```

### Chạy game

Chạy file thực thi `MiniRTS` (`MiniRTS.exe` trên Windows). Cửa sổ console đi kèm để xem log của SDL.

Game tìm hai thư mục `Maps/` và `Data/` **ngay cạnh file thực thi**. CMake chép chúng vào thư mục build khi cấu hình:

- Với generator một cấu hình (Ninja, Makefiles), file thực thi nằm ngay trong thư mục build nên chạy được luôn.
- Với generator nhiều cấu hình (ví dụ Visual Studio), file thực thi nằm trong `build/Debug/` hoặc `build/Release/`. Nếu menu báo không thấy map, hãy chép `Maps/` và `Data/` vào cạnh file `.exe`.
- Sau khi thêm hoặc sửa file trong `Maps/`, `Data/` của mã nguồn, chạy lại bước cấu hình CMake để chép lại. Hoặc sửa thẳng các file đã chép cạnh file thực thi.

Thiếu `Data/units.txt` hoặc `Data/buildings.txt` (hoặc file bị lỗi) thì game dùng bảng chỉ số dự phòng và báo trên menu.

## Điều khiển

### Menu chọn map

| Thao tác | Tác dụng |
| --- | --- |
| `↑` / `↓` | Chọn map trước / sau |
| `Enter` hoặc bấm nút NEXT | Sang màn hình chọn quân |
| Nút SETTINGS | Chọn kích thước và kiểu địa hình cho map ngẫu nhiên |
| Bấm một dòng | Chọn map đó |
| `R` | Quét lại thư mục `Maps/` |
| `Esc` | Thoát game |

Mục **Random map (new every time)** nằm cuối danh sách: mỗi lần vào ván sinh một bản đồ ngẫu nhiên mới (xem [Bản đồ ngẫu nhiên](#bản-đồ-ngẫu-nhiên)).

### Màn hình chọn quân

| Thao tác | Tác dụng |
| --- | --- |
| `1`-`8` hoặc bấm nút | Chọn nước của bạn |
| `Shift` + `1`-`8` hoặc bấm nút | Thêm / bớt đồng minh (tối đa 4, không trùng nước của bạn) |
| `E` hoặc bấm nút | Chọn 1-4 phe địch |
| Trỏ chuột vào một nước | Xem điểm mạnh của nước đó |
| `Enter` hoặc nút START GAME | Vào ván |
| `Esc` hoặc nút BACK | Về menu chọn map |

### Trong ván

**Camera**

| Thao tác | Tác dụng |
| --- | --- |
| Phím mũi tên | Cuộn camera |
| Đưa chuột sát mép cửa sổ | Cuộn camera (chuột bị khoá trong cửa sổ khi chơi) |
| `Tab` | Đang bị đánh (cảnh báo chưa tắt, lính bị đánh còn sống): đưa camera tới chỗ bị đánh. Không bị đánh mà đang chọn công trình: chọn công trình cùng loại kế tiếp theo id giảm dần, tới id nhỏ nhất thì vòng về id lớn nhất. Còn lại: đưa camera tới chỗ bị đánh gần nhất |
| Bấm / kéo trên minimap | Đưa camera tới điểm đó |

**Chuột**

| Thao tác | Tác dụng |
| --- | --- |
| Chuột trái, kéo khung | Chọn lính (giữ `Shift` để cộng thêm) |
| Chuột trái, bấm đúp lên lính / công trình | Chọn mọi thứ cùng loại đang hiện trên màn hình |
| Chuột phải | Lệnh thông minh theo thứ dưới con trỏ: đi, tấn công, đào / chặt / hái, xây, nộp hàng |
| Chuột phải trên minimap | Ra lệnh tới điểm tương ứng của bản đồ |

**Bàn phím**

| Phím | Tác dụng |
| --- | --- |
| `B` | Vào chế độ đặt nhà (cần đang chọn ít nhất một thợ) |
| `N` / `E` / `B` / `A` / `S` / `G` / `L` / `C` / `D` khi đang đặt nhà | Chọn Townhall / House / Barracks / Archery / Storage Pit / Granary / Stable / Government Center / Dock. Nhà của đời sau không hiện trong danh sách và phím của nó không có tác dụng cho tới khi lên đời |
| `U` khi chọn Townhall | Lên đời tiếp theo (huỷ bằng `Backspace`, hoàn đủ) |
| Chuột trái khi đặt nhà | Đặt móng tại bóng mờ (xanh: đặt được, đỏ: không) |
| `S` | Stop: bỏ mọi lệnh và đứng lại |
| `H` | Hold position: giữ vị trí, chỉ đánh kẻ trong tầm |
| `A` rồi bấm chuột trái | Attack-move: đi tới điểm đó và đánh mọi kẻ địch gặp trên đường |
| `1`-`9` | Công trình đang chọn huấn luyện được: huấn luyện đơn vị thứ n. Không thì gọi nhóm điều khiển n |
| `Ctrl` + `1`-`9` | Lưu lính đang chọn thành nhóm điều khiển |
| `Delete` / `Backspace` | Huỷ công trình xây dở đang chọn (hoàn 75% vàng) hoặc đơn vị cuối hàng đợi (hoàn đủ) |
| `R` | Chơi lại map hiện tại |
| `Esc` | Thoát chế độ đặt nhà, rồi chế độ Attack-move, rồi thả chuột ra khỏi cửa sổ; bấm thêm lần nữa để về menu |
| `\` | Bật / tắt chế độ debug |
| `F` (khi đang debug) | Bật / tắt sương mù |

Các nút trên HUD làm đúng việc của phím tắt tương ứng.

## Luật chơi

- **Phe địch** có Townhall thì chơi như bạn: cùng vốn, cùng giá, cùng các loại đơn vị và công trình; khai thác, xây, lên đời và kéo quân đi đánh theo kịch bản của nước mình (`Data/ai/`). Không có Townhall thì chỉ đứng gác.
- **Đồng minh** (0-4, chọn ở màn hình sau menu map): mỗi đồng minh có Townhall, 3 thợ, mỏ và cây riêng gần bạn, tự phát triển và đi đánh theo kịch bản nước mình. Phe ta không đánh nhau và dùng chung tầm nhìn; tài nguyên thì riêng. Map hết chỗ thì phe thừa (đồng minh hoặc địch) bị bỏ và có thông báo. 
- **Điểm mạnh từng nước** (áp dụng cho cả bạn, đồng minh và địch; sửa ở các dòng `bonus.*` trong `Data/ai/<Nước>.txt`):

  | Nước | Điểm mạnh |
  | --- | --- |
  | Assyrian | Huấn luyện nhanh hơn 25%, sát thương lính đánh gần +10% |
  | Babylonian | Xây nhanh hơn 30%, máu công trình +30% |
  | Egyptian | Khai thác thức ăn +15%, vàng +25% |
  | Greek | Lính đánh gần: máu +20%, sát thương +10% |
  | Hittite | Lính đánh xa: sát thương +20%, tầm bắn +10% |
  | Persian | Lính đi nhanh hơn 15%, khai thác thức ăn +10% |
  | Phoenician | Chặt gỗ +25%, thợ mang được +30% |
  | Yamato | Lên đời nhanh hơn 50%, máu lính đánh xa +20% |

- **Số phe địch** (1-4): phe thứ nhất là phe địch có sẵn trong map, các phe thêm có Townhall, 3 thợ, mỏ và cây riêng gần đó. Các phe địch cùng một phía, không đánh nhau.
- **Thắng** khi mọi phe địch đều hết unit và hết công trình huấn luyện được quân. **Thua** khi mất hết lính và không còn công trình nào huấn luyện thêm quân được.
- **Tài nguyên**: vàng, gỗ, thức ăn, đá. Mỗi thợ mang một loại mỗi chuyến (sức mang `carry` trong `Data/units.txt`) rồi nộp vào công trình có `dropoff = 1` (Townhall có sẵn thuộc loại này).
  - Chuột phải lên **mỏ vàng** hoặc **mỏ đá** để thợ đào, lên **cây lấy gỗ** để chặt, lên **cây lấy quả** để hái.
  - Hết nguồn thì thợ tự tìm nguồn **cùng loại** gần đó (bán kính 8 ô), không còn thì nghỉ sau khi nộp nốt hàng đang mang.
  - Tốc độ: vàng 3/giây, gỗ 2/giây, quả 4/giây cho mỗi thợ (tuỳ `buildspeed`). Hằng số nằm ở `game/Economy.h`.
  - Mỏ vàng (2×2 ô) và cây (1×1 ô) chặn đường như công trình. Cạn thì biến mất và trả ô lại cho bản đồ, nên chặt hết một cây là mở được lối đi.
- **Phá công trình**: chuột phải (hoặc `A` + chuột trái) lên công trình địch. Attack-move thì tự đánh lính trước, hết lính mới phá nhà quanh đó; đứng yên thì không tự phá.
- **Xây dựng**: đặt móng tốn vàng ngay, thợ tới xây dần (nhiều thợ thì nhanh hơn). Công trình xây xong mới tăng slot quân và mới huấn luyện được.
- **Đời**: mỗi phe bắt đầu ở đời 1 (đời tối đa là 5), lên đời ở Townhall. Điều kiện từng đời nằm trong `Data/ages.txt`, đời tối thiểu để xây từng nhà là khoá `age` trong `Data/buildings.txt`.
  - Đời 1 xây được Townhall, House, Storage Pit, Barracks, Granary, Dock.
  - Dock (bến cảng, 100 gỗ) xây ở chỗ nước giáp đất liền hoặc núi. Chọn Dock rồi bấm `A` để đóng Warship (100 gỗ): thuyền bắn xa cỡ 1×2, chỉ đi trên nước.
  - Lên đời 2: 500 thực, 2 trong 3 loại Storage Pit / Barracks / Granary đã xây xong, chờ 60 giây. Trong lúc chờ, Townhall không huấn luyện.
  - Đời 2 mở thêm Archery, Stable (150 gỗ) và Government Center (200 gỗ).
  - Đời 3-5 chưa có điều kiện nên đang khoá.
  - Townhall thứ hai trở đi cần có Government Center. Mất hết Townhall thì xây lại được ở bất kỳ đời nào.
  - Móng chưa xây xong thì chưa có tầm nhìn.
- **Huấn luyện**: đưa vào hàng đợi là trừ tài nguyên và giữ slot quân ngay (Worker: 3 vàng + 30 thức ăn; Soldier, Archer: 3 vàng + 30 thức ăn + 30 gỗ; khoá `cost` / `foodcost` / `woodcost` trong `Data/units.txt`). Hết slot quân thì không huấn luyện thêm được: phải xây thêm House.
- **Sương mù**: ô chưa khám phá thì đen, đã khám phá nhưng đang khuất thì mờ và không thấy lính địch. Sương mù chỉ áp dụng cho bạn, AI địch thấy hết.
- **Cảnh báo**: lính hoặc công trình của bạn bị đánh sẽ hiện dòng chữ đỏ, chấm đỏ nháy trên minimap, vòng đỏ hoặc mũi tên ở mép màn hình. `Tab` đưa camera tới chỗ đó.

## Bản đồ

File map nằm trong `Maps/`, đuôi `.txt`, tên file là tên hiện trên menu. Mỗi file gồm các dòng lệnh và lưới địa hình.

### Địa hình

Mỗi dòng của lưới là một hàng ô, các mã cách nhau bằng dấu cách:

| Mã | Địa hình | Đi được | Xây được |
| --- | --- | --- | --- |
| `0` | Cỏ | có | có |
| `1` | Đất | có | có |
| `2` | Nước | không | không |
| `3` | Đá | không | không |
| `4` | Sa mạc | có | có |

### Lệnh

Dòng bắt đầu bằng `#` là ghi chú. Toạ độ tính theo ô, cột trước hàng sau (`2.5` là giữa ô số 2).

| Lệnh | Ý nghĩa |
| --- | --- |
| `@spawn <cột> <hàng> [Loại]` | Một lính phe bạn. Không ghi loại thì dùng `Soldier` |
| `@nation <Nước>` | Nước của phe địch (tên file trong `Data/ai/`). Không ghi thì bốc ngẫu nhiên. Chỉ có tác dụng khi phe địch có Townhall |
| `@enemy <cột> <hàng> [Loại]` | Một kẻ địch. Không ghi loại thì dùng `Grunt` |
| `@gold <số>` | Vàng ban đầu |
| `@food <số>` / `@wood <số>` | Thức ăn / gỗ ban đầu (không ghi thì 0) |
| `@mine <cột> <hàng> [lượng]` | Mỏ vàng 2×2 ô, `(cột, hàng)` là ô **góc trên-trái** (số nguyên). Mặc định 1500 vàng |
| `@tree <cột> <hàng> [lượng]` | Cây lấy gỗ 1×1 ô. Mặc định 100 gỗ |
| `@fruit <cột> <hàng> [lượng]` | Cây lấy quả 1×1 ô. Mặc định 60 thức ăn |
| `@building <Loại> <cột> <hàng> [player\|enemy]` | Công trình đã xây xong, `(cột, hàng)` là ô góc trên-trái. Loại xem `Data/buildings.txt` |

Công trình, mỏ hoặc cây đặt sai chỗ (ngoài bản đồ, đè lên nước / đá hoặc đè lên vật khác) bị bỏ qua và ghi log. Lính có điểm xuất phát không dùng được thì được dời sang ô trống gần nhất. Dòng lệnh sai cú pháp làm cả file bị từ chối.

Ví dụ một map nhỏ:

```text
# Map mẫu: Townhall, 1 mỏ vàng, 1 cây gỗ, 1 cây quả, một dải sa mạc.
@gold 300
@food 200
@wood 200
@building Townhall 1 1
@mine 6 1 1000
@tree 3 5
@fruit 4 5
@spawn 2.5 4.5 Worker
@spawn 3.5 4.5 Soldier
@enemy 9.5 5.5 Grunt
0 0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 0 0
0 0 0 0 0 0 0 0 4 4
0 0 0 0 0 0 0 4 4 4
0 0 0 0 0 0 0 4 4 4
```

### Map có sẵn

| Map | Kích thước | Nội dung |
| --- | --- | --- |
| `Default` | 24×18 | 6 lính của bạn và 3 kẻ địch, không có kinh tế |
| `Map01` | 24×15 | 6 lính của bạn và 3 kẻ địch, không có kinh tế |
| `Map02` | 28×18 | Thử tìm đường: sông có bãi cạn và cầu hẹp 1 ô, khe đá, bậc thang đá chéo, hồ có đảo tách biệt, khu địch có tường bao |
| `Map03` | 32×23 | Kinh tế và xây dựng: Townhall, 4 thợ, 3 mỏ vàng, sông có cầu 2 ô. Khu địch chỉ có lính, phải xây Barracks mới huấn luyện được quân |
| `Map04` | 36×24 | Rừng gỗ, vườn cây quả, sa mạc có ốc đảo. Không có vùng nào bị cô lập. Địch (Greek) có căn cứ và phát triển như bạn |

## Bản đồ ngẫu nhiên

Chọn mục **Random map (new every time)** ở cuối danh sách. Mỗi lần vào ván game sinh một bản đồ mới (mặc định Medium 48×72; nút SETTINGS chọn Small 36×54, Medium 48×72, Large 72×108, Huge 96×144 hoặc Gigantic 128×192) và hiện seed trên màn hình (và trong log). Bấm `R` trong ván để chơi lại đúng bản đồ đó.

Bản đồ sinh ra gồm đủ năm loại địa hình, một Townhall + 3 thợ của bạn ở một góc, căn cứ địch (Townhall + 3 thợ + 2 lính) ở góc đối diện, mỏ vàng, rừng cây gỗ và cây lấy quả.

### Đảm bảo không có vùng nào bị cô lập

Hai ô đi được bất kỳ luôn có đường đi tới nhau. "Đi được" là đúng thứ game dùng: không phải nước hoặc đá, và không bị công trình, mỏ, cây chiếm. A* chỉ cho bước chéo khi cả hai ô kề cạnh cũng đi được, nên hai ô tới được nhau khi và chỉ khi chúng liên thông theo 4 hướng. Bộ sinh giữ điều kiện này bằng hai bước:

1. **Nối vùng**: vùng đi được nhỏ (dưới 10 ô) bị lấp thành nước hoặc đá. Vùng lớn được nối vào vùng gần nhất bằng một cầu / lối 1 ô đất đục qua nước hoặc đá.
2. **Đặt vật thể có kiểm tra**: mỗi mỏ, cây, Townhall chỉ được đặt khi không làm đứt liên thông. Nhờ vậy cây không bao giờ bịt hành lang, và lính không cần chặt cây để đi qua.

Cùng seed và cùng tham số luôn ra cùng một bản đồ (chỉ dùng số nguyên).

### Dùng trong code

```cpp
#include "MapGen.h"

MapGenParams params;
params.seed = 12345;
params.rows = 40;
params.cols = 60;
params.water = 0.30f;

TileMap map;
if (GenerateRandomMap(params, map)) {
    // map dùng được thẳng với InitializeWorld(game)
}

bool ok = IsFullyConnected(map);   // kiểm tra liên thông của một bản đồ bất kỳ
```

| Tham số | Mặc định | Giới hạn | Ý nghĩa |
| --- | --- | --- | --- |
| `seed` | 1 | | Hạt giống ngẫu nhiên |
| `rows`, `cols` | 32, 48 | 16 đến 256 | Kích thước (ô). Ngoài khoảng này hàm trả về `false` |
| `water` | 0.14 | tối đa 0.50 | Tỉ lệ ô nước |
| `rock` | 0.05 | tối đa 0.30 | Tỉ lệ ô đá. Nước + đá tối đa 0.65 |
| `desert` | 0.18 | tối đa 0.60 | Tỉ lệ ô sa mạc |
| `dirt` | 0.08 | tối đa 0.40 | Các mảng đất (ven nước có thêm đất tự nhiên) |
| `forest` | 0.07 | tối đa 0.25 | Tỉ lệ ô có cây lấy gỗ |
| `mines` | 5 | 0 đến 16 | Số mỏ vàng (bản đồ nhỏ có thể đặt được ít hơn) |
| `fruitTrees` | 8 | 0 đến 64 | Số cây lấy quả |
| `startGold` | 300 | từ 0 | Vàng ban đầu |

Giá trị ngoài giới hạn được cắt về giới hạn. Bộ sinh giả định Townhall rộng 3×3 ô như trong `Data/buildings.txt`.

## Dữ liệu đơn vị và công trình

Chỉ số đơn vị và công trình nằm trong hai file văn bản, mỗi loại bắt đầu bằng `[Tên]` và theo sau là các dòng `khoá = giá trị`. Khoá nào không ghi thì lấy giá trị mặc định. Danh sách đầy đủ nằm ở phần chú thích đầu mỗi file.

**`Data/units.txt`** (có sẵn `Soldier`, `Archer`, `Worker`, `Warship`, `Grunt`...)

```ini
[Worker]
hp = 60
speed = 260
aggro = 0
cost = 50
supply = 1
traintime = 8
buildspeed = 100
carry = 10
```

Một đơn vị có `buildspeed > 0` là **thợ**: đào, chặt, hái và xây được. Các khoá khác: `armor`, `shield`, `damage`, `cooldown`, `range`, `vision`.

**`Data/buildings.txt`** (có sẵn `Townhall`, `House`, `Barracks` (huấn luyện Soldier), `Archery` (huấn luyện Archer))

```ini
[Townhall]
width = 3
height = 3
hp = 800
cost = 200
buildtime = 40
supply = 10
dropoff = 1
produces = Worker
```

`dropoff = 1` nghĩa là thợ nộp tài nguyên ở đây. `produces` là các loại đơn vị công trình huấn luyện được. `supply` là số slot quân công trình cấp thêm khi xây xong.

Phím tắt chọn nhà khi đặt (`N` / `E` / `B` / `A` / `S` / `G` / `L` / `C` / `D`) theo đúng thứ tự các loại trong `Data/buildings.txt`. Muốn đổi phím thì sửa `kBuildingHotkeys` trong `game/Commands.h`.

**`Data/ai/<Nước>.txt`** (có sẵn `Assyrian`, `Babylonian`, `Egyptian`, `Greek`, `Hittite`, `Persian`, `Phoenician`, `Yamato`)

Mỗi file là điểm mạnh (`bonus.*`, tính bằng %) và kịch bản chơi của một nước, viết theo dòng thời gian như file AI của Age of Empires 1. Thêm nước mới chỉ cần thêm file (tên file là tên nước). Kịch bản lỗi thì bị bỏ qua và báo trên menu.

```
title = Greek
bonus.meleehp = 20     # điểm mạnh: máu lính đánh gần +20%
defenders = 2          # số lính giữ nhà
maxpop = 40
attackrepeat = 2:30    # hết các đợt bên dưới thì cứ 2:30 đánh lại

0:00 gather food=65 wood=35
0:00 train Worker 7
1:40 build Barracks 1
3:30 ageup 2
6:30 attack 6
```

Số trong `train` / `build` là **tổng số** cần có, nên chết bớt thì được huấn luyện bù. Các khoá và nhiệm vụ được giải thích ở đầu `Data/ai/Greek.txt`.

Game đọc thư mục `Data/` nằm cạnh file chạy. CMake chép thư mục này ở bước cấu hình, nên sửa bản gốc xong thì chạy lại `cmake -S . -B build`.

Kịch bản 8 nước được chỉnh cho gần ngang sức: khi AI đấu 1 với 1 trên map ngẫu nhiên Medium, tỉ lệ thắng mỗi nước khoảng 45-55% (1.120 trận). Từng cặp vẫn có khắc chế nhau.

## Kiểm thử

Mọi bộ test dùng GoogleTest và chạy không cần cửa sổ. Chúng được build cùng game khi `MINIRTS_BUILD_TESTS=ON` (mặc định).

```bash
ctest --test-dir build -C Release            # chạy tất cả
./build/MapGenTests                          # hoặc chạy riêng một bộ (đường dẫn tuỳ generator)
./build/MapGenTests --gtest_filter=Connectivity.*
```

Các test cần đọc file trong `Maps/` và `Data/` nên chạy từ thư mục build (nơi CMake đã chép hai thư mục đó) hoặc từ thư mục gốc dự án.

| Bộ test | Nội dung | Biến môi trường |
| --- | --- | --- |
| `AiTests` | AI tự chọn mục tiêu: tìm kẻ địch gần nhất, tự tấn công, chế độ Hold và Attack-move | |
| `AiPlayerTests` | Kịch bản nước và phe địch: phát triển, lên đời, tấn công, xây lại căn cứ; đồng minh, nhiều phe địch, điểm mạnh từng nước | |
| `SiegeTests` | Đánh và phá công trình, luật thắng | |
| `PathingTests` | Tìm đường (A*, FlowField); cờ `--bench` in số liệu hiệu năng | |
| `StressTest` | Stress mô phỏng nhiều ván ngẫu nhiên (bản đồ có tường, khe hẹp); chạy `StressTest [số_ván] [seed]`, mặc định 300 ván | |
| `EconomyTests` | Kinh tế, xây dựng, thợ, cây gỗ / cây quả, sa mạc, đọc map | `ECONOMY_STRESS_SCENARIOS` |
| `CombatTests` | Lệnh chiến đấu | `COMBAT_STRESS_SCENARIOS` (mặc định 40) |
| `UiTests` | HUD, minimap, chọn lính, phím tắt | `UI_STRESS_SCENARIOS` (mặc định 60) |
| `AlertTests` | Cảnh báo bị tấn công | `ALERT_STRESS_SCENARIOS` (mặc định 60) |
| `FogTests` | Sương mù chiến trường | `FOG_STRESS_SCENARIOS` (mặc định 40) |
| `MapGenTests` | Bản đồ ngẫu nhiên: không vùng cô lập, xác định theo seed, lính đi thật | `MAPGEN_SEEDS` (mặc định 25 seed mỗi cấu hình) |
| `AnimationTests`, `SightTests`, `WildlifeTests`, `MenuTests` | Hoạt ảnh, đường nhìn, thú hoang, menu | |

Ví dụ chạy bộ kiểm tra liên thông với nhiều seed hơn: `MAPGEN_SEEDS=150 ./build/MapGenTests`.

## Cấu trúc thư mục

```text
main.cpp               Vòng lặp SDL, đổi phím / chuột thành lời gọi vào game/
Common.h, Tile.h       Hằng số chung, enum địa hình
TileMap.*              Bản đồ ô, đọc file map, lớp "ô bị chiếm"
MapGen.*               Bộ sinh bản đồ ngẫu nhiên, kiểm tra liên thông
Pathfinder.*, PathGrid.h   A* trên lưới
ShipPathfinder.*       A* riêng cho thuyền, chỉ đi trên ô nước
FlowField.*            Tìm đường chung cho cả nhóm
DataParse.h, Utils.*   Đọc số, đường dẫn tài nguyên

camera/                Camera tự do, cuộn bằng phím và mép cửa sổ
entity/                Đơn vị, công trình, nguồn tài nguyên, bảng loại (UnitType, BuildingType), điểm mạnh của nước (NationBonus)
game/                  Logic game và hiển thị
  GameState, World       Trạng thái ván, dựng / chơi lại ván, luật thắng thua
  Simulation, Movement   Mỗi tick mô phỏng: di chuyển, va chạm, chiến đấu
  PathService, Orders    Hàng đợi tìm đường, các lệnh cho lính
  AiScript, AiPlayer     Kịch bản nước (Data/ai), phe địch và đồng minh chơi theo kịch bản
  TeamBases              Đặt căn cứ và tài nguyên khởi đầu cho đồng minh và các phe địch thêm
  Ai, Formation          AI chọn mục tiêu, đội hình
  Economy, Work          Tài nguyên, thợ đào / chặt / hái / nộp / xây
  Construction, Production   Đặt móng, hàng đợi huấn luyện
  Commands, Selection    Lệnh bàn phím, chọn lính, nhóm điều khiển
  Hud, Minimap, Fog, Alerts, Render   Giao diện và vẽ
ui/                    Menu chọn map, màn hình chọn nước, đồng minh và số phe địch

Maps/                  File bản đồ (.txt)
Data/                  Chỉ số đơn vị, công trình, đời; Data/ai/ là kịch bản của từng nước
tests/                 Các bộ test GoogleTest
```

## Kiến trúc

- **Một thư viện lõi dùng chung**: mọi file logic được build thành `MiniRTSCore`, game (`MiniRTS`) và các bộ test cùng liên kết với nó, nên không phải biên dịch hai lần.
- **Bước thời gian cố định**: logic chạy 30 tick mỗi giây (`kTickRate`), khi vẽ thì nội suy giữa hai tick.
- **Logic tách khỏi SDL**: phần tính toán của HUD, minimap, chọn lính, lệnh bàn phím chỉ dùng kiểu dữ liệu thuần (và `SDL_FRect`), nên test được không cần cửa sổ. `main.cpp` chỉ đổi sự kiện SDL thành các lời gọi này.
- **Tham chiếu bằng ID**: đơn vị, công trình, mỏ tham chiếu nhau qua `EntityId` thay vì con trỏ, nên xoá hay thêm đối tượng giữa chừng không để lại con trỏ treo.
- **Hàng đợi tìm đường**: mọi yêu cầu tìm đường xếp vào `g.pathQueue` và được phục vụ theo ngân sách mỗi tick, nên một lệnh cho nhiều lính không làm khựng game.
- **Lớp "ô bị chiếm"**: công trình, mỏ và cây đánh dấu ô chúng đứng lên; A*, FlowField, va chạm đều coi ô đó là vật cản.

## Giới hạn hiện tại

- Đá khai thác được và hiện trên HUD, nhưng chưa dùng để trả giá thứ gì.
- Sa mạc đi lại và xây dựng như cỏ, chưa làm chậm di chuyển.
- Công trình bị hỏng chưa sửa chữa được.
- Menu chỉ chọn được kích thước và kiểu của map ngẫu nhiên; tỉ lệ địa hình chi tiết phải chỉnh trong code qua `MapGenParams`.
- Đồng minh tự chơi, chưa ra lệnh hay chia tài nguyên được. Map nhỏ có thể không đủ chỗ cho mọi đồng minh và phe địch.
