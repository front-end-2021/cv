# Đặc tả yêu cầu phần mềm (SRS): Mini RTS

> Tài liệu mô tả **những gì mã nguồn hiện tại đã làm**, cả về kỹ thuật lẫn logic game. Đây là đặc tả "as-built": mọi yêu cầu bên dưới đều đã có trong code và phần lớn có test tự động đi kèm.
>
> - Phiên bản ứng dụng: `0.5` (`SDL_SetAppMetadata` trong `main.cpp`)
> - Ngôn ngữ: C++17, thư viện SDL3 `release-3.2.0`, GoogleTest `v1.18.0`
> - Ngày lập: 11/12/2026, cập nhật 25/12/2026 (chọn nước, đồng minh, số phe địch, điểm mạnh từng nước)

## Mục lục

1. [Giới thiệu](#1-giới-thiệu)
2. [Mô tả tổng quan](#2-mô-tả-tổng-quan)
3. [Kiến trúc kỹ thuật](#3-kiến-trúc-kỹ-thuật)
4. [Yêu cầu chức năng](#4-yêu-cầu-chức-năng)
5. [Logic và thuật toán chi tiết](#5-logic-và-thuật-toán-chi-tiết)
6. [Dữ liệu và định dạng file](#6-dữ-liệu-và-định-dạng-file)
7. [Giao diện người dùng](#7-giao-diện-người-dùng)
8. [Yêu cầu phi chức năng](#8-yêu-cầu-phi-chức-năng)
9. [Kiểm thử](#9-kiểm-thử)
10. [Giới hạn hiện tại](#10-giới-hạn-hiện-tại)
11. [Phụ lục](#11-phụ-lục)

---

## 1. Giới thiệu

### 1.1 Mục đích

Mô tả đầy đủ hành vi của game chiến thuật thời gian thực **Mini RTS** để:

- người mới vào dự án hiểu hệ thống mà không phải đọc hết code;
- làm căn cứ khi sửa luật chơi, cân bằng chỉ số hoặc viết test;
- đối chiếu khi review thay đổi.

### 1.2 Phạm vi

Một ván chơi một người, cùng 0-4 đồng minh AI, đấu với 1-4 phe địch AI, trên bản đồ ô vuông 2D nhìn từ trên xuống. Người chơi chỉ huy thợ và lính: khai thác tài nguyên, săn thú, xây công trình, huấn luyện quân và tiêu diệt quân địch.

Ngoài phạm vi: chơi mạng, lưu / tải ván, âm thanh, sprite đồ hoạ (mọi thứ vẽ bằng hình khối).

### 1.3 Thuật ngữ

| Thuật ngữ | Nghĩa |
| --- | --- |
| Tick | Một bước mô phỏng cố định, 1/30 giây |
| Ô (tile) | Ô lưới bản đồ, cạnh 64 px |
| Unit | Đơn vị di chuyển được: thợ, lính, thú |
| Thợ (worker) | Unit có `buildspeed > 0`: khai thác, săn, xây |
| Công trình (building) | Thực thể chiếm một khối ô, không di chuyển |
| Nguồn tài nguyên (resource node) | Mỏ vàng, mỏ đá, cây gỗ, cây quả, xác thú |
| Kho (depot) | Công trình nhận hàng thợ mang về |
| Móng (foundation) | Công trình đã đặt nhưng chưa xây xong |
| Supply | Số slot quân; mỗi unit chiếm `supply` slot, công trình cấp thêm slot |
| Aggro | Bán kính unit tự phát hiện và tấn công kẻ địch |
| Leash | Khoảng cách tối đa unit chịu đuổi theo trước khi bỏ cuộc |
| Hit box | Hình vuông dùng tính va chạm và tầm đánh (mặc định 24 px), nhỏ hơn ô vẽ (40 px) |
| Fog / sương mù | Lớp che phần bản đồ phe người chơi chưa thấy |
| `EntityId` | Số định danh duy nhất của mọi thực thể; 0 là "không có" |

### 1.4 Tài liệu liên quan

- `README.md`: hướng dẫn build, điều khiển, định dạng map.
- `ROADMAP.md`: các hạng mục đã và sẽ làm.
- `Data/units.txt`, `Data/buildings.txt`: chỉ số đơn vị và công trình, có chú thích khoá ở đầu file.

---

## 2. Mô tả tổng quan

### 2.1 Bối cảnh sản phẩm

Ứng dụng desktop độc lập, một cửa sổ (mặc định 1280×720, đổi kích thước được). Có ba màn hình:

```text
┌────────────┐  NEXT / Enter  ┌────────────┐  START / Enter  ┌──────────┐
│ Menu chọn  │ ─────────────► │ Chọn quân  │ ──────────────► │ Trong ván│
│ map        │ ◄───────────── │            │                 │          │
└────────────┘   BACK / Esc   └────────────┘                 └──────────┘
      ▲                                                            │
      └───────────── Esc (khi chuột đã được thả) ──────────────────┘
```

### 2.2 Chức năng chính

- Đọc bản đồ từ file văn bản hoặc sinh ngẫu nhiên theo kích thước và kiểu địa hình.
- Chọn 1 trong 8 nước (mỗi nước có điểm mạnh riêng), tối đa 4 đồng minh và 1-4 phe địch.
- Tìm đường A* có tính kích thước unit, FlowField cho nhóm, xếp đội hình.
- Chiến đấu gần và xa (tên bắn, phi lao), giáp và khiên, AI tự tìm mục tiêu.
- Kinh tế bốn loại tài nguyên (vàng, gỗ, thức ăn, đá) với kho nhận theo loại hàng.
- Xây dựng có điều kiện tiên quyết, hàng đợi huấn luyện.
- Thú hoang ba tính cách: nai (chạy trốn), sư tử (săn mồi), voi (phản đòn).
- Sương mù chiến trường cho phe người chơi, cảnh báo bị tấn công.
- HUD: thanh tài nguyên, đồng hồ, bảng Stats, bảng Settings, minimap, thẻ lệnh.
- Zoom camera (35%–200%) với mức chi tiết khi vẽ (LOD) giảm dần khi thu nhỏ.

### 2.3 Người dùng

Một người chơi dùng chuột và bàn phím. Không có phân quyền.

### 2.4 Môi trường vận hành

- Windows, Linux, macOS: bất kỳ nền tảng nào SDL3 hỗ trợ có trình biên dịch C++17.
- Thư mục `Maps/` và `Data/` phải nằm cạnh file thực thi (CMake chép sang khi cấu hình).

### 2.5 Ràng buộc thiết kế

- Logic game không phụ thuộc cửa sổ SDL, chỉ dùng kiểu dữ liệu thuần và `SDL_FRect`, để test chạy không cần màn hình.
- Thực thể tham chiếu nhau bằng `EntityId`, không giữ con trỏ lâu dài.
- Bước mô phỏng cố định 30 tick/giây, tách khỏi tốc độ khung hình.

---

## 3. Kiến trúc kỹ thuật

### 3.1 Thành phần build

| Target | Loại | Nội dung |
| --- | --- | --- |
| `MiniRTSCore` | thư viện tĩnh | Toàn bộ logic, dữ liệu, HUD, vẽ |
| `MiniRTS` | file thực thi | `main.cpp` + `ui/Menu.cpp`, liên kết `MiniRTSCore` |
| `*Tests` | file thực thi | Mỗi file `tests/*.cpp` là một bộ GoogleTest, liên kết `MiniRTSCore` |

Tuỳ chọn CMake `MINIRTS_BUILD_TESTS` (mặc định `ON`). SDL3 build tĩnh. MSVC dùng `/utf-8 /W4`.

### 3.2 Phân lớp mã nguồn

```text
main.cpp              Vòng đời SDL (SDL_AppInit / Event / Iterate / Quit), đổi sự kiện thành lời gọi game/
ui/Menu               Màn hình chọn map, tuỳ chọn map ngẫu nhiên, màn hình chọn quân
game/                 Logic ván chơi và hiển thị
  GameState           Toàn bộ trạng thái một ván (struct thuần)
  World               Dựng ván từ TileMap, chơi lại, luật thắng thua, đầu hàng
  Game                UpdateGameFrame: tích luỹ thời gian, chạy tick, camera, input liên tục
  Simulation          StepSimulation: thứ tự xử lý trong một tick
  Movement            Đi theo đường, va chạm, tránh nhau, gỡ kẹt
  PathService         Hàng đợi tìm đường có ngân sách mỗi tick
  Orders, Commands    Lệnh chuột phải, lệnh bàn phím, đặt móng
  Selection           Chọn bằng khung / bấm đúp / nhóm điều khiển
  Ai                  Tự tìm mục tiêu, leash, gọi trợ giúp, thả diều (kite)
  AiScript, AiPlayer  Kịch bản nước, phe địch và đồng minh chơi theo kịch bản
  TeamBases           Căn cứ và tài nguyên khởi đầu cho đồng minh và phe địch thêm
  Wildlife            Hành vi thú, xác thú
  Economy, Work       Chi phí, supply, việc của thợ (khai thác / nộp / xây)
  Construction        Kiểm tra đặt móng, điều kiện xây, huỷ, hoàn tiền
  Production          Hàng đợi huấn luyện
  Projectile          Đạn bay (tên, phi lao)
  Fog, Alerts         Sương mù, cảnh báo bị tấn công
  Hud, Minimap, Render  Bố cục và vẽ giao diện
entity/               Unit, Building, ResourceNode, bảng loại UnitType / BuildingType, NationBonus, Animation
TileMap, MapGen       Bản đồ ô, đọc file map, sinh map ngẫu nhiên
Pathfinder, FlowField A* và trường hướng
Sight                 Đường nhìn qua lưới ô
camera/               Camera cuộn tự do và zoom, đổi tọa độ màn hình ↔ thế giới
```

### 3.3 Vòng lặp chính

Mỗi khung hình (`SDL_AppIterate`), khi đang trong ván:

1. Đo `frameDt`, cắt tối đa `kMaxFrameDt = 0.25 s`.
2. Cộng dồn vào `tickAccumulator`; chạy `StepSimulation(kTickDt)` cho tới khi hết dư hoặc đủ `kMaxTicksPerFrame = 5` tick.
3. `renderAlpha` = phần dư / `kTickDt`, dùng nội suy vị trí khi vẽ.
4. Cập nhật camera (phím mũi tên, chuột ở mép; kéo zoom về mức tối thiểu nếu cửa sổ vừa đổi cỡ), kéo minimap, khung chọn, bóng mờ đặt nhà; giữ `Space` thì camera bám nhóm đang chọn. Lăn chuột và phím zoom được xử lý ngay trong `SDL_AppEvent`.
5. `RenderGame` vẽ toàn bộ: lớp thế giới với `SDL_SetRenderScale(zoom)` và LOD theo zoom, rồi trả scale về 1 để vẽ số thức ăn trên xác thú, cảnh báo, con trỏ Attack-move, HUD và overlay debug ở cỡ thật.

### 3.4 Thứ tự xử lý trong một tick (`StepSimulation`)

1. Lưu vị trí cũ của mọi unit (phục vụ nội suy).
2. `UpdateAiPlayer` (các phe địch và đồng minh chơi theo kịch bản nước), rồi `ProcessPathRequests`: phục vụ hàng đợi tìm đường.
3. Với từng unit: `AutoAcquireTarget` (AI) → `UpdateWorkerJob` (việc thợ) → `UpdateUnit` (đuổi, di chuyển, hoạt ảnh, ra đòn).
4. `UpdateProjectiles`, rồi `RemoveDestroyedBuildings` (xoá công trình hết máu).
5. `SpawnCarcasses`, `UpdateCarcassDecay`.
6. Kẹp unit trong biên bản đồ.
7. `UpdateProduction`, `UpdateAges`.
8. Xoá nguồn tài nguyên cạn và unit đã chết hết hoạt ảnh.
9. `UpdateFog`, `UpdateAlerts`, `UpdateMatchResult`.
10. Tăng `tickCount`; ghi `matchEndTick` khi trận vừa kết thúc.

### 3.5 Mô hình dữ liệu

```text
GameState
├── map: TileMap            (địa hình, lớp ô bị chiếm, lớp chặn tầm nhìn, danh sách spawn)
├── unitTypes, buildingTypes
├── units: vector<Unit>
├── buildings: vector<Building>
├── resources: vector<ResourceNode>
├── projectiles: vector<Projectile>
├── gold / wood / food / stone [Player, Enemy]
├── pathQueue: deque<PathRequest>
├── fog: FogOfWar           (Unexplored / Explored / Visible mỗi ô)
├── alerts, controlGroups[9], placement, selection, camera
└── result, tickCount, matchEndTick, rng (mt19937, seed cố định 20261208)
```

`Entity` (gốc của Unit, Building, ResourceNode) giữ: `id`, vị trí, kích thước vẽ, hit box, phe, HP, giáp, khiên, sát thương, hồi chiêu, tầm đánh, tầm nhìn, aggro, kẻ tấn công gần nhất.

Phe: `Player`, `Enemy`, `Neutral` (thú hoang).

---

## 4. Yêu cầu chức năng

Mỗi yêu cầu có mã `FR-<nhóm>-<số>`.

### 4.1 Menu và khởi động (MENU)

| Mã | Yêu cầu |
| --- | --- |
| FR-MENU-01 | Khi khởi động, nạp `Data/units.txt` và `Data/buildings.txt`. File thiếu hoặc lỗi thì dùng bảng chỉ số dựng sẵn trong code và hiện thông báo lỗi trên menu. `buildings.txt` còn phải qua bước kiểm tra chéo (loại đơn vị trong `produces`, công trình trong `requires` phải tồn tại). |
| FR-MENU-02 | Liệt kê mọi file `.txt` trong `Maps/` (tên file là tên map), cộng mục cuối "Random map". |
| FR-MENU-03 | `↑` / `↓` chọn map, `Enter` hoặc nút NEXT sang màn hình chọn quân, bấm dòng để chọn, `R` quét lại thư mục, `Esc` thoát game. |
| FR-MENU-04 | Nút tuỳ chọn mở hộp thoại chọn **kích thước** (Small 36×54, Medium 48×72, Large 72×108, Huge 96×144, Gigantic 128×192; số mỏ vàng, mỏ đá, cây quả tỉ lệ với diện tích theo mốc 32×48 nên mật độ như nhau ở mọi cỡ) và **kiểu địa hình** (Forest, Desert, Rivers & lakes) cho map ngẫu nhiên. `Esc` hoặc `Enter` đóng hộp thoại. |
| FR-MENU-05 | Map ngẫu nhiên: seed lấy từ `random_device` XOR thời gian; sinh thất bại thì thử lại tối đa 8 seed. Thông báo trong ván ghi kích thước, kiểu và seed. |
| FR-MENU-06 | Map file không hợp lệ thì ở lại menu và báo "Map khong hop le". |
| FR-MENU-07 | Vào ván thì khoá chuột trong cửa sổ. |
| FR-MENU-08 | **Chọn quân**: sau khi chọn map (nút NEXT hoặc `Enter`) thì hiện màn hình chọn nước: `1`-`8` hoặc bấm nút để chọn 1 trong 8 nước, `Shift` + `1`-`8` hoặc bấm nút để thêm / bớt đồng minh (tối đa 4, không trùng nước của mình), `E` hoặc bấm nút để chọn 1-4 phe địch. `Enter` / START vào ván, `Esc` / BACK về menu map. Nước của các phe địch bốc trong các nước chưa ai dùng (hết thì cho trùng), trừ khi map có `@nation`. Màn hình hiện điểm mạnh của nước đang trỏ chuột hoặc đang chọn. |
| FR-MENU-09 | **Điểm mạnh của nước**: các khoá `bonus.*` (0-100%) trong `Data/ai/<Nước>.txt` cộng vào chỉ số của phe chọn nước đó, như nhau cho người chơi, đồng minh và địch. Phe địch chỉ đứng gác thì không có. |

### 4.2 Bản đồ (MAP)

| Mã | Yêu cầu |
| --- | --- |
| FR-MAP-01 | Năm loại địa hình: cỏ `0`, đất `1`, nước `2`, đá `3`, sa mạc `4`. Nước và đá không đi được, không xây được. Đá chặn tầm nhìn; nước không. |
| FR-MAP-02 | Lớp **ô bị chiếm**: công trình, mỏ, cây, xác thú đánh dấu ô của chúng. A*, FlowField, va chạm coi ô bị chiếm là vật cản. Nguồn cạn hoặc công trình bị xoá thì trả ô lại. |
| FR-MAP-03 | Lớp **chặn tầm nhìn**: đá, công trình, cây gỗ, cây quả chặn. Mỏ vàng, mỏ đá, xác thú không chặn. |
| FR-MAP-04 | Đọc file map gồm lệnh `@...` và lưới mã địa hình (định dạng ở mục 6.3). Lệnh sai cú pháp làm cả file bị từ chối; lệnh không rõ tên chỉ ghi log. |
| FR-MAP-05 | Vật thể đặt sai chỗ (ngoài map, đè nước / đá, đè vật khác) bị bỏ qua và ghi log. Unit có điểm xuất phát không đứng được thì dời sang ô trống gần nhất. |
| FR-MAP-06 | Bộ sinh map ngẫu nhiên tạo đủ năm loại địa hình, một Townhall + 3 thợ của người chơi ở một góc, căn cứ địch (Townhall + 3 thợ + 2 Soldier, có mỏ vàng, cây quả và nai riêng) ở góc đối diện, mỏ vàng, mỏ đá, rừng, cây quả, thú hoang. |
| FR-MAP-07 | Map sinh ra **luôn liên thông**: hai ô đi được bất kỳ có đường tới nhau. Vùng nhỏ hơn 10 ô bị lấp; vùng lớn được nối bằng lối 1 ô đục qua nước / đá; mỗi vật thể chỉ được đặt khi không làm đứt liên thông. |
| FR-MAP-08 | Cùng seed và tham số thì sinh cùng bản đồ (chỉ dùng phép tính số nguyên). |
| FR-MAP-09 | **Bộ sinh map ngẫu nhiên** (`GenerateRandomMap`) chỉ nhận kích thước mỗi chiều từ 16 đến 256 ô, tính cả hai đầu (`kMinMapGenSide` / `kMaxMapGenSide` trong `MapGen.h`); ngoài khoảng thì từ chối, không sinh map. Tỉ lệ địa hình bị cắt về giới hạn. Map đọc từ file `.txt` (`LoadTileMap`) **không bị giới hạn kích thước**: chỉ bị từ chối khi rỗng hoặc các hàng dài khác nhau. |
| FR-MAP-10 | Số mỏ, mỏ đá, cây quả tỉ lệ theo diện tích so với bản đồ mốc 32×48 (không phải Medium hiện tại 48×72), nên mật độ tài nguyên như nhau ở mọi cỡ. Thú: nai `total/400` (2–6), sư tử `total/1200` (1–3), voi `total/1500` (1–2). Tài nguyên ban đầu: 300 vàng, 200 thức ăn, 200 gỗ, 0 đá. |

### 4.3 Thực thể và dựng ván (WORLD)

| Mã | Yêu cầu |
| --- | --- |
| FR-WORLD-01 | `InitializeWorld` xoá trạng thái cũ, gán điểm mạnh của nước cho từng phe, đặt công trình có sẵn (không cần điều kiện, không tốn tiền), mỏ, cây, unit, thú, tài nguyên ban đầu, rồi dựng lại sương mù. |
| FR-WORLD-02 | Map không có `@spawn` thì tạo 6 Soldier ở ô (1.5, 1.5). |
| FR-WORLD-03 | Quân địch và thú (trừ voi) ghi nhớ điểm xuất phát làm "nhà" để quay về sau khi đuổi. |
| FR-WORLD-04 | `startCount` mỗi phe đếm số unit lúc bắt đầu (hiện ở bảng Stats). |
| FR-WORLD-05 | Chơi lại (`R`) chỉ được khi trận đã kết thúc; dựng lại đúng map hiện tại (map ngẫu nhiên giữ nguyên bản đã sinh), giữ nguyên nước, đồng minh và các phe địch. |
| FR-WORLD-06 | Mỗi đồng minh và mỗi phe địch thêm có Townhall, 3 thợ, mỏ vàng, cây gỗ, cây quả riêng; đồng minh đặt gần người chơi, phe địch thêm gần căn cứ địch. Khoảng cách giữa các căn cứ được nới lỏng dần nếu map chật; vẫn hết chỗ thì bỏ phe đó và báo. |

### 4.4 Camera (CAM)

| Mã | Yêu cầu |
| --- | --- |
| FR-CAM-01 | Cuộn bằng phím mũi tên hoặc đưa chuột vào dải 20 px sát mép cửa sổ (chỉ khi chuột đang bị khoá trong cửa sổ). |
| FR-CAM-02 | Tốc độ cuộn mặc định 700 px màn hình/giây, chỉnh 100 đến 2500 (bước 100) trong Settings. Tốc độ tính theo pixel màn hình nên khi thu nhỏ camera đi được xa hơn trên bản đồ. |
| FR-CAM-03 | Camera bị kẹp trong bản đồ, có tính phần bị thanh trên (32 px) và bảng dưới (132 px) che, ở mọi mức zoom. |
| FR-CAM-04 | Khi chuột ở trên minimap hoặc các nút thanh trên thì không cuộn theo mép. |
| FR-CAM-05 | `Space` (giữ) đưa camera vào giữa nhóm đang chọn; `Tab` tới cảnh báo gần nhất; `H` chọn lần lượt từng Townhall (id giảm dần), `Space` sau đó đưa camera tới. |
| FR-CAM-06 | Lăn chuột zoom quanh con trỏ: điểm bản đồ dưới con trỏ đứng yên. Mỗi nấc nhân / chia zoom cho 1.15. Lăn khi con trỏ ở thanh trên hoặc bảng dưới thì không zoom. |
| FR-CAM-07 | `=` / `+` (cả keypad) phóng to, `-` (cả keypad) thu nhỏ quanh giữa vùng nhìn; `0` (cả keypad) về 100%. |
| FR-CAM-08 | Zoom trong khoảng 35% đến 200%, nhưng không thu nhỏ quá mức vùng nhìn rộng hơn bản đồ theo chiều nào (mức này không vượt 100%, nên bản đồ nhỏ hơn cửa sổ vẫn ở 100%). Cửa sổ đổi cỡ làm zoom dưới mức tối thiểu thì zoom tự kéo lên. Mỗi ván mới bắt đầu ở 100%. |
| FR-CAM-09 | Mọi thao tác chuột trên bản đồ (khung chọn, bấm đúp, đặt nhà, Attack-move, chuột phải) và khung camera trên minimap đổi tọa độ theo zoom; căn camera (`Space`, `H`, `Tab`, minimap) đặt điểm cần tới vào giữa vùng nhìn ở mọi mức zoom. |

### 4.5 Chọn và nhóm điều khiển (SEL)

| Mã | Yêu cầu |
| --- | --- |
| FR-SEL-01 | Kéo khung chuột trái chọn unit phe mình; giữ `Shift` để cộng thêm. Bấm đơn chọn một unit hoặc công trình. |
| FR-SEL-02 | Bấm đúp lên unit / công trình chọn mọi thứ cùng loại đang hiện trên màn hình. |
| FR-SEL-03 | Thú hoang không chọn được; unit / công trình của phe khác chỉ được "xem" (hiện thông tin), không ra lệnh. |
| FR-SEL-04 | `Ctrl+1..9` lưu lựa chọn thành nhóm (unit hoặc công trình); `1..9` gọi lại nhóm. Có thông báo số lượng đã lưu. |
| FR-SEL-05 | Trên HUD, bấm biểu tượng unit để chọn riêng unit đó; `Shift`+bấm để bỏ unit đó khỏi lựa chọn. |

### 4.6 Lệnh (CMD)

| Mã | Yêu cầu |
| --- | --- |
| FR-CMD-01 | **Chuột phải (lệnh thông minh)**, xét theo thứ tự thứ nằm dưới con trỏ: kẻ địch / thú → tấn công; công trình địch đã thấy → tấn công (FR-AI-14); nguồn tài nguyên → thợ khai thác, lính đi tới; móng của mình → thợ xây tiếp; kho của mình → thợ đang mang hàng mà kho nhận được thì nộp; chỗ trống → đi theo đội hình. Hiện dấu đánh dấu điểm đến 0.8 giây. |
| FR-CMD-02 | Chỉ chọn công trình mà chuột phải → không có tác dụng. |
| FR-CMD-03 | **Stop** (`S`): bỏ mọi lệnh, việc, chế độ chiến đấu và đứng lại. |
| FR-CMD-04 | **Hold** (`D`): đứng yên, chỉ đánh kẻ trong tầm đánh, không đuổi. |
| FR-CMD-05 | **Attack-move** (`A` rồi chuột trái): đi tới điểm, gặp kẻ địch thì đánh, hết lính thì phá công trình địch quanh đó, đánh xong đi tiếp. `Esc` / chuột phải huỷ chế độ chờ. |
| FR-CMD-06 | **Build** (`B`, cần chọn ít nhất một thợ): vào chế độ đặt nhà; phím `N/E/B/A/S/G/L/C/D` chọn loại; chuột trái đặt; chuột phải / `Esc` huỷ. |
| FR-CMD-07 | **Huấn luyện**: khi chọn công trình, `C` = Worker, `B` = đơn vị đánh gần, `A` = đơn vị đánh xa; lệnh vào hàng đợi của công trình được chọn có hàng đợi ngắn nhất. Không huấn luyện được thì báo lý do. |
| FR-CMD-08 | **Backspace**: huỷ móng đang chọn (hoàn tiền theo FR-BLD-07), nếu không có thì huỷ đơn vị cuối hàng đợi (hoàn đủ). |
| FR-CMD-09 | **Delete**: tiêu diệt ngay unit phe mình đang chọn; phá công trình đang chọn (công trình xong: hoàn tiền các đơn vị trong hàng đợi; móng: hoàn tiền như huỷ). |
| FR-CMD-10 | **Esc** trong ván lần lượt: đóng Settings → thoát đặt nhà → thoát Attack-move → thả chuột → về menu. |
| FR-CMD-11 | Các nút trên HUD gọi đúng hàm của phím tắt tương ứng. |

### 4.7 Di chuyển và tìm đường (MOVE)

| Mã | Yêu cầu |
| --- | --- |
| FR-MOVE-01 | Mọi yêu cầu tìm đường xếp hàng trong `pathQueue`. Mỗi tick phục vụ tối đa 16 yêu cầu hoặc 3000 nút A* (luôn phục vụ ít nhất 1). Yêu cầu cũ (vé `pathTicket` không khớp) bị bỏ qua. |
| FR-MOVE-02 | A* trên lưới ô, tính khoảng hở bằng kích thước unit (`kPathClearance` = 44 px); chỉ đi chéo khi cả hai ô kề cạnh đều đi được. Đích nằm trong vật cản thì kéo về ô đi được gần nhất. Không tới được thì trả đường "partial" tới điểm gần nhất. Đường được làm mượt bằng kiểm tra đường thẳng. |
| FR-MOVE-03 | Ra lệnh đi cho nhóm: tính các ô đội hình quanh điểm đích, gán ô cho unit theo tổng quãng đường (tối ưu khi ≤ 80 unit), dùng FlowField chung cho cả nhóm. |
| FR-MOVE-04 | Unit va nhau thì: nhớ kẻ chặn 2.5 giây, tìm đường vòng có coi unit khác là vật cản (bán kính quét 256 px, tối đa 24 vật cản); đường vòng dài quá 1.5 lần + 192 px thì bỏ. |
| FR-MOVE-05 | Tránh quá 6 lần trong một đợt thì "lách" (squeeze) 1.5 giây; kẹt lâu (5 giây, hoặc 0.8 giây khi đang giao chiến) thì cho đi xuyên (ghost) 0.8 giây. |
| FR-MOVE-06 | Giám sát tiến độ mỗi 0.5 giây: đi được dưới 30% quãng đường mong đợi nhiều lần liên tiếp thì tìm đường lại (tối đa 2 lần) rồi bỏ lệnh. Đã gần đích (≤ 80 px) và bị chặn thì coi như tới nơi. |
| FR-MOVE-07 | Đặt móng đè lên đường đi của unit thì unit tìm đường lại; unit bị kẹt trong móng được đẩy ra chỗ đứng được gần nhất (tối đa 5 ô). |

### 4.8 Chiến đấu (CBT)

| Mã | Yêu cầu |
| --- | --- |
| FR-CBT-01 | Unit vào tầm đánh khi **khoảng hở giữa hai hit box** ≤ tầm đánh. Chưa tới thì đuổi theo, tìm đường lại khi mục tiêu dịch quá nửa ô (tối đa 4 lần/giây). Với công trình thì đo từ thân unit tới cạnh công trình; lính đánh gần chia nhau các ô quanh công trình. |
| FR-CBT-02 | Mỗi đòn: vào trạng thái Attack, chờ tới khung trúng đòn (`attack.hit`) mới gây sát thương, hồi chiêu `cooldown` giây. |
| FR-CBT-03 | Đánh gần: sát thương áp ngay ở khung trúng đòn nếu mục tiêu còn trong tầm + 24 px (cho phép né khi mục tiêu chạy ra). Công trình thì phải còn đúng trong tầm. |
| FR-CBT-04 | Đánh xa (`projectile > 0`, ví dụ Archer): bắn đạn bay đuổi theo mục tiêu; sát thương khi đạn chạm hit box mục tiêu; đạn sống tối đa 4 giây. |
| FR-CBT-05 | **Phi lao của thợ**: thợ có `huntrange` và `huntprojectile` > 0 thì khi mục tiêu là thú hoang sẽ dừng ở tầm `max(range, huntrange)` (128 px) và ném phi lao bay 420 px/giây. Mục tiêu không phải thú (vd. Grunt) thì vẫn đánh gần. |
| FR-CBT-06 | Công thức sát thương: khiên hấp thụ trước; phần còn lại trừ giáp, **tối thiểu 1** máu mỗi đòn. HP về 0 thì chết, chạy hoạt ảnh chết rồi bị xoá. |
| FR-CBT-07 | Unit bị đánh ghi nhớ kẻ tấn công 4 giây (grudge). |
| FR-CBT-08 | **Thả diều (kite)**: unit đánh xa, sau khi bắn và còn ≥ 0.3 giây hồi chiêu, nếu có kẻ địch trong 100 px thì lùi tối đa 96 px theo đường thẳng đi được, miễn vẫn giữ mục tiêu trong tầm. |
| FR-CBT-09 | Thợ hoặc thú giết thú thì xác còn thịt; quân lính (Soldier, Archer, Grunt...) giết thú thì xác thối ngay, không để lại thức ăn. |

### 4.9 AI tự chọn mục tiêu (AI)

| Mã | Yêu cầu |
| --- | --- |
| FR-AI-01 | Unit rảnh quét kẻ địch trong bán kính `aggro` mỗi 0.2 giây và tự tấn công kẻ gần nhất. Unit có `aggro = 0` (thợ, nai, voi) không tự gây sự. |
| FR-AI-02 | Phe người chơi chỉ tự nhắm unit **đang hiện dưới sương mù**; phe địch và thú cần **đường nhìn** (không bị đá / cây / công trình che). |
| FR-AI-03 | Quân lính không tự tấn công thú hiền (nai, voi); có tự đánh sư tử. |
| FR-AI-04 | Bị đánh thì đánh trả kẻ tấn công nếu nó trong leash. Leash = `aggro × 1.5`; voi tối thiểu 384 px. Mục tiêu tự chọn ra ngoài leash thì bỏ. |
| FR-AI-05 | Quân địch bị đánh thì **gọi trợ giúp**: đồng đội rảnh trong 384 px quanh nạn nhân (và cách kẻ tấn công ≤ 576 px) cùng lao vào. |
| FR-AI-06 | Mục tiêu không tới được thì ghi nhớ và bỏ qua nó 4 giây. |
| FR-AI-07 | Quân địch / thú hết mục tiêu và đang xa "nhà" quá 40 px thì đi về nhà. Unit người chơi không bao giờ tự về. |
| FR-AI-08 | Hold: chỉ nhắm kẻ đã trong tầm đánh; mục tiêu ra ngoài tầm (khi không đang ra đòn) thì bỏ. |
| FR-AI-09 | Lệnh tấn công do người chơi ra (không phải tự chọn) không bị leash cắt. |
| FR-AI-10 | **Kịch bản nước**: phe địch có Townhall lúc bắt đầu và mọi đồng minh thì chơi theo `Data/ai/<Nước>.txt`, với vốn, giá, slot quân, đời và các loại đơn vị / công trình như người chơi. Nước của phe địch thứ nhất lấy từ `@nation` trong map, không có thì bốc ngẫu nhiên; nước đồng minh do người chơi chọn. |
| FR-AI-11 | Mỗi giây AI xét các nhiệm vụ đã tới giờ, dòng trên ưu tiên trước: `gather` (tỉ lệ chia thợ), `train`, `build` (tổng số cần có), `ageup`, `attack`. Thiếu tiền cho dòng trên thì để dành, dòng dưới chỉ tiêu phần còn dư. |
| FR-AI-12 | `attack N`: tới giờ và đủ N lính (ngoài `defenders`) thì kéo quân tới unit hoặc công trình gần nhất của đối thủ; chờ quá 2 phút thì một nửa cũng đi. Đợt còn từ 1/4 quân trở xuống thì rút. Hết kịch bản thì đánh lại mỗi `attackrepeat`. |
| FR-AI-13 | Đối thủ tới gần công trình địch dưới 9 ô thì lính đang ở nhà ra đánh. Móng đứng yên 45 giây thì bị huỷ và không đặt lại chỗ đó. |
| FR-AI-14 | **Đánh công trình**: chuột phải (hoặc `A` + chuột trái) lên công trình địch đã thấy thì unit đang chọn tới phá. Khi Attack-move, hết lính trong `aggro` thì tự đánh công trình trong `aggro`, thấy lính thì quay sang đánh lính. Đứng yên thì không tự đánh công trình. Tầm đánh đo tới cạnh công trình. Hết máu thì công trình biến mất, hàng đợi được hoàn tiền. |
| FR-AI-15 | **Hai phía**: người chơi và đồng minh một phía, các phe địch một phía. Cùng phía thì không đánh nhau; tài nguyên, slot quân và đời tính riêng từng phe. |
| FR-AI-16 | **Cân bằng kịch bản**: 8 kịch bản có sẵn được chỉnh cho tỉ lệ thắng mỗi nước khoảng 45-55% khi AI đấu 1 với 1 (1.120 trận trên map ngẫu nhiên Medium, sai số khoảng 3%). Chưa đo trận nhiều phe, map cỡ khác hoặc có người chơi. |

### 4.10 Thú hoang (WILD)

| Mã | Yêu cầu |
| --- | --- |
| FR-WILD-01 | Thú thuộc phe `Neutral`, không tính vào thắng thua, không chọn được. Chuột phải lên thú là lệnh săn. |
| FR-WILD-02 | **Nai** (`temper = flee`): không đánh ai. Bị đánh thì chạy 256 px về phía ngược kẻ tấn công (thử 7 góc lệch, rồi một nửa quãng). Có unit không phải thú hiền lại gần trong 160 px và nhìn thấy được thì sau 1.8–2.7 giây ngẫu nhiên, nếu unit đó vẫn trong 224 px, nai bỏ chạy. |
| FR-WILD-03 | **Sư tử** (`temper = normal`): tự săn mọi unit không phải thú hiền của mọi phe, và săn cả nai; không đụng voi và sư tử khác. Sau mỗi lần cắn (và khi bắt đầu nhắm mục tiêu) đặt hẹn giờ 1.8–3.6 giây; hết giờ thì nhìn quanh trong tầm `vision`: con mồi còn thấy thì săn tiếp, thấy con khác thì chuyển, không thấy ai thì **đứng lại tại chỗ** (không về chỗ sinh). Trong lúc săn, leash thường không áp dụng. |
| FR-WILD-04 | **Voi** (`temper = defend`): không tự gây sự, bị đánh thì phản đòn và đuổi xa (leash ≥ 384 px). Không nhớ chỗ sinh ra; khi đang đuổi, cứ mỗi 2.1–2.7 giây lấy chỗ đang đứng làm điểm trở về. Hết mục tiêu thì về điểm đó (chưa đánh dấu lần nào thì đứng yên). |
| FR-WILD-05 | Thú chết (trừ trường hợp FR-CBT-09) để lại **xác** 1×1 ô chứa `food` thức ăn, đặt ở ô trống gần nhất trong bán kính 3 ô, không đè unit và không bịt lối hẹp (ô không được cắt vành 8 ô xung quanh thành hai phần đi được). Không có chỗ thì mất thịt. |
| FR-WILD-06 | Xác hao `decay` thức ăn mỗi giây (0.5), hết thì biến mất và trả ô. |
| FR-WILD-07 | Thợ giết thú và đang rảnh thì tự chuyển sang xẻ thịt xác đó. |

### 4.11 Kinh tế (ECO)

| Mã | Yêu cầu |
| --- | --- |
| FR-ECO-01 | Bốn loại tài nguyên mỗi phe: vàng, gỗ, thức ăn, đá. |
| FR-ECO-02 | Nguồn: mỏ vàng 2×2 (mặc định 1500), mỏ đá 2×2 (1500), cây gỗ 1×1 (100), cây quả 1×1 (60 thức ăn), xác thú 1×1 (thịt). |
| FR-ECO-03 | Thợ khai thác với tốc độ cơ bản: vàng 3/giây, gỗ 2/giây, thức ăn 4/giây, đá 3/giây, nhân `buildspeed/100`. Mang tối đa `carry` (10) mỗi chuyến. |
| FR-ECO-04 | Thợ phân biệt 5 loại hàng: vàng, gỗ, đá, **quả** (từ cây quả) và **thịt** (từ xác thú). |
| FR-ECO-05 | Kho nhận theo loại: Townhall nhận tất cả; Storage Pit nhận vàng, gỗ, thịt; Granary nhận quả. Thợ đầy hàng thì về **kho gần nhất đã xây xong nhận được loại hàng đó**. Không có kho phù hợp thì giữ hàng và đứng chờ. |
| FR-ECO-06 | Nguồn đang khai thác cạn thì thợ tự tìm nguồn **cùng loại hàng** (thịt tìm xác khác, quả tìm cây quả khác) trong bán kính 8 ô; không có thì nộp nốt hàng rồi nghỉ. |
| FR-ECO-07 | Thợ đang mang hàng loại A được lệnh khai thác loại B thì bỏ hàng đang mang. |
| FR-ECO-08 | Không tới được nguồn / kho: thử lại sau 0.5 giây; hỏng 3 lần (hoặc 12 lần bị unit chặn) thì bỏ việc. |
| FR-ECO-09 | Supply dùng = tổng `supply` unit còn sống + unit trong hàng đợi. Supply tối đa = tổng `supply` công trình đã xây xong. Thanh trên chuyển đỏ khi đầy. |

### 4.12 Xây dựng (BLD)

| Mã | Yêu cầu |
| --- | --- |
| FR-BLD-01 | Chín loại công trình (chỉ số ở mục 6.2). Phím chọn khi đặt: Townhall `N`, House `E`, Barracks `B`, Archery `A`, Storage Pit `S`, Granary `G`, Stable `L`, Government Center `C`, Dock `D` (theo thứ tự trong `Data/buildings.txt`). |
| FR-BLD-02 | Kiểm tra đặt móng theo thứ tự: loại hợp lệ → trong bản đồ → (nếu có sương mù) mọi ô đã khám phá → địa hình đi được → không bị chiếm → không có unit phe khác (đang thấy được) đứng đè → **điều kiện tiên quyết** → **đủ tài nguyên**. |
| FR-BLD-03 | Điều kiện tiên quyết (`requires`): phe phải có sẵn công trình đó **đã xây xong**. Barracks và Archery cần Storage Pit. Thiếu thì báo "Requires a Storage Pit". Công trình đặt sẵn trong file map bỏ qua điều kiện này. |
| FR-BLD-04 | Chi phí trả bằng vàng (`cost`) và gỗ (`wood`), trừ ngay khi đặt móng. Thiếu thì báo "Not enough gold" / "Not enough wood" và không trừ gì. |
| FR-BLD-05 | Móng bắt đầu với 10% HP; thợ tới cạnh móng và xây: tiến độ mỗi tick += `dt × buildspeed/100 / buildtime`. Nhiều thợ cộng dồn. Xong thì đủ HP. |
| FR-BLD-06 | Chỉ công trình đã xây xong mới cấp supply, mới huấn luyện, mới làm kho, mới tính là điều kiện tiên quyết. |
| FR-BLD-07 | Huỷ móng khi tiến độ ≤ 9%: hoàn 75% cả vàng lẫn gỗ (làm tròn xuống); quá 9% thì không hoàn. Thông báo ghi rõ ví dụ "(90 wood refunded)". |
| FR-BLD-08 | Bóng mờ khi đặt nhà: ô xanh đặt được, đỏ không; khung và dòng chữ đỏ ghi lý do. Thẻ lệnh làm mờ loại nhà chưa đủ điều kiện hoặc tài nguyên, ghi giá dạng `120w [S]`. Nhà của đời sau không hiện trong thẻ lệnh và phím của nó không có tác dụng cho tới khi lên đời. |
| FR-BLD-09 | **Dock** (`D`, `shore = 1`): nền phải có ít nhất một ô nước **và** ít nhất một ô đất liền hoặc núi; được đè lên nước và núi. Sai thì báo "Must be built where water meets land". Quanh nền phải có ít nhất một ô đi được để thợ tới xây, không thì báo "Workers cannot reach this spot". Phá Dock thì địa hình trở lại như cũ. Huấn luyện Warship. |

### 4.13 Huấn luyện (PROD)

| Mã | Yêu cầu |
| --- | --- |
| FR-PROD-01 | Công trình đã xây xong huấn luyện các loại trong `produces`. Hàng đợi tối đa 5. |
| FR-PROD-02 | Vào hàng đợi là trừ vàng / gỗ / thức ăn và giữ slot supply ngay. Lỗi trả về: chưa xong, không sản xuất được, hàng đầy, thiếu vàng / gỗ / thức ăn, thiếu supply. |
| FR-PROD-03 | Mỗi lần chỉ huấn luyện đơn vị đầu hàng, mất `traintime` giây. |
| FR-PROD-04 | Đơn vị ra ở ô viền quanh công trình, ô trống gần điểm nằm 2 ô dưới công trình nhất, rồi đứng yên tại đó chờ lệnh. Unit địch huấn luyện ra nhớ chỗ ra làm nhà. |
| FR-PROD-06 | **Warship** (`naval = 1`, `length = 2`): thuyền bắn xa, 120 HP, giáp 1, sát thương 9, tầm 128 px (kém Archer 0.5 ô = 32 px), 100 gỗ, đóng 20 giây ở Dock bằng phím `A`. Thân rộng 1, dài 2 lần một lính thường, nằm dọc theo hướng đi; không xoay khi bắn. Tầm đánh, va chạm, chọn bằng chuột và trúng đạn đều tính theo thân thuyền. Ra ở ô nước cạnh Dock; cạnh Dock không có nước thì báo "No water next to this building". |
| FR-PROD-07 | Thuyền chỉ đi trên ô nước không bị chiếm và dùng bộ tìm đường riêng `ShipPathfinder` (A* 8 hướng); lệnh tới đất liền thì tới ô nước gần nhất đi được. Nhóm lẫn lính và thuyền được chia thành hai đội hình. Thuyền và lính bộ không cản nhau. |
| FR-PROD-05 | Huỷ đơn vị trong hàng đợi hoàn đủ tiền; công trình bị phá thì hoàn tiền mọi đơn vị trong hàng đợi. |

### 4.14 Tầm nhìn và sương mù (FOG)

| Mã | Yêu cầu |
| --- | --- |
| FR-FOG-01 | Sương mù bật mặc định, chỉ áp dụng cho phe người chơi (dùng chung tầm nhìn với đồng minh); AI địch không bị che. Bật / tắt bằng `F` khi đang ở chế độ debug. |
| FR-FOG-02 | Ba trạng thái mỗi ô: chưa khám phá (đen), đã khám phá (mờ, không thấy unit địch, vẫn thấy công trình địch đã từng thấy), đang thấy. |
| FR-FOG-03 | Mỗi tick: ô đang thấy về "đã khám phá", rồi mỗi unit / công trình phe mình làm lộ các ô trong bán kính `vision` (tối thiểu 1 ô) **có đường nhìn** từ tâm nguồn tới tâm ô. Công trình không tự che chính nó. |
| FR-FOG-04 | Đường nhìn duyệt ô theo DDA; ô xuất phát và ô đích không bao giờ chặn; đường đi đúng qua góc chung của hai ô chặn đứng chéo nhau thì bị chặn, chỉ một ô chặn thì đường lướt qua góc được. |
| FR-FOG-05 | **Luôn thấy 1 ô quanh mình**: 8 ô kề ô đang đứng luôn có đường nhìn, kể cả ô chéo nằm sau khe giữa hai cây / đá đứng chéo sát nhau. |
| FR-FOG-06 | Unit địch chỉ hiện khi ô của nó đang thấy; công trình địch hiện khi đã từng thấy ít nhất một ô của nó. |
| FR-FOG-07 | **Trận kết thúc thì bỏ sương mù**: toàn bộ bản đồ hiện ra; chơi lại thì sương mù tự bật lại. |
| FR-FOG-08 | Số lượng thức ăn trên xác thú chỉ hiện khi ô của xác đang thấy; trong sương mù vẫn vẽ xác nhưng không có số. Cỡ chữ cố định theo pixel màn hình và hiện ở mọi mức zoom, kể cả nhỏ nhất. |

### 4.15 Cảnh báo bị tấn công (ALR)

| Mã | Yêu cầu |
| --- | --- |
| FR-ALR-01 | Unit / công trình phe mình bị phe khác (kể cả thú) gây sát thương thì tạo cảnh báo. Cảnh báo trong 384 px gộp làm một. Tối đa 8 cảnh báo, mỗi cái sống 5 giây. |
| FR-ALR-02 | Hiện: dòng chữ đỏ nhấp nháy 3 giây, chấm đỏ nháy chu kỳ 1 giây trên minimap, vòng đỏ tại chỗ nếu trên màn hình, mũi tên ở mép màn hình nếu ngoài màn hình. |
| FR-ALR-03 | `Tab` đưa camera tới cảnh báo mới nhất. |

### 4.16 Thắng thua (END)

| Mã | Yêu cầu |
| --- | --- |
| FR-END-01 | **Thắng**: phía địch có unit lúc bắt đầu và giờ mọi phe địch đều không còn unit sống nào, cũng không còn công trình đã xây xong huấn luyện được quân. |
| FR-END-02 | **Thua**: phe mình (không tính đồng minh) không còn unit sống và không còn công trình đã xây xong huấn luyện được quân. |
| FR-END-03 | **Đầu hàng**: nút "Accept defeat" trong Settings kết thúc trận với kết quả thua ngay, dừng đồng hồ, đóng Settings. Trận đã xong thì nút xám, bấm không có tác dụng. |
| FR-END-04 | Kết thúc trận: hiện màn kết quả, đồng hồ dừng ở `matchEndTick`, bỏ sương mù, `R` để chơi lại. |
| FR-END-05 | Thú hoang không tính vào thắng thua. |

### 4.17 Debug (DBG)

| Mã | Yêu cầu |
| --- | --- |
| FR-DBG-01 | `\` bật / tắt chế độ debug: hiện thêm thông tin (FPS, trạng thái sương mù, mức zoom, đường đi, hit box...). |
| FR-DBG-02 | Trong debug, `F` bật / tắt sương mù và hiện thông báo. |

---

## 5. Logic và thuật toán chi tiết

### 5.1 Bước thời gian và nội suy

- `kTickRate = 30`, `kTickDt = 1/30 s`. Tối đa 5 tick mỗi khung; dư quá thì bỏ phần thừa (game chậm lại thay vì "nổ" vòng lặp).
- Vị trí vẽ = `prev + (cur - prev) × renderAlpha`.
- FPS đo bằng thời gian thật mỗi cửa sổ 0.5 giây.

### 5.2 Máy trạng thái unit

```text
            có đường đi                 mục tiêu trong tầm & hết hồi chiêu
  ┌──────┐ ───────────► ┌──────┐ ───────────────────────────────► ┌────────┐
  │ Idle │              │ Walk │                                   │ Attack │
  └──────┘ ◄─────────── └──────┘ ◄─────────────────────────────── └────────┘
      ▲      hết đường              hết hoạt ảnh tấn công               │
      │                                                                 │ khung trúng đòn: gây sát thương / bắn
      └──────────────────────── HP = 0 (từ mọi trạng thái) ──► Dead ──► bị xoá khi hết hoạt ảnh
```

Hoạt ảnh mặc định: Idle 4 khung / 4 fps, Walk 6 / 10, Attack 5 / 10 (trúng ở khung 3), Dead 4 / 6. Mỗi loại unit đổi được trong `Data/units.txt`.

### 5.3 Việc của thợ (`Work.cpp`)

```text
Gather:
  [đi tới nguồn] ──tới nơi──► [khai thác: cộng dồn rate×dt, lấy phần nguyên]
        ▲                         │ đầy / nguồn cạn & đang mang / đổi loại
        │                         ▼
        └──nộp xong── [về kho nhận được loại hàng] ──chưa có kho──► đứng chờ
Build:
  [đi tới móng] ──tới nơi──► [xây] ──xong──► hết việc
```

- "Tới nơi" = khoảng hở giữa hộp unit và khối ô ≤ 4 px.
- Điểm đứng làm việc: ô đi được quanh khối ô, chấm điểm theo khoảng cách + 2 ô cho mỗi unit đang đứng hoặc đang đi tới đó (tránh dồn cục).
- Chọn kho: `FindNearestDepot(team, x, y, cargo)` lọc kho đã xong, cùng phe, `accepts & cargo ≠ 0`, lấy khoảng cách tới khối ô nhỏ nhất.
- Loại hàng = `CargoBit(carryKind, carryMeat)`: vàng 1, gỗ 2, quả 4, đá 8, thịt 16.

### 5.4 Chọn mục tiêu (`AutoAcquireTarget`)

Thứ tự trong mỗi tick cho một unit:

1. Xử lý cờ gọi trợ giúp (quân địch).
2. Unit chạy trốn (nai): bị đánh thì chạy; không thì xử lý giật mình (FR-WILD-02).
3. Sư tử: hẹn giờ nhìn quanh (FR-WILD-03); đang săn thì dừng ở đây.
4. Kiểm tra mục tiêu hiện tại (unit hoặc công trình): chết / bị phá → bỏ; tự chọn và ra ngoài leash → bỏ; Hold và ngoài tầm → bỏ.
5. Voi: cập nhật điểm trở về (FR-WILD-04).
6. Còn mục tiêu → xong; riêng khi đang tự phá công trình mà có lính đối phương trong aggro thì chuyển sang đánh lính. Đang Attack-move xong một trận → đi tiếp tới đích.
7. Unit người chơi đang có lệnh đi / việc → không tự chọn.
8. Có kẻ vừa đánh mình và còn trong leash → đánh trả.
9. Hết hẹn quét (0.2 giây) → quét kẻ gần nhất trong aggro (Hold: chỉ trong tầm đánh). Không có ai mà đang Attack-move → công trình đối phương gần nhất trong aggro.
10. Không có ai, là AI, có nhà, đang xa nhà > 40 px → về nhà.

Hàm `IsPrey(hunter, o)`: thú tính "normal" săn được thú tính "flee"; ngoài ra phải khác phe và `o` không phải thú hiền.

### 5.5 Đường nhìn (`Sight.cpp`)

- Toạ độ chia cho cạnh ô, kẹp trong bản đồ; ô ngoài bản đồ coi là chặn.
- Ô đích cách ô xuất phát ≤ 1 theo cả hai trục → luôn thấy.
- Duyệt DDA (Amanatides–Woo). Khi `tMaxX ≈ tMaxY` (đi đúng qua góc) và cả hai ô kề cạnh đều chặn → bị chặn. Gặp ô chặn trước khi tới đích → bị chặn.
- Tham số `IgnoreRect` để công trình không tự che tầm nhìn của nó.
- Tính chất (có test): đối xứng giữa hai tâm ô.

### 5.6 Hàng đợi tìm đường

- `RequestPath` tăng `pathTicket`, đặt `pathPending`, đẩy yêu cầu vào cuối hàng đợi.
- Yêu cầu "tránh unit" (sau va chạm): lần 1 coi mọi unit gần là vật cản; partial / rỗng thì thử lại chỉ với unit đứng yên; vẫn hỏng, hoặc đường vòng quá dài, thì đánh dấu thất bại để logic di chuyển chuyển sang lách / xuyên.
- Mục đích yêu cầu: `Move`, `Chase`, `Unstick`. `Chase` bị huỷ nếu lúc phục vụ đã trong tầm đánh.

### 5.7 Sinh bản đồ ngẫu nhiên (`MapGen.cpp`)

1. Rải nước, đá, sa mạc, đất theo tỉ lệ (kiểu Lakes có thêm sông).
2. Gán nhãn vùng đi được (liên thông 4 hướng); lấp vùng < 10 ô; nối các vùng còn lại vào vùng gần nhất bằng BFS đục lối 1 ô đất.
3. Chọn góc căn cứ, đặt Townhall 3×3 và 3 thợ; đặt căn cứ địch (Townhall, 3 thợ, 2 Soldier) ở góc đối diện.
4. Đặt mỏ vàng (một mỏ gần căn cứ), mỏ đá (một mỏ cách căn cứ 5–11 ô, ưu tiên cạnh đá), rừng, cây quả, thú (nai 5–12 ô từ căn cứ, sư tử / voi ở xa). Mỗi vật thể chỉ được đặt nếu bản đồ vẫn liên thông.
5. Ghi tài nguyên ban đầu, trả thống kê (`MapGenStats`).

### 5.8 Hằng số điều chỉnh chính

| Hằng số | Giá trị | File |
| --- | --- | --- |
| `kTickRate` | 30 | `Common.h` |
| `kSquareSize` / `kHitBoxSize` | 40 / 24 px | `Common.h` |
| `kPathClearance` | 44 px | `Common.h` |
| `kMaxPathRequestsPerTick` / `kPathNodeBudgetPerTick` | 16 / 3000 | `Common.h` |
| `kScanInterval` | 0.2 s | `game/Ai.h` |
| `kLeashFactor` | 1.5 | `game/Ai.h` |
| `kCallForHelpRadius` | 384 px | `game/Ai.h` |
| `kUnreachableMemory` | 4 s | `game/Ai.h` |
| `kKiteTriggerGap` / `kKiteStep` | 100 / 96 px | `game/Ai.h` |
| `kGatherPerSecond` / gỗ / thức ăn / đá | 3 / 2 / 4 / 3 | `game/Economy.h` |
| `kAutoMineRadius` | 512 px (8 ô) | `game/Economy.h` |
| `kCancelRefundRatio` / `kCancelRefundMaxPercent` | 0.75 / 9% | `game/Economy.h` |
| `kMaxQueueLength` | 5 | `game/Economy.h` |
| `kFleeDistance` | 256 px | `game/Wildlife.h` |
| `kSpookRadius` / `kSpookKeepRadius` | 160 / 224 px | `game/Wildlife.h` |
| `kSpookDelayMin..Max` | 1.8–2.7 s | `game/Wildlife.h` |
| `kDefendLeash` | 384 px | `game/Wildlife.h` |
| `kHomeMarkMin..Max` (voi) | 2.1–2.7 s | `game/Wildlife.h` |
| `kHuntCheckMin..Max` (sư tử) | 1.8–3.6 s | `game/Wildlife.h` |
| `kAlertLifetime` / `kAlertMergeRadius` | 5 s / 384 px | `game/Alerts.h` |
| `kProjectileMaxLife` | 4 s | `game/Projectile.h` |
| `kHudHeaderHeight` / `kHudPanelHeight` | 32 / 132 px | `game/Hud.h` |
| `kMinMapGenSide` / `kMaxMapGenSide` | 16 / 256 ô mỗi chiều (chỉ cho map ngẫu nhiên) | `MapGen.h` |
| `Camera::kMinZoom` / `kMaxZoom` | 0.35 / 2.0 | `camera/camera.h` |
| `Camera::kWheelZoomStep` | 1.15 mỗi nấc | `camera/camera.h` |
| `kLodSimpleZoom` / `kLodMinimalZoom` | 0.8 / 0.5 | `Common.h` |

---

## 6. Dữ liệu và định dạng file

Cả ba loại file đều là văn bản; dòng bắt đầu bằng `#` là ghi chú.

### 6.1 `Data/units.txt`

Mỗi loại bắt đầu bằng `[Ten]`, theo sau là `khoá = giá trị`. Khoá trùng trong một loại, giá trị sai kiểu hoặc ngoài khoảng → báo lỗi kèm số dòng và giữ bảng cũ.

| Khoá | Ý nghĩa | Mặc định |
| --- | --- | --- |
| `hp`, `armor`, `shield` | Máu, giáp, khiên | 100, 1, 0 |
| `damage`, `cooldown`, `range` | Sát thương, hồi chiêu (s), tầm đánh (px, tính từ mép hit box) | 10, 1.0, 20 |
| `speed`, `aggro`, `vision`, `hitbox` | Tốc độ (px/s), bán kính tự đánh, tầm nhìn, cạnh hit box | 300, 192, 320, 24 |
| `projectile` | Tốc độ đạn; 0 = đánh gần | 0 |
| `huntrange`, `huntprojectile` | Tầm và tốc độ phi lao khi săn thú; 0 = không có | 0, 0 |
| `cost`, `woodcost`, `foodcost` | Giá vàng / gỗ / thức ăn khi huấn luyện | 0, 0, 0 |
| `supply`, `traintime` | Slot quân, thời gian huấn luyện (s) | 1, 10 |
| `buildspeed`, `carry` | Tốc độ xây / khai thác (100 = chuẩn), sức mang | 0, 10 |
| `food`, `decay` | Thức ăn để lại khi chết, tốc độ thối (thú) | 0, 0 |
| `temper` | `normal` / `flee` / `defend` | `normal` |
| `color` | Màu thân `R, G, B` | màu phe |
| `<state>.frames/.fps/.hit` | Hoạt ảnh `idle`, `walk`, `attack`, `dead` | xem 5.2 |

**Chỉ số hiện hành** (file đi kèm):

| Loại | HP | Giáp | Sát thương | Hồi chiêu | Tầm | Tốc độ | Aggro | Đặc biệt | Giá |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Soldier | 100 | 1 | 10 | 1.0 | 18 | 150 | 192 | | 3g 30f 30w |
| Grunt | 120 | 1 | 8 | 1.2 | 20 | 123 | 192 | quân địch | 3g 30f 30w |
| Worker | 60 | 0 | 4 | 1.5 | 15 | 123 | 0 | thợ; phi lao 128 px / 420 px/s | 3g 30f |
| Archer | 70 | 0 | 9 | 1.4 | 160 | 100 | 224 | tên 510 px/s, vision 352 | 3g 30f 30w |
| Deer | 40 | 0 | 0 | | | 102 | 0 | flee, 250 thức ăn | |
| Lion | 90 | 0 | 10 | 1.0 | 20 | 210 | 192 | normal, 100 thức ăn | |
| Elephant | 400 | 2 | 25 | 2.0 | 20 | 90 | 0 | defend, 500 thức ăn | |

Bảng dựng sẵn trong code (`UnitTypeTable::LoadBuiltInDefaults`) chỉ dùng khi file lỗi; một số chỉ số (tốc độ, giá Grunt) khác file.

### 6.2 `Data/buildings.txt`

| Khoá | Ý nghĩa |
| --- | --- |
| `title` | Tên hiển thị, được có khoảng trắng (tên `[...]` thì không) |
| `width`, `height` | Kích thước theo ô (1..8) |
| `hp`, `armor` | Máu, giáp |
| `cost`, `wood` | Giá vàng, giá gỗ khi đặt móng |
| `buildtime` | Giây để một thợ `buildspeed 100` xây xong |
| `supply` | Slot quân cấp thêm khi xây xong |
| `dropoff = 1` | Kho nhận mọi loại hàng |
| `accepts` | Kho nhận một số loại: `gold`, `wood`, `stone`, `fruit`, `meat`, `food` (= fruit + meat), `all` |
| `requires` | Danh sách công trình phải có sẵn (đã xây xong) |
| `shore = 1` | Nhà ven bờ: theo luật đặt FR-BLD-09 |
| `produces` | Danh sách loại đơn vị huấn luyện được |

**Chỉ số hiện hành**:

| Loại | Ô | HP | Giáp | Giá | Xây (s) | Supply | Kho nhận | Cần có | Huấn luyện | Phím |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Townhall | 3×3 | 900 | 5 | 200 gỗ | 40 | +10 | tất cả | | Worker | N |
| House | 1×1 | 300 | 3 | 35 gỗ | 20 | +8 | | | | E |
| Barracks | 3×3 | 500 | 1 | 150 vàng | 30 | | | Storage Pit | Soldier | B |
| Archery | 3×3 | 450 | 3 | 150 vàng | 30 | | | Storage Pit | Archer | A |
| Storage Pit | 2×2 | 350 | 1 | 120 gỗ | 25 | | vàng, gỗ, thịt | | | S |
| Granary | 2×2 | 350 | 1 | 120 gỗ | 25 | | quả | | | G |
| Dock | 2×2 | 350 | 1 | 100 gỗ | 30 | | | | Warship | D |

Thứ tự các loại trong file quyết định phím tắt (`kBuildingHotkeys` trong `game/Commands.h`). Test đảm bảo file và bảng dựng sẵn khớp nhau về giá, kho, điều kiện, tên hiển thị và thứ tự.

### 6.3 File bản đồ `Maps/*.txt`

| Lệnh | Ý nghĩa |
| --- | --- |
| `@spawn <cột> <hàng> [Loại]` | Unit phe mình (mặc định Soldier) |
| `@nation <Nước>` | Nước của phe địch thứ nhất (tên file trong `Data/ai/`) |
| `@enemy <cột> <hàng> [Loại]` | Unit địch (mặc định Grunt) |
| `@animal <cột> <hàng> <Loại>` | Thú hoang (Deer / Lion / Elephant) |
| `@gold`, `@food`, `@wood`, `@stone <số>` | Tài nguyên ban đầu của phe mình |
| `@mine <cột> <hàng> [lượng]` | Mỏ vàng 2×2, góc trên-trái |
| `@quarry <cột> <hàng> [lượng]` | Mỏ đá 2×2 |
| `@tree`, `@fruit <cột> <hàng> [lượng]` | Cây gỗ / cây quả 1×1 |
| `@building <Loại> <cột> <hàng> [player\|enemy]` | Công trình đã xây xong |

Toạ độ unit là số thực theo ô (`2.5` = giữa ô 2); toạ độ khối ô là số nguyên. Sau các lệnh là lưới mã địa hình, mỗi hàng một dòng, các mã cách nhau bằng dấu cách.

Map có sẵn: `Default` (24×18), `Map01` (24×15), `Map02` (28×18, thử tìm đường), `Map03` (32×23, kinh tế), `Map04` (36×24, rừng, vườn quả, sa mạc, có căn cứ địch nước Greek). Map03 và Map04 cho 300 vàng, 200 thức ăn, 200 gỗ.

---

## 7. Giao diện người dùng

### 7.1 Bố cục trong ván

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│ ■Food 200 ■Wood 200 ■Gold 300 ■Stone 0 ■Supply 4/10   [ 01:23 ]  [Stats][Settings] │  thanh trên 32 px
├──────────────────────────────────────────────────────────────────────────────┤
│                                                                              │
│                              vùng bản đồ                                     │
│                                                                              │
├──────────┬──────────────────────────────────────────────┬────────────────────┤
│ minimap  │ thông tin: chân dung, HP, chỉ số, trạng thái │ thẻ lệnh 3×3       │  bảng dưới 132 px
│ (≤176px) │ hoặc biểu tượng nhiều unit / hàng đợi        │                    │
└──────────┴──────────────────────────────────────────────┴────────────────────┘
```

- **Thanh trên**: tài nguyên (Supply đỏ khi đầy), đồng hồ trận ở giữa (`mm:ss`, quá 1 giờ thì `h:mm:ss`, dừng khi hết trận), nút Stats và Settings (mở cái này thì đóng cái kia).
- **Bảng Stats**: Map's size (`cột x hàng`), Your units (còn sống / lúc đầu), Workers, Army, Enemy units, Buildings (đã xong, kèm "(+n building)" nếu có móng), Supply, nước của mình kèm điểm mạnh, số unit của từng đồng minh, số phe địch còn lại.
- **Bảng Settings**: thanh trượt Scroll speed, nút "Accept defeat". Bấm vào chỗ trống trong bảng không làm gì.
- **Thông tin**: một unit → chân dung, HP, sát thương, tầm, hồi chiêu, trạng thái ("Chopping", "Delivering wood"...); nhiều unit → lưới biểu tượng; công trình → tiến độ xây và gợi ý huỷ, hoặc vai trò ("Supply +8", "Drop-off: wood, meat"), danh sách huấn luyện, hàng đợi; nguồn tài nguyên → loại và lượng còn; xác thú → tốc độ thối; thú → tốc độ và lượng thức ăn.
- **Thẻ lệnh**: unit → Attack [A], Stop [S], Hold [D], Build [B] (nếu có thợ); đang đặt nhà → 6 loại nhà + Cancel [Esc]; công trình → các đơn vị huấn luyện được.
- **Nhóm điều khiển**: nút nhóm đã lưu (`n:số lượng`), bấm để gọi.
- **Minimap**: địa hình, sương mù, chấm unit (màu theo phe), công trình, nguồn tài nguyên (vàng, đá, cây, quả khác màu), khung camera, cảnh báo. Bấm / kéo chuột trái để đưa camera; chuột phải để ra lệnh tới điểm đó.
- **Banner chế độ**: "BUILD ..." hoặc "ATTACK-MOVE ..." dưới thanh trên.
- **Thông báo**: dòng chữ 2.5 giây cho lỗi và sự kiện.

### 7.2 Hình vẽ thực thể

Mọi thứ vẽ bằng hình chữ nhật và đường thẳng:

- Unit: thân màu phe (thú có màu riêng và viền), "mắt" chỉ hướng; Walk nhún, Idle thở, Attack lao tới (đánh gần, có vệt chém) hoặc giật lùi (đánh xa). Archer có cung; thợ ném phi lao có cây lao giơ trên tay trước khi ném. Đang mang hàng thì có ô vàng nhỏ; Hold có dấu xanh.
- Công trình: khối màu phe, kho có dấu vàng ở góc, móng mờ kèm thanh tiến độ, thanh hàng đợi huấn luyện.
- Nguồn tài nguyên: mỏ vàng, mỏ đá, cây gỗ, cây quả, xác thú; nhỏ dần theo lượng còn.
- Thanh máu hiện khi bị thương hoặc đang chọn. Riêng unit địch không tự hiện thanh máu, kể cả khi bị thương; bấm vào nó (khi không chọn gì của phe mình) thì hiện thanh máu và bảng thông tin.

**Mức chi tiết theo zoom (LOD, `LodForZoom` trong `Common.h`):**

| Mức | Zoom | Cách vẽ |
| --- | --- | --- |
| Full | ≥ 80% | Đầy đủ như trên. |
| Simple | 50% đến dưới 80% | Bỏ bóng đổ, tên công trình, chữ debug trên thực thể, phi lao giơ trên tay. |
| Minimal | < 50% | Unit, công trình, tài nguyên là khối màu phẳng (màu phe hoặc màu loại tài nguyên); vật đang chọn có viền trắng và thanh máu; ẩn tên đang bay. |

Ở mọi mức: chỉ vẽ unit, công trình, tài nguyên nằm trong vùng nhìn; ô địa hình liền nhau cùng loại vẽ thành một hình chữ nhật (trừ chế độ debug, để còn lưới ô). Vòng loe / mũi tên cảnh báo, số thức ăn trên xác thú, HUD và con trỏ không co giãn theo zoom; chữ trên bản đồ (bóng mờ đặt nhà, chữ debug) thì co giãn theo.

---

## 8. Yêu cầu phi chức năng

| Mã | Yêu cầu |
| --- | --- |
| NFR-01 | **Hiệu năng**: ngân sách tìm đường mỗi tick (16 yêu cầu / 3000 nút) để lệnh cho nhiều unit không làm khựng; sinh map đủ nhanh để bấm START không thấy trễ (bản Debug: Huge 96×144 khoảng 0,2 s, Gigantic 128×192 khoảng 0,4 s); khi vẽ chỉ duyệt thực thể trong vùng nhìn, gộp ô địa hình cùng loại và giảm chi tiết theo zoom (LOD). |
| NFR-02 | **Ổn định thời gian**: mô phỏng bước cố định; khung hình chậm không làm logic nhảy quá 5 tick. |
| NFR-03 | **Tái lập**: sinh map xác định theo seed; RNG của ván có seed cố định nên test lặp lại được. |
| NFR-04 | **Kiểm thử được**: logic, HUD, minimap, lệnh không cần cửa sổ; `RenderGame(nullptr, ...)` chạy được trong test. |
| NFR-05 | **An toàn tham chiếu**: không giữ con trỏ thực thể qua tick; mọi tra cứu qua `EntityId`. |
| NFR-06 | **Dữ liệu sửa được không cần biên dịch**: chỉ số đơn vị, công trình, bản đồ nằm ở file văn bản; lỗi dữ liệu không làm sập game. |
| NFR-07 | **Mã nguồn**: C++17, không cảnh báo ở mức `/W4` (MSVC), mã nguồn UTF-8. |

---

## 9. Kiểm thử

GoogleTest, mỗi file `tests/*.cpp` là một chương trình. Chạy từ thư mục gốc dự án hoặc thư mục build (cần `Maps/`, `Data/`).

| Bộ test | Số test | Phạm vi |
| --- | --- | --- |
| `AiPlayerTests` | 38 | Đọc kịch bản nước, phe địch phát triển / lên đời / tấn công, xây lại Townhall, thắng thua, đồng minh, nhiều phe địch, điểm mạnh từng nước |
| `AiTests` | 110 | Tự chọn mục tiêu, leash, Hold, Attack-move, gọi trợ giúp, về nhà |
| `AlertTests` | 41 | Cảnh báo: gộp, hết hạn, mũi tên mép màn hình, `Tab` |
| `AnimationTests` | 17 | Thời điểm trúng đòn, kết thúc hoạt ảnh |
| `CombatTests` | 112 | Lệnh chiến đấu, hit box, kite, tránh nhau, gọi trợ giúp |
| `EconomyTests` | 93 | Dữ liệu, map, thợ, kho theo loại hàng, chi phí gỗ, điều kiện xây, huấn luyện |
| `FogTests` | 56 | Sương mù, đặt móng dưới sương, so với oracle brute-force |
| `MapGenTests` | 24 | Liên thông, xác định theo seed, unit đi thật trên map sinh ra |
| `MenuTests` | 11 | Menu, hộp thoại tuỳ chọn map, màn hình chọn quân |
| `PathingTests` | 24 | A*, FlowField, đi qua khe hẹp, về nhà |
| `SiegeTests` | 10 | Đánh công trình: chuột phải, Attack-move, sương mù, cảnh báo, thuyền, luật thắng |
| `SightTests` | 25 | Đường nhìn, khe chéo, đối xứng |
| `UiTests` | 286 | HUD, Stats, Settings, đầu hàng, phím tắt, chọn, nhóm, minimap, zoom camera và LOD (`CameraZoom.*`) |
| `WildlifeTests` | 41 | Nai, sư tử, voi, xác thú, phi lao |
| `StressTest` | 1 | Mô phỏng nhiều ván ngẫu nhiên (`StressTest [số_ván] [seed]`) |

Tổng: **889 test**; **6 test đang hỏng** từ trước đợt zoom / LOD (hỏng cả ở commit `9844f90`): `PathingTest.FightRegression`, `BuildingData.ShippedDataFilesAreConsistent`, `WorldInit.EveryShippedMapHasTwoEnemyArchersAtTheirOwnSpots`, `WorldInit.Map03IsPlayable`, `MapGen.HasAllTerrainTypesAndTheRequestedObjects`, `WildlifeData.ShippedFileHasTheThreeAnimalsLikeTheBuiltIns`. Đã chạy thật bằng MSVC 2022 + Ninja + `ctest`. Các bộ stress chỉnh số kịch bản bằng biến môi trường: `FOG_STRESS_SCENARIOS`, `COMBAT_STRESS_SCENARIOS`, `UI_STRESS_SCENARIOS`, `ALERT_STRESS_SCENARIOS`, `ECONOMY_STRESS_SCENARIOS`, `MAPGEN_SEEDS`.

---

## 10. Giới hạn hiện tại

- Phe địch thứ nhất chỉ phát triển trên map có Townhall địch (map ngẫu nhiên, Map04); map khác quân của phe này chỉ đứng gác, đuổi và về, còn các phe địch thêm vẫn có căn cứ và phát triển.
- Đồng minh tự chơi, chưa ra lệnh hay chia tài nguyên được. AI không khai thác đá, không mở căn cứ thứ hai, không săn voi / sư tử.
- Công trình bị hỏng chưa sửa chữa được. Công trình địch trong sương mù vẽ theo trạng thái hiện tại nên bị phá lúc khuất thì biến mất ngay.
- Đá khai thác được và hiện trên HUD nhưng chưa dùng để trả giá thứ gì.
- Sa mạc đi lại và xây như cỏ, chưa làm chậm.
- Phím tắt chọn nhà gắn theo thứ tự loại trong file dữ liệu.
- Không có âm thanh, sprite, lưu / tải ván, chơi mạng.
- Zoom nhảy theo nấc (chưa mượt), chưa lưu trong Settings; phím zoom viết cứng trong `main.cpp`. Hình vẽ khi zoom (đường 1 px và chữ ở zoom lẻ) chưa được xem bằng mắt.
- `README.md` mục "Giới hạn hiện tại" còn ghi gỗ / thức ăn chưa dùng để trả giá: thông tin này đã cũ.

---

## 11. Phụ lục

### 11.1 Bảng phím tắt trong ván

| Phím | Tác dụng |
| --- | --- |
| Mũi tên / chuột ở mép | Cuộn camera |
| `Space` (giữ) | Camera bám nhóm đang chọn |
| `Tab` | Camera tới cảnh báo mới nhất |
| Lăn chuột | Zoom quanh con trỏ |
| `=` / `+` , `-` | Phóng to / thu nhỏ quanh giữa vùng nhìn |
| `0` | Zoom về 100% |
| `H` | Chọn Townhall kế tiếp |
| `A` | Attack-move (khi chọn unit); huấn luyện đơn vị đánh xa (khi chọn công trình); chọn Archery (khi đặt nhà) |
| `S` | Stop; chọn Storage Pit (khi đặt nhà) |
| `D` | Hold position; chọn Dock (khi đặt nhà) |
| `B` | Vào / thoát chế độ đặt nhà; huấn luyện đơn vị đánh gần (khi chọn công trình); chọn Barracks (khi đặt nhà) |
| `C` | Huấn luyện Worker (khi chọn công trình) |
| `N` / `E` / `G` | Chọn Townhall / House / Granary (khi đặt nhà) |
| `1`..`9` | Gọi nhóm điều khiển |
| `Ctrl` + `1`..`9` | Lưu nhóm điều khiển |
| `Backspace` | Huỷ móng hoặc đơn vị cuối hàng đợi |
| `Delete` | Tiêu diệt unit / phá công trình đang chọn |
| `R` | Chơi lại (khi trận đã kết thúc) |
| `Esc` | Thoát từng lớp: Settings → đặt nhà → Attack-move → thả chuột → menu |
| `\` | Bật / tắt debug |
| `F` (debug) | Bật / tắt sương mù |

Thứ tự ưu tiên khi bấm phím: phím chọn nhà (khi đang đặt) → phím huấn luyện (khi chọn công trình, không giữ `Ctrl`) → các phím lệnh còn lại.

### 11.2 Ánh xạ yêu cầu → mã nguồn

| Nhóm yêu cầu | File chính |
| --- | --- |
| MENU | `main.cpp`, `ui/Menu.cpp` |
| MAP | `TileMap.cpp`, `MapGen.cpp` |
| WORLD, END | `game/World.cpp`, `game/TeamBases.cpp` |
| CAM | `camera/camera.cpp`, `game/Game.cpp` (`HandleZoomWheel`, `HandleZoomKey`), `game/Minimap.cpp`, `main.cpp` |
| SEL | `game/Selection.cpp` |
| CMD | `game/Commands.cpp`, `game/Orders.cpp`, `main.cpp` |
| MOVE | `Pathfinder.cpp`, `FlowField.cpp`, `game/PathService.cpp`, `game/Movement.cpp`, `game/Formation.cpp` |
| CBT | `entity/Unit.cpp`, `game/Simulation.cpp`, `game/Projectile.cpp`, `entity/Entity.cpp` |
| AI | `game/Ai.cpp` (từng unit), `game/AiPlayer.cpp` (phe địch, đồng minh), `game/AiScript.cpp` (kịch bản nước), `entity/NationBonus.cpp` (điểm mạnh), `entity/Team.h` (quan hệ giữa các phe) |
| WILD | `game/Wildlife.cpp` |
| ECO | `game/Economy.cpp`, `game/Work.cpp` |
| BLD | `game/Construction.cpp`, `entity/BuildingType.cpp` |
| PROD | `game/Production.cpp` |
| FOG | `Sight.cpp`, `game/Fog.cpp` |
| ALR | `game/Alerts.cpp` |
| UI | `game/Hud.cpp`, `game/Render.cpp`, `game/Minimap.cpp`; LOD: `Common.h`, `Render` của `entity/Unit.cpp`, `entity/Building.cpp`, `entity/ResourceNode.cpp` |
