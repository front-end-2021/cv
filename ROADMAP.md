# MiniRTS — Lộ trình hoàn thiện & tiến độ

_Cập nhật: 29/11/2026. Đối chiếu trực tiếp với code hiện tại (SDL3 + C++17, 2D)._

**Cách đọc:** `[x]` đã xong · `[ ]` chưa làm · ✅ xong hết · 🟡 làm một phần · ⬜ chưa bắt đầu.
Các số "x/y" đếm mục nhỏ trong từng bước, **không phản ánh khối lượng công việc** (một mục như "Fog of war" nặng hơn nhiều so với "Pause").

## Tổng quan

| | Nội dung | Trạng thái | Tiến độ |
|---|---|:---:|:---:|
| 1 | Sprite 2D + trạng thái Idle / Walk / Attack | 🟡 | 0/4 |
| 5 | Giao diện & tầm nhìn | 🟡 | 7/8 |
| 6 | AI, luật chơi & đóng gói | 🟡 | 2/10 |

---

## Bước 1 — Sprite 2D + Idle / Walk / Attack 🟡 (5/9)

- [ ] Nạp PNG (SDL3_image hoặc stb_image) và bật `SDL_SCALEMODE_NEAREST` nếu là pixel art
- [ ] Vẽ bằng `SDL_RenderTexture` theo `frame`/hàng, lật ngang cho Left/Right
- [ ] Neo sprite ở chân nhân vật, chỉnh kích thước sprite so với hitbox 40px
- [ ] Khai báo clip (số khung, fps, hitFrame) trong file dữ liệu — hiện hard-code trong `kClips` (`entity/Animation.h`). Có thể gộp vào `Data/units.txt` theo từng loại đơn vị

> Muốn thay sprite thật: chỉ cần sửa thân hàm `Unit::Render` (đã có ghi chú trong code); nhớ dùng `RenderX/RenderY(alpha)` làm vị trí vẽ. Cần có art và chốt layout sprite sheet trước.

## Bước 5 — Giao diện & tầm nhìn 🟡 (7/8)

- [x] HUD đầy đủ: tài nguyên, bảng thông tin unit, nút lệnh — `game/Hud.*`.
- [x] Ctrl+số lưu/gọi nhóm — nhóm 1–9 (`kControlGroupCount`).
- [x] Shift+click thêm vào vùng chọn — giữ Shift lúc bấm chuột trái
- [x] Double-click chọn cùng loại
- [x] Minimap
- [x] Thông báo bị tấn công
- [x] Fog of war
- [ ] Tileset thật + autotile ở rìa cỏ/nước (hiện vẽ ô màu phẳng)

## Bước 6 — AI, luật chơi & đóng gói 🟡 (2/10)

- [ ] AI địch: build order đơn giản — _hạ tầng đã sẵn sàng và dùng chung hai phe: vàng/slot quân theo `Team`, `PlaceBuilding`, `EnqueueUnit`, `OrderGather` đều nhận phe, không gắn với người chơi_
- [ ] AI địch: đợt tấn công theo timer
- [x] AI địch: phòng thủ khi bị đánh (tự phát hiện, đánh trả, bỏ cuộc khi bị kéo quá xa, về chỗ cũ)
- [ ] Tạm dừng
- [ ] Chọn tốc độ game — _nay làm được bằng cách nhân `frameDt` trước khi dồn vào bộ tích lũy tick_
- [ ] Âm thanh (SDL3 audio)
- [ ] Save/load
- [ ] Cài đặt
- [x] Map có điểm xuất phát, kẻ địch và loại đơn vị (`@spawn`, `@enemy`, `@target` là tên cũ vẫn dùng được)
- [ ] Map có header đầy đủ: tên, số người chơi, mỏ tài nguyên — _mỏ (`@mine`), vàng (`@gold`) và công trình (`@building`) đã có; còn thiếu tên và số người chơi_

---

## Cấu trúc mã nguồn hiện tại

```
main.cpp            vòng đời SDL + nhận sự kiện (302 dòng)
Common.h            Waypoint, EntityId, hằng số chung (kSquareSize, kTickRate, kMineTiles...)
Tile.h  TileMap.*   địa hình, đọc file map, khả năng đi được, lớp "ô bị chiếm" bởi công trình/mỏ
DataParse.h         hàm đọc số/bool chặt chẽ dùng chung cho Data/*.txt và Maps/*.txt
Pathfinder.*        A* trên TileMap + làm mượt đường + tìm điểm gần đích nhất
FlowField.*         tìm đường chung cho cả nhóm (Dijkstra ngược, dừng sớm)
Path.h  PathGrid.h  danh sách mốc lấy ở đầu O(1) · luật đi 8 hướng dùng chung A*/FlowField
Utils.* camera/     tiện ích, camera
entity/             Entity (id, vị trí, HP) · Unit (state machine, lệnh, việc của thợ) · UnitType (đọc Data/units.txt)
                    Building · BuildingType (đọc Data/buildings.txt) · ResourceNode (mỏ) · Footprint (hình chữ nhật theo ô)
                    Animation.h · Team.h
game/               GameState (units theo ID) · World (dựng ván, xóa xác, thắng/thua)
                    Simulation (1 tick cố định) · Ai · Orders · Formation (gán slot) · Selection
                    Movement (đi + va chạm) · PathService/PathRequest (hàng đợi tìm đường)
                    Economy (vàng, slot quân) · Construction (đặt/hủy công trình, đẩy lính, tính lại đường)
                    Production (hàng đợi sản xuất, điểm tập kết) · Work (thợ: đào, nộp kho, xây)
                    Commands (chế độ đặt nhà, chế độ chờ chọn điểm Attack-move, phím tắt B/S/H/A, Ctrl+số...; không phụ thuộc SDL)
                    Hud (bố cục bảng đáy, bấm nút lệnh/ô lính/ô hàng đợi/nhóm, vẽ HUD; phần logic không phụ thuộc SDL)
                    Selection (chọn thay thế/cộng thêm bằng Shift, bấm đúp chọn cùng loại, nhóm điều khiển)
                    Minimap (bản đồ thu nhỏ trong bảng đáy: khung, đổi tọa độ, bấm/kéo/chuột phải, chia địa hình, vẽ; phần logic không phụ thuộc SDL)
                    Fog (sương mù chiến trường: ba trạng thái mỗi ô, tính tầm nhìn mỗi tick, truy vấn thấy / khuất; không phụ thuộc SDL)
                    Alerts (thông báo bị tấn công: gộp theo vùng, già theo tick, phím Tab nhảy tới chỗ bị đánh, hình học mũi tên chỉ hướng; không phụ thuộc SDL)
                    Game (vòng bước cố định + nội suy) · Render
ui/Menu.*           màn chọn map
tests/              PathingTests.cpp · AiTests.cpp · StressTest.cpp · EconomyTests.cpp · CombatTests.cpp · UiTests.cpp · AlertTests.cpp · FogTests.cpp (cmake -DMINIRTS_BUILD_TESTS=ON)
Data/units.txt      chỉ số các loại đơn vị      Data/buildings.txt   chỉ số các loại công trình
Maps/*.txt          bản đồ (Map03.txt: thử kinh tế)
```

## Giới hạn & nợ kỹ thuật đã biết

1. **Lệnh của người chơi áp dụng ngay khi nhận sự kiện chuột**, chưa xếp hàng theo tick. Cần thêm hàng đợi lệnh nếu sau này làm replay hoặc multiplayer.
2. **Con trỏ `Unit*` chỉ dùng tạm trong một hàm** (từ `FindUnit`, `AddUnit`, `FindEnemyAt`...). Thêm/xóa đơn vị làm chúng mất hiệu lực; cần lưu lâu dài thì lưu `EntityId`.
3. **Va chạm**: lính đứng yên luôn nhường hoàn toàn cho lính đang đi, nên với nhóm đông (từ ~24 lính) một số lính đã vào đúng chỗ bị lính đến sau đẩy lệch khỏi vị trí đội hình (đo trên bản đồ trống: lệch trung bình 7–9 px, tối đa 40–80 px) và không tự quay lại. Thử cho lính đang đi nhường một phần: không cải thiện đáng kể mà làm kẹt nhiều hơn nên giữ nguyên. (Ngoại lệ có chủ ý: lính đang Hold position được tính như lính đang đi, nhường một nửa; lính Hold bị đẩy lệch thì cũng không tự quay lại chốt.) Quét va chạm vẫn O(n²) mỗi tick (đủ cho vài trăm lính; cần lưới băm không gian nếu nhiều hơn). Đã bỏ `std::floor` khi đẩy: không còn lệch dần về góc trên-trái.
4. **Kẻ địch không "gọi đồng bọn"**: chỉ xông vào khi chính nó tới tầm phát hiện. Đánh trả cũng bỏ qua kẻ đứng quá 288px, nên lính tầm xa có thể bắn từ xa mà địch không phản ứng.
5. Chọn quân và bấm chuột dùng **vị trí logic**, lệch tối đa 1 tick (≤ 10px với lính chạy nhanh) so với hình vẽ nội suy.
6. Dưới khoảng **6 FPS**, game chạy chậm lại thay vì bù tick (chặn 5 tick/khung để tránh "vòng xoáy chết").
7. Phím **R** chơi lại ngay giữa ván, không hỏi xác nhận.
8. **Chưa build thử trên SDL3 thật** (kể cả `CMakeLists.txt` mới có thêm tùy chọn test). Kiểm tra bằng SDL giả + AddressSanitizer/UBSan: 147 kiểm tra trong `tests/` đạt, cộng 2.000 ván stress ngẫu nhiên ngoài bộ test (khoảng 49.000 lính: 0 lần đè tường, 0 lệnh chạy mãi không dừng). Hình vẽ tạm và cảm giác điều khiển cần xem bằng mắt khi chạy thật, đặc biệt là `Map02.txt`. Bước 2 được kiểm theo cách tương tự (SDL giả + GoogleTest rút gọn + ASan/UBSan, vì môi trường làm việc không có cmake/SDL3/GoogleTest): `AiTests` 90, `CombatTests` 79, `EconomyTests` 28, `PathingTests` 22 test và `StressTest` đều đạt; `main.cpp`/`ui/Menu.cpp` chỉ được biên dịch kiểm tra, **`CMakeLists.txt` (target `CombatTests` mới thêm) chưa được chạy thử**.
9. **Đường đi chỉ biết địa hình, không biết lính khác.** Lính tránh nhau cục bộ lúc đang đi (đẩy/né), nên hai đoàn ngược chiều qua một khe 1 ô mất lâu hơn bản cũ (12 lính: ~8 giây so với ~4 giây, vì bản cũ cho lính xuyên qua nhau). Chưa có luồng giao thông, chưa có "xếp hàng chờ" có chủ đích.
10. **Mốc trung gian được bỏ qua sớm** (trong 1 hitbox, nếu nhìn thấy mốc kế tiếp) và lính kẹt gần đích thì dừng tại chỗ: vị trí cuối có thể lệch tới ~2 ô so với vị trí đội hình khi đám đông chen chúc. Các hằng số (`kWaypointReach`, `kArriveSlack`, `kStuckWindow`...) nằm đầu `game/Movement.cpp`.
11. **Hàng đợi tìm đường chưa gộp yêu cầu giống nhau** (nhiều lính đuổi cùng một mục tiêu vẫn mỗi lính một lần A\*) và chưa ưu tiên (lệnh của người chơi vẫn xếp cùng hàng với đuổi theo của AI). Ngân sách `kMaxPathRequestsPerTick` / `kPathNodeBudgetPerTick` đặt ở `Common.h`.
12. Cân bằng: 6 lính đánh 3 địch thắng không mất ai (~9 giây); chỉnh trong `Data/units.txt` hoặc thêm dòng `@enemy`.

13. **Công trình chưa bị tấn công được.** Lính không nhắm / đánh công trình hay mỏ, nên công trình của hai phe là bất tử và điều kiện thắng chỉ tính lính địch (công trình địch còn đứng vẫn thắng). `Building` đã có máu/giáp (`TakeDamage` của `Entity`) nên khi làm thì chủ yếu là mở rộng `FindEnemyAt`/`FindNearestFoe`/`UpdateUnit` sang `Building`, rồi gọi `DestroyBuilding` (đã có, hoàn tiền hàng đợi) khi máu về 0.
14. **Lệnh xây/huấn luyện/đặt nhà áp dụng ngay khi nhận sự kiện** (như mục 1), chưa xếp hàng theo tick. Đặt móng còn đẩy lính đi tức thời (dịch tối đa ~5 ô, không có hoạt ảnh tránh ra).
15. **Chỉ một loại tài nguyên (vàng)** và mọi mỏ đều 2x2 (`kMineTiles`); số thợ đào cùng một mỏ không bị giới hạn. Thêm loại tài nguyên thứ hai cần: enum loại, kho vàng thành mảng, `WorkJob` biết loại đang mang.
16. **Hủy công trình xây dở luôn hoàn 75%** bất kể tiến độ; hủy công trình đã xong chưa có (chỉ `DestroyBuilding` dành cho code, dùng khi công trình bị phá). Người chơi chưa thể phá công trình của mình.
17. **Hằng số kinh tế** (`kGatherPerSecond`, `kWorkReach`, `kMaxQueueLength`, `kJobMaxFailures`, `kJobRetryDelay`...) nằm đầu `game/Economy.h`; giá, thời gian, slot nằm ở `Data/*.txt`. Chưa cân bằng theo cảm giác chơi: thợ đào ~155 vàng/phút, Townhall cấp 10 slot nên map thử hết slot sau 2 đơn vị và buộc phải xây House.
18. **Thợ gặp việc không làm được thì lặng lẽ rảnh** (không có đường tới mỏ/công trình sau 3 lần thử, hoặc hết mỏ gần đó): chưa có thông báo/âm thanh nào cho người chơi biết.
19. **Chưa xem bằng mắt bản vẽ mới** (công trình, mỏ, bóng mờ xanh/đỏ, HUD kinh tế, điểm tập kết): `Render.cpp` và `main.cpp` mới chỉ được biên dịch kiểm tra với SDL giả; logic bên dưới thì đã có test. Cần chạy thật `Maps/Map03.txt` để chỉnh màu/kích thước chữ. Cùng ghi chú cho phần vẽ mới của bước 2: ô xanh lam của Hold, dấu (x) đỏ và con trỏ chữ thập của Attack-move (test chỉ chạy `RenderGame` với renderer rỗng để chắc không lỗi/crash, không kiểm hình). Bảng gợi ý phím `A/S/H` của bước 2 đã được thay bằng HUD mới (mục 21).

20. **Giới hạn của Stop / Hold / Attack-move** (bước 2): (a) Attack-move chọn mục tiêu gần nhất trong `AggroRange` (192px), chưa ưu tiên theo loại (lính trước thợ, mối đe dọa trước...) và không phụ thuộc `Vision` (chỉ sương mù loại kẻ địch đang khuất khỏi lựa chọn, mục 24); (b) chưa đánh được công trình (mục 13); (c) lính bị kéo đi đánh giữa đường rồi tiếp tục tới vị trí đội hình **riêng của mình**, không tự dàn lại hàng; (d) Stop không xóa mối thù `lastAttackerId` (4 giây) nên lính vừa bị đánh có thể quay lại đánh trả ngay sau Stop; (e) chưa có xếp hàng lệnh (Shift+lệnh; Shift hiện chỉ dùng để cộng thêm vào vùng chọn); Stop/Hold/Attack-move đã có nút bấm trên HUD nhưng chưa có nút Move/Patrol (đi vẫn bằng chuột phải); (f) Attack-move cũng gửi cả thợ đi cùng (thợ `aggro = 0` nên chỉ đi, không đánh, và mất việc đang làm); (g) như mục 1, lệnh áp dụng ngay khi nhận sự kiện phím/chuột.

21. **HUD, nhóm điều khiển và Shift+click (bước 5)** — đã làm nhưng còn các giới hạn: (a) **HUD mới chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả** (chữ thay bằng DejaVu Sans Mono cách 8px/ký tự, không phải font gỡ lỗi thật của SDL): kiểm được bố cục, màu, chữ không tràn khỏi ô ở cửa sổ 800x600 và 640x480, nhưng chưa thấy chạy thật; chữ font gỡ lỗi nhỏ (8px) và không phóng to được, chưa có icon/chân dung thật (ô vuông màu + chữ cái đầu của loại); (b) nhóm điều khiển chỉ chứa **lính**, không chứa công trình; (c) **phím số nhập nhằng** khi đang chọn công trình huấn luyện được (xem mục Ctrl+số ở bước 5): phím 1..k huấn luyện, gọi nhóm trùng số đó phải bấm nút nhóm trên HUD; (d) chưa có `Shift+số` (thêm nhóm vào vùng chọn) và chưa có bấm đúp số để đưa camera tới nhóm (phím `Space` đưa camera tới vùng chọn như cũ); (e) Shift + bấm là **đảo chọn** (không chỉ thêm), xem mục Shift+click ở bước 5; (f) bảng thông tin chỉ cho thứ phe ta đang chọn: chưa bấm vào kẻ địch / mỏ để xem thông tin; (g) lưới ô lính chỉ hiện tối đa 3 hàng (cửa sổ 1280px: 3 x 28 ô, vì minimap chiếm bên trái bảng), phần còn lại ghi "+N not shown" và chỉ chọn được bằng khung chọn / nhóm; (h) `Ctrl+số` bắt `SDL_KMOD_CTRL`; trên macOS Ctrl+số do hệ điều hành giữ cho việc chuyển màn hình nên có thể cần thêm `SDL_KMOD_GUI`; (i) bảng đáy phủ 132px dưới cùng và nuốt chuột; camera đã chừa chỗ cho nó, nhưng cuộn camera bằng chuột ở mép cửa sổ vẫn chạy khi con trỏ nằm trên bảng (mép dưới cửa sổ nằm trong bảng), trừ khi con trỏ đang nằm trên minimap hoặc đang kéo minimap; (j) **`main.cpp` (Shift qua `SDL_GetModState`, Ctrl qua `event->key.mod`, `SDL_GetWindowSize`) chỉ được biên dịch kiểm tra với SDL giả; target `UiTests` trong `CMakeLists.txt` chưa được chạy qua cmake**. Phần còn lại được kiểm bằng SDL giả + GoogleTest rút gọn + ASan/UBSan như mục 8: `UiTests` 146 (trừ 1 test cũ đã hỏng từ trước, xem mục 22), `AiTests` 90, `CombatTests` 79, `EconomyTests` 28, `PathingTests` 22 test và `StressTest` đều đạt.
22. **Double-click và minimap (bước 5)** — đã làm nhưng còn các giới hạn: (a) bấm đúp dựa vào `SDL_MouseButtonEvent::clicks` do SDL tính (ngưỡng thời gian và khoảng cách do SDL / hệ điều hành quyết định, chỉnh được bằng `SDL_HINT_MOUSE_DOUBLE_CLICK_TIME` / `_RADIUS`); lần bấm 1 chạy như bấm thường nên vùng chọn có một nhịp chỉ còn 1 lính rồi mới mở rộng; (b) "trên màn hình" = cửa sổ trừ bảng đáy (`camera.bottomInset`), lính nhô một phần vẫn tính, thanh chữ Gold/Supply ở trên không bị trừ; chưa có Ctrl + bấm đúp (chọn cùng loại trên cả bản đồ); (c) minimap nằm gọn trong bảng đáy (hộp tối đa 176 x 116px, cao bằng ruột bảng) nên bản đồ lớn bị vẽ khá nhỏ, chưa có phóng to / thu nhỏ; chấm lính và công trình / mỏ nhỏ được vẽ tối thiểu 3px nên có thể lệch tới ±1,5px so với vị trí thật; (d) sương mù và nháy khi bị tấn công đã làm (mục 23 và 24); (e) minimap tự thu nhỏ khi cửa sổ hẹp để bảng thông tin giữ tối thiểu 180px và ẩn hẳn khi không đủ chỗ (hộp dưới 48px, ví dụ cửa sổ 320px) hoặc bản đồ quá dẹt (cạnh ngắn dưới 8px); bảng thông tin hẹp hơn trước đúng bằng phần minimap chiếm, nên chữ bị cắt sớm hơn ở cửa sổ hẹp; (f) chuột phải trên minimap ra lệnh qua `IssueSmartOrder` tại điểm thế giới tương ứng; 1px minimap ≈ 11–12px thế giới nên bấm trúng chấm địch vẫn tấn công được nhưng chọn mục tiêu nằm sát nhau sẽ khó; chưa có kéo chuột phải để xoay đội hình, chưa có Shift + bấm trên minimap; (g) việc kéo minimap kết thúc bằng sự kiện nhả chuột trái (`main.cpp`; thả chuột bằng `Esc` cũng dừng kéo): nếu hệ điều hành không gửi sự kiện nhả (mất focus giữa lúc kéo) thì camera còn bám chuột tới lần nhả kế tiếp; (h) cũng như mục 21(a) và (j): hình minimap chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả (Map02, Map03 ở 1280x720 và 640x480), `main.cpp` (`event->button.clicks`, `HandleHudRightClick`, `EndMinimapDrag`) chỉ được biên dịch kiểm tra, và `CMakeLists.txt` (thêm `game/Minimap.*` vào thư viện lõi) chưa được chạy qua cmake.
22. **Double-click và minimap (bước 5)** — đã làm nhưng còn các giới hạn: (a) bấm đúp dựa vào `SDL_MouseButtonEvent::clicks` do SDL tính (ngưỡng thời gian và khoảng cách do SDL / hệ điều hành quyết định, chỉnh được bằng `SDL_HINT_MOUSE_DOUBLE_CLICK_TIME` / `_RADIUS`); lần bấm 1 chạy như bấm thường nên vùng chọn có một nhịp chỉ còn 1 lính rồi mới mở rộng; (b) "trên màn hình" = cửa sổ trừ bảng đáy (`camera.bottomInset`), lính nhô một phần vẫn tính, thanh chữ Gold/Supply ở trên không bị trừ; chưa có Ctrl + bấm đúp (chọn cùng loại trên cả bản đồ); (c) minimap nằm gọn trong bảng đáy (hộp tối đa 176 x 116px, cao bằng ruột bảng) nên bản đồ lớn bị vẽ khá nhỏ, chưa có phóng to / thu nhỏ; chấm lính và công trình / mỏ nhỏ được vẽ tối thiểu 3px nên có thể lệch tới ±1,5px so với vị trí thật; (d) chưa có sương mù (chưa có fog of war) và chưa nháy khi bị tấn công (mục Thông báo bị tấn công); (e) minimap tự thu nhỏ khi cửa sổ hẹp để bảng thông tin giữ tối thiểu 180px và ẩn hẳn khi không đủ chỗ (hộp dưới 48px, ví dụ cửa sổ 320px) hoặc bản đồ quá dẹt (cạnh ngắn dưới 8px); bảng thông tin hẹp hơn trước đúng bằng phần minimap chiếm, nên chữ bị cắt sớm hơn ở cửa sổ hẹp; (f) chuột phải trên minimap ra lệnh qua `IssueSmartOrder` tại điểm thế giới tương ứng; 1px minimap ≈ 11–12px thế giới nên bấm trúng chấm địch vẫn tấn công được nhưng chọn mục tiêu nằm sát nhau sẽ khó; chưa có kéo chuột phải để xoay đội hình, chưa có Shift + bấm trên minimap; (g) việc kéo minimap kết thúc bằng sự kiện nhả chuột trái (`main.cpp`; thả chuột bằng `Esc` cũng dừng kéo): nếu hệ điều hành không gửi sự kiện nhả (mất focus giữa lúc kéo) thì camera còn bám chuột tới lần nhả kế tiếp; (h) cũng như mục 21(a) và (j): hình minimap chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả (Map02, Map03 ở 1280x720 và 640x480), `main.cpp` (`event->button.clicks`, `HandleHudRightClick`, `EndMinimapDrag`) chỉ được biên dịch kiểm tra, và `CMakeLists.txt` (thêm `game/Minimap.*` vào thư viện lõi) chưa được chạy qua cmake.
23. **Thông báo bị tấn công (bước 5)** — đã làm nhưng còn các giới hạn: (a) mới chỉ lính bị đánh mới báo (công trình chưa bị tấn công được, mục 13); khi làm xong phải gọi `RegisterAttackAlert(g, x, y, true)` ở chỗ công trình nhận sát thương (cạnh `TakeDamage`); (b) chưa có âm thanh (cả dự án chưa có hệ thống âm thanh); (c) dòng chữ chỉ nói "units" / "building", chưa nói loại hay số lượng; các hằng số (sống 5 giây, gộp trong 384px, chữ 3 giây, tối đa 8 cảnh báo) ở đầu `game/Alerts.h`, chưa chỉnh theo cảm giác chơi; (d) cảnh báo tính cả đòn bắn từ kẻ đứng ngoài tầm nhìn của phe ta (không phụ thuộc sương mù); (e) phím Tab nhảy tới chỗ bị đánh gần nhất, chưa xoay vòng qua nhiều cảnh báo; (f) cảnh báo và dòng chữ đếm theo tick mô phỏng chứ không theo khung hình, nên sẽ đứng yên cùng game nếu sau này có tạm dừng; (g) hình vẽ (dòng chữ, vòng loe, mũi tên ở mép, ping minimap) mới chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả (Map03 ở 1280x720 và 640x480; chữ thay bằng DejaVu Sans Mono), `main.cpp` (phím Tab) chỉ được biên dịch kiểm tra (`-fsyntax-only` với SDL giả mở rộng), và `CMakeLists.txt` (thêm `game/Alerts.*`, `game/Fog.*` vào thư viện lõi và hai target `AlertTests`, `FogTests`) chưa được chạy qua cmake.
24. **Fog of war (bước 5)** — đã làm nhưng còn các giới hạn: (a) tầm nhìn là hình tròn tính theo tâm ô, **không bị tường / nước / đá che** (chưa có line-of-sight) và mép sương mù là các bậc thang theo ô, chưa làm mờ mép; (b) công trình dùng `Entity::Vision` mặc định (320px) vì `Data/buildings.txt` chưa có khóa `vision`; `Detection` vẫn chưa dùng (chưa có lính tàng hình); (c) công trình địch "được nhớ" chỉ là cờ đã-từng-thấy và được vẽ ở trạng thái HIỆN TẠI chứ không phải ảnh chụp lần thấy cuối: khi làm mục 13 (công trình bị phá) hoặc AI biết xây, công trình địch bị phá / mới xây lúc khuất sẽ biến mất / hiện ra ngay — cần lưu ảnh chụp lúc đó; (d) chỉ PHE TA bị sương mù, AI địch thấy hết (vô hại hiện giờ vì nó chỉ phản ứng trong `aggro`); bộ đếm "Enemy x/y" ở góc trên vẫn lộ số lính địch còn sống; (e) đặt công trình vẫn được trên ô chưa khám phá (luật đặt nhà không xét sương mù) và đường đi (A*, FlowField) biết cả bản đồ, nên lệnh đi tới vùng tối vẫn tìm đường bình thường; (f) lính đang đuổi một mục tiêu bước vào vùng khuất vẫn đuổi tiếp theo ID, và vẫn đánh trả kẻ đánh mình từ ngoài tầm nhìn (qua `lastAttackerId`); (g) `UpdateFog` chạy MỖI TICK với chi phí O(số ô + số nguồn x diện tích tầm nhìn), chưa tối ưu (cập nhật thưa / chỉ ô thay đổi), chưa đo trên bản đồ rất lớn; (h) bật lại sương mù bằng F giữ phần đã khám phá nhưng đoạn đường đi lúc đang tắt không được tính là đã khám phá; (i) trên minimap, bản đồ lớn (ô nhỏ hơn 1 pixel) lấy mẫu mỗi `stride` ô nên mép sương mù có thể lệch tới một ô lấy mẫu; (j) như mục 23(g): hình vẽ (lớp phủ đen / mờ, lính và công trình địch bị ẩn, công trình được nhớ, mỏ ẩn, minimap) mới chỉ xem qua ảnh dựng từ SDL giả (Map03: đầu ván, sau khi đi, trí nhớ công trình, cửa sổ 640x480), `main.cpp` (bật sương mù, phím F) chỉ được biên dịch kiểm tra, `CMakeLists.txt` chưa chạy qua cmake. Kiểm tra bằng SDL giả + GoogleTest rút gọn + ASan/UBSan như mục 8: `AlertTests` 39, `FogTests` 36, và các bộ cũ vẫn đạt nguyên (`AiTests` 90, `CombatTests` 79, `EconomyTests` 28, `UiTests` 146, `PathingTests` 22, `StressTest`).

## Đề xuất thứ tự tiếp theo

1. **Chạy thử trên SDL3 thật** (build, xem `Maps/Map03.txt`: chọn thợ, bấm `B` hoặc nút Build, đặt Barracks, huấn luyện lính bằng phím số hoặc nút Train, lưu nhóm bằng Ctrl+số, Shift+click thêm lính, bấm đúp một lính, bấm / kéo / chuột phải trên minimap, đi lính vào vùng tối rồi để địch đánh (sương mù mở dần, dòng cảnh báo + vòng nháy + phím `Tab`; bật debug `\` rồi `F` để tắt sương mù), cho thợ đào mỏ ở xa, đặt nhà chặn đường lính đang đi) và chỉnh các hằng số đi lại + kinh tế theo cảm giác.
1. **Chạy thử trên SDL3 thật** (build, xem `Maps/Map03.txt`: chọn thợ, bấm `B` hoặc nút Build, đặt Barracks, huấn luyện lính bằng phím số hoặc nút Train, lưu nhóm bằng Ctrl+số, Shift+click thêm lính, bấm đúp một lính, bấm / kéo / chuột phải trên minimap, cho thợ đào mỏ ở xa, đặt nhà chặn đường lính đang đi) và chỉnh các hằng số đi lại + kinh tế theo cảm giác.
2. **Cho lính tấn công công trình** (mục 13): cần để công trình địch có ý nghĩa và để người chơi mất được căn cứ. Rẻ vì `DestroyBuilding`, máu và giáp của công trình đã có. Khi làm nhớ gọi `RegisterAttackAlert(..., true)` (mục 23) và lưu ảnh chụp công trình địch trong sương mù (mục 24c).
2. **Cho lính tấn công công trình** (mục 13): cần để công trình địch có ý nghĩa và để người chơi mất được căn cứ. Rẻ vì `DestroyBuilding`, máu và giáp của công trình đã có.
3. **Bước 1 (sprite thật)** khi đã có art và chốt layout sprite sheet; nên đưa luôn clip animation vào `Data/units.txt`.
3. **Bước 1 (sprite thật)** khi đã có art và chốt layout sprite sheet; nên đưa luôn clip animation vào `Data/units.txt`.
4. **Phần còn lại của bước 5 và tạm dừng**: tileset thật + autotile (cần art); tạm dừng (bước 6) là việc rẻ và cải thiện trải nghiệm nhiều. HUD, Ctrl+số, Shift+click, double-click chọn cùng loại, minimap, thông báo bị tấn công và fog of war đã xong (xem mục 21–24 về giới hạn).
4. **Cải thiện nhanh ở bước 5** (phần còn lại): thông báo bị tấn công (minimap đã có thể nháy chấm / vùng bị đánh), tạm dừng. Rẻ nhưng cải thiện trải nghiệm nhiều. HUD, Ctrl+số, Shift+click, double-click chọn cùng loại và minimap đã xong (xem mục 21 và 23 về giới hạn).
5. Sau đó **AI kinh tế (bước 6)**: AI dùng lại `PlaceBuilding`, `EnqueueUnit`, `OrderGather`, `IssueBuildOrder` đã dùng chung hai phe.
