# MiniRTS — Lộ trình hoàn thiện & tiến độ

_Cập nhật: 01/12/2026. Đối chiếu trực tiếp với code hiện tại (SDL3 + C++17, 2D)._

**Cách đọc:** `[x]` đã xong · `[ ]` chưa làm · ✅ xong hết · 🟡 làm một phần · ⬜ chưa bắt đầu.
Các số "x/y" đếm mục nhỏ trong từng bước, **không phản ánh khối lượng công việc** (một mục như "Fog of war" nặng hơn nhiều so với "Pause").

## Tổng quan

| | Nội dung | Trạng thái | Tiến độ |
|---|---|:---:|:---:|
| 1 | Sprite 2D + trạng thái Idle / Walk / Attack | ⬜ | 0/3 |
| 5 | Giao diện & tầm nhìn | ⬜ | 3/7 |
| 6 | AI, luật chơi & đóng gói | 🟡 | 2/11 |

---

## Bước 1 — Sprite 2D + Idle / Walk / Attack ⬜

- [ ] Nạp PNG (SDL3_image hoặc stb_image) và bật `SDL_SCALEMODE_NEAREST` nếu là pixel art
- [ ] Vẽ bằng `SDL_RenderTexture` theo `frame`/hàng, lật ngang cho Left/Right
- [ ] Neo sprite ở chân nhân vật, chỉnh kích thước sprite so với hitbox 40px

> Muốn thay sprite thật: chỉ cần sửa thân hàm `Unit::Render` (đã có ghi chú trong code); nhớ dùng `RenderX/RenderY(alpha)` làm vị trí vẽ. Cần có art và chốt layout sprite sheet trước.

## Bước 5 — Giao diện & tầm nhìn 🟡

- [x] Ctrl+số cũng lưu/nhóm được nhà — _`SaveControlGroup` lưu lính đang chọn, hoặc công trình đang chọn nếu không chọn lính nào; số gọi lại đúng các nhà đó; nhà bị phá tự rơi khỏi nhóm; nút nhóm trên HUD dùng được. Bấm số của nhóm nhà đang chọn không còn tự huấn luyện (mục 25d)_
- [x] Khi lưu nhóm xong, ấn số đó rồi ấn phím cách thì màn hình nhảy tới đơn vị đầu tiên nhóm đó — _cơ chế `Space` → `FocusCameraOnSelection` (lấy thứ có id nhỏ nhất đang chọn, tức thành viên đầu nhóm) đã có từ trước cho nhóm lính; nay chạy đúng cả với nhóm nhà và được khóa bằng test `ControlGroupFocus`_
- [x] Ấn phím H trở về nhà chính — _camera căn giữa nhà chính (`FindMainBase`), không đổi vùng chọn. **Hold position đã chuyển từ H sang D** để nhường phím (mục 25b)_
- [ ] line-of-sight: công trình, cây, đá che tầm nhìn cho tất cả unit
- [ ] Luật đặt nhà xét sương mù
- [ ] Kẻ địch gọi đồng bọn khi bị đánh
- [ ] Tileset thật + autotile ở rìa cỏ/nước (hiện vẽ ô màu phẳng)

## Bước 6 — AI, luật chơi & đóng gói 🟡

- [ ] AI địch: build order đơn giản — _hạ tầng đã sẵn sàng và dùng chung hai phe: vàng/slot quân theo `Team`, `PlaceBuilding`, `EnqueueUnit`, `OrderGather` đều nhận phe, không gắn với người chơi_
- [ ] AI địch: đợt tấn công theo timer
- [x] AI địch: phòng thủ khi bị đánh (tự phát hiện, đánh trả, bỏ cuộc khi bị kéo quá xa, về chỗ cũ)
- [ ] Tạm dừng
- [ ] Chọn tốc độ game — _nay làm được bằng cách nhân `frameDt` trước khi dồn vào bộ tích lũy tick_
- [ ] Âm thanh (SDL3 audio)
- [ ] Save/load
- [ ] Cài đặt
- [ ] Khi nào game kết thúc thì mới được ấn Phím R
- [x] Map có điểm xuất phát, kẻ địch và loại đơn vị (`@spawn`, `@enemy`, `@target` là tên cũ vẫn dùng được)
- [ ] Map có header đầy đủ: tên, số người chơi, mỏ tài nguyên — _mỏ (`@mine`), vàng (`@gold`) và công trình (`@building`) đã có; còn thiếu tên và số người chơi_

---

## Giới hạn & nợ kỹ thuật đã biết

1. **Lệnh của người chơi áp dụng ngay khi nhận sự kiện chuột**, chưa xếp hàng theo tick. Cần thêm hàng đợi lệnh nếu sau này làm replay hoặc multiplayer.
2. **Con trỏ `Unit*` chỉ dùng tạm trong một hàm** (từ `FindUnit`, `AddUnit`, `FindEnemyAt`...). Thêm/xóa đơn vị làm chúng mất hiệu lực; cần lưu lâu dài thì lưu `EntityId`.
3. **Va chạm**: lính đứng yên luôn nhường hoàn toàn cho lính đang đi, nên với nhóm đông (từ ~24 lính) một số lính đã vào đúng chỗ bị lính đến sau đẩy lệch khỏi vị trí đội hình (đo trên bản đồ trống: lệch trung bình 7–9 px, tối đa 40–80 px) và không tự quay lại. Thử cho lính đang đi nhường một phần: không cải thiện đáng kể mà làm kẹt nhiều hơn nên giữ nguyên. (Ngoại lệ có chủ ý: lính đang Hold position được tính như lính đang đi, nhường một nửa; lính Hold bị đẩy lệch thì cũng không tự quay lại chốt.) Quét va chạm vẫn O(n²) mỗi tick (đủ cho vài trăm lính; cần lưới băm không gian nếu nhiều hơn). Đã bỏ `std::floor` khi đẩy: không còn lệch dần về góc trên-trái.
5. Chọn quân và bấm chuột dùng **vị trí logic**, lệch tối đa 1 tick (≤ 10px với lính chạy nhanh) so với hình vẽ nội suy.
6. Dưới khoảng **6 FPS**, game chạy chậm lại thay vì bù tick (chặn 5 tick/khung để tránh "vòng xoáy chết").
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
19. **Chưa xem bằng mắt bản vẽ mới** (công trình, mỏ, bóng mờ xanh/đỏ, HUD kinh tế, điểm tập kết): `Render.cpp` và `main.cpp` mới chỉ được biên dịch kiểm tra với SDL giả; logic bên dưới thì đã có test. Cần chạy thật `Maps/Map03.txt` để chỉnh màu/kích thước chữ. Cùng ghi chú cho phần vẽ mới của bước 2: ô xanh lam của Hold, dấu (x) đỏ và con trỏ chữ thập của Attack-move (test chỉ chạy `RenderGame` với renderer rỗng để chắc không lỗi/crash, không kiểm hình). Bảng gợi ý phím `A/S/H` của bước 2 đã được thay bằng HUD mới (mục 21); Hold nay là phím `D` (mục 25b).
20. **Giới hạn của Stop / Hold / Attack-move** (bước 2): (a) Attack-move chọn mục tiêu gần nhất trong `AggroRange` (192px), chưa ưu tiên theo loại (lính trước thợ, mối đe dọa trước...) và không phụ thuộc `Vision` (chỉ sương mù loại kẻ địch đang khuất khỏi lựa chọn, mục 24); (b) chưa đánh được công trình (mục 13); (c) lính bị kéo đi đánh giữa đường rồi tiếp tục tới vị trí đội hình **riêng của mình**, không tự dàn lại hàng; (d) Stop không xóa mối thù `lastAttackerId` (4 giây) nên lính vừa bị đánh có thể quay lại đánh trả ngay sau Stop; (e) chưa có xếp hàng lệnh (Shift+lệnh; Shift hiện chỉ dùng để cộng thêm vào vùng chọn); Stop/Hold/Attack-move đã có nút bấm trên HUD nhưng chưa có nút Move/Patrol (đi vẫn bằng chuột phải); (f) Attack-move cũng gửi cả thợ đi cùng (thợ `aggro = 0` nên chỉ đi, không đánh, và mất việc đang làm); (g) như mục 1, lệnh áp dụng ngay khi nhận sự kiện phím/chuột.
21. **HUD, nhóm điều khiển và Shift+click (bước 5)** — đã làm nhưng còn các giới hạn: (a) **HUD mới chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả** (chữ thay bằng DejaVu Sans Mono cách 8px/ký tự, không phải font gỡ lỗi thật của SDL): kiểm được bố cục, màu, chữ không tràn khỏi ô ở cửa sổ 800x600 và 640x480, nhưng chưa thấy chạy thật; chữ font gỡ lỗi nhỏ (8px) và không phóng to được, chưa có icon/chân dung thật (ô vuông màu + chữ cái đầu của loại); (b) nhóm điều khiển chứa **lính hoặc công trình** nhưng không lẫn hai loại (vùng chọn không bao giờ có cả hai; lúc lưu mà cả hai cùng mang cờ chọn thì chỉ lưu lính); (c) **phím số nhập nhằng** khi đang chọn công trình huấn luyện được: phím 1..k huấn luyện, gọi nhóm trùng số đó phải bấm nút nhóm trên HUD. Ngoại lệ duy nhất (mục 25d): vùng chọn đang đúng là nhóm nhà đó thì số chỉ gọi lại nhóm; nút Train trên HUD gọi thẳng `TrainOption` nên không bị ảnh hưởng; (d) chưa có `Shift+số` (thêm nhóm vào vùng chọn) và chưa có bấm đúp số để đưa camera tới nhóm (thay vào đó: bấm số rồi giữ `Space`, camera nhảy tới thành viên đầu nhóm, mục 25e); (e) Shift + bấm là **đảo chọn** (không chỉ thêm), xem mục Shift+click ở bước 5; (f) bảng thông tin chỉ cho thứ phe ta đang chọn: chưa bấm vào kẻ địch / mỏ để xem thông tin; (g) lưới ô lính chỉ hiện tối đa 3 hàng (cửa sổ 1280px: 3 x 28 ô, vì minimap chiếm bên trái bảng), phần còn lại ghi "+N not shown" và chỉ chọn được bằng khung chọn / nhóm; (h) `Ctrl+số` bắt `SDL_KMOD_CTRL`; trên macOS Ctrl+số do hệ điều hành giữ cho việc chuyển màn hình nên có thể cần thêm `SDL_KMOD_GUI`; (i) bảng đáy phủ 132px dưới cùng và nuốt chuột; camera đã chừa chỗ cho nó, nhưng cuộn camera bằng chuột ở mép cửa sổ vẫn chạy khi con trỏ nằm trên bảng (mép dưới cửa sổ nằm trong bảng), trừ khi con trỏ đang nằm trên minimap hoặc đang kéo minimap; (j) **`main.cpp` (Shift qua `SDL_GetModState`, Ctrl qua `event->key.mod`, `SDL_GetWindowSize`) chỉ được biên dịch kiểm tra với SDL giả; target `UiTests` trong `CMakeLists.txt` chưa được chạy qua cmake**. Phần còn lại được kiểm bằng SDL giả + GoogleTest rút gọn + ASan/UBSan như mục 8: `UiTests` 146 (trừ 1 test cũ đã hỏng từ trước, xem mục 22), `AiTests` 90, `CombatTests` 79, `EconomyTests` 28, `PathingTests` 22 test và `StressTest` đều đạt.
22. **Double-click và minimap (bước 5)** — đã làm nhưng còn các giới hạn: (a) bấm đúp dựa vào `SDL_MouseButtonEvent::clicks` do SDL tính (ngưỡng thời gian và khoảng cách do SDL / hệ điều hành quyết định, chỉnh được bằng `SDL_HINT_MOUSE_DOUBLE_CLICK_TIME` / `_RADIUS`); lần bấm 1 chạy như bấm thường nên vùng chọn có một nhịp chỉ còn 1 lính rồi mới mở rộng; (b) "trên màn hình" = cửa sổ trừ bảng đáy (`camera.bottomInset`), lính nhô một phần vẫn tính, thanh chữ Gold/Supply ở trên không bị trừ; chưa có Ctrl + bấm đúp (chọn cùng loại trên cả bản đồ); (c) minimap nằm gọn trong bảng đáy (hộp tối đa 176 x 116px, cao bằng ruột bảng) nên bản đồ lớn bị vẽ khá nhỏ, chưa có phóng to / thu nhỏ; chấm lính và công trình / mỏ nhỏ được vẽ tối thiểu 3px nên có thể lệch tới ±1,5px so với vị trí thật; (d) chưa có sương mù (chưa có fog of war) và chưa nháy khi bị tấn công (mục Thông báo bị tấn công); (e) minimap tự thu nhỏ khi cửa sổ hẹp để bảng thông tin giữ tối thiểu 180px và ẩn hẳn khi không đủ chỗ (hộp dưới 48px, ví dụ cửa sổ 320px) hoặc bản đồ quá dẹt (cạnh ngắn dưới 8px); bảng thông tin hẹp hơn trước đúng bằng phần minimap chiếm, nên chữ bị cắt sớm hơn ở cửa sổ hẹp; (f) chuột phải trên minimap ra lệnh qua `IssueSmartOrder` tại điểm thế giới tương ứng; 1px minimap ≈ 11–12px thế giới nên bấm trúng chấm địch vẫn tấn công được nhưng chọn mục tiêu nằm sát nhau sẽ khó; chưa có kéo chuột phải để xoay đội hình, chưa có Shift + bấm trên minimap; (g) việc kéo minimap kết thúc bằng sự kiện nhả chuột trái (`main.cpp`; thả chuột bằng `Esc` cũng dừng kéo): nếu hệ điều hành không gửi sự kiện nhả (mất focus giữa lúc kéo) thì camera còn bám chuột tới lần nhả kế tiếp; (h) cũng như mục 21(a) và (j): hình minimap chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả (Map02, Map03 ở 1280x720 và 640x480), `main.cpp` (`event->button.clicks`, `HandleHudRightClick`, `EndMinimapDrag`) chỉ được biên dịch kiểm tra, và `CMakeLists.txt` (thêm `game/Minimap.*` vào thư viện lõi) chưa được chạy qua cmake.
23. **Thông báo bị tấn công (bước 5)** — đã làm nhưng còn các giới hạn: (a) mới chỉ lính bị đánh mới báo (công trình chưa bị tấn công được, mục 13); khi làm xong phải gọi `RegisterAttackAlert(g, x, y, true)` ở chỗ công trình nhận sát thương (cạnh `TakeDamage`); (b) chưa có âm thanh (cả dự án chưa có hệ thống âm thanh); (c) dòng chữ chỉ nói "units" / "building", chưa nói loại hay số lượng; các hằng số (sống 5 giây, gộp trong 384px, chữ 3 giây, tối đa 8 cảnh báo) ở đầu `game/Alerts.h`, chưa chỉnh theo cảm giác chơi; (d) cảnh báo tính cả đòn bắn từ kẻ đứng ngoài tầm nhìn của phe ta (không phụ thuộc sương mù); (e) phím Tab nhảy tới chỗ bị đánh gần nhất, chưa xoay vòng qua nhiều cảnh báo; (f) cảnh báo và dòng chữ đếm theo tick mô phỏng chứ không theo khung hình, nên sẽ đứng yên cùng game nếu sau này có tạm dừng; (g) hình vẽ (dòng chữ, vòng loe, mũi tên ở mép, ping minimap) mới chỉ được xem bằng ảnh dựng từ lệnh vẽ của SDL giả (Map03 ở 1280x720 và 640x480; chữ thay bằng DejaVu Sans Mono), `main.cpp` (phím Tab) chỉ được biên dịch kiểm tra (`-fsyntax-only` với SDL giả mở rộng), và `CMakeLists.txt` (thêm `game/Alerts.*`, `game/Fog.*` vào thư viện lõi và hai target `AlertTests`, `FogTests`) chưa được chạy qua cmake.
24. **Fog of war (bước 5)**   
    1. mép sương mù là các bậc thang theo ô, chưa làm mờ mép;
    2. Công trình dùng `Entity::Vision` mặc định (320px) vì `Data/buildings.txt` chưa có khóa `vision`; `Detection` vẫn chưa dùng (chưa có lính tàng hình);
    3. Công trình địch "được nhớ" chỉ là cờ đã-từng-thấy và được vẽ ở trạng thái HIỆN TẠI chứ không phải ảnh chụp lần thấy cuối: khi làm công trình bị phá hoặc AI biết xây, công trình địch bị phá / mới xây lúc khuất sẽ biến mất / hiện ra ngay — cần lưu ảnh chụp lúc đó;
    4. Chỉ PHE TA bị sương mù, AI địch thấy hết (vô hại hiện giờ vì nó chỉ phản ứng trong `aggro`); bộ đếm "Enemy x/y" ở góc trên vẫn lộ số lính địch còn sống;
    5. Đặt công trình vẫn được trên ô chưa khám phá (luật đặt nhà không xét sương mù) và đường đi (A*, FlowField) biết cả bản đồ, nên lệnh đi tới vùng tối vẫn tìm đường bình thường;
    6. Lính đang đuổi một mục tiêu bước vào vùng khuất vẫn đuổi tiếp theo ID, và vẫn đánh trả kẻ đánh mình từ ngoài tầm nhìn (qua `lastAttackerId`);
    1. `UpdateFog` chạy MỖI TICK với chi phí O(số ô + số nguồn x diện tích tầm nhìn), chưa tối ưu (cập nhật thưa / chỉ ô thay đổi), chưa đo trên bản đồ rất lớn;
    1. Bật lại sương mù bằng F giữ phần đã khám phá nhưng đoạn đường đi lúc đang tắt không được tính là đã khám phá;
    1. Trên minimap, bản đồ lớn (ô nhỏ hơn 1 pixel) lấy mẫu mỗi `stride` ô nên mép sương mù có thể lệch tới một ô lấy mẫu;
    1. hình vẽ (lớp phủ đen / mờ, lính và công trình địch bị ẩn, công trình được nhớ, mỏ ẩn, minimap) mới chỉ xem qua ảnh dựng từ SDL giả (Map03: đầu ván, sau khi đi, trí nhớ công trình, cửa sổ 640x480), `main.cpp` (bật sương mù, phím F) chỉ được biên dịch kiểm tra

25. **Nhóm nhà, Space tới nhóm, phím H về nhà chính (bước 5)** — đã làm nhưng còn các giới hạn:
    1. (a) H chỉ **dời camera**, không chọn nhà chính (muốn chọn: bấm vào nhà, hoặc Ctrl+số lên nhà rồi bấm số); H dùng được cả khi đang đặt nhà / Attack-move và không hủy các chế độ đó;
    2. (b) **Hold position đã đổi từ `H` sang `D`** (A / S / D nằm liền nhau) để H về nhà chính. Hai phím là hằng `kHoldHotkey` / `kHomeHotkey` ở `game/Commands.h`; main.cpp và nhãn nút HUD đều đọc từ đó nên muốn đổi chỉ sửa hai dòng (test `Hotkeys` kiểm không trùng phím). Nút Hold trên HUD ghi `[D]`;
    3. (c) "nhà chính" = công trình phe ta có `dropoff` (kho chứa), ưu tiên đã xây xong, rồi loại huấn luyện được đơn vị (Townhall), rồi id nhỏ nhất (dựng sớm nhất). Có nhiều Townhall thì H luôn về cái đầu, chưa xoay vòng; không còn kho nào thì hiện "No main base" và camera giữ nguyên; kho mới chỉ là móng thì vẫn được tính nếu không còn kho nào khác;
    4. (d) bấm số của nhóm công trình **đang được chọn đúng như nhóm đó** (vừa Ctrl+số lưu xong, hoặc vừa gọi nhóm) chỉ gọi lại nhóm, không huấn luyện — nếu không thì lưu Townhall thành nhóm 1 rồi bấm 1 sẽ tự tốn vàng đào tạo Worker. Hệ quả: Townhall đang là nhóm 1 thì phím 1 không huấn luyện được nữa, dùng nút Train trên HUD hoặc lưu nhà vào số khác;
    5. (e) `Space` vẫn được đọc theo trạng thái GIỮ phím mỗi khung hình (`Game.cpp`) nên giữ Space là camera bị ghim vào vùng chọn, mũi tên không cuộn được; "đầu nhóm" = id nhỏ nhất (thứ tự lưu), không phải thứ tự chọn lúc lưu hay gần camera nhất;
    6. (f) kiểm bằng SDL giả + GoogleTest rút gọn dựng lại + ASan/UBSan: `UiTests` 189 (146 cũ, 1 test cũ về "nhóm không chứa nhà" được viết lại, thêm test mới), `AiTests` 90, `CombatTests` 79, `EconomyTests` 50, `PathingTests` 22, `AlertTests` 39, `FogTests` 36, `MapGenTests` 18, `AnimationTests` 17 và `StressTest` đều đạt, không có lỗi bộ nhớ / UB. `main.cpp` (nối phím D / H) chỉ được biên dịch kiểm tra (`-fsyntax-only` với SDL giả mở rộng); `CMakeLists.txt` không đổi (không thêm file) nên vẫn chưa chạy qua cmake; HUD (nhãn `[D]`, dòng gợi ý phím mới) chưa xem bằng mắt.


## Đề xuất thứ tự tiếp theo

1. **Cho lính tấn công công trình** (mục 13): cần để công trình địch có ý nghĩa và để người chơi mất được căn cứ. Rẻ vì `DestroyBuilding`, máu và giáp của công trình đã có. Khi làm nhớ gọi `RegisterAttackAlert(..., true)` (mục 23) và lưu ảnh chụp công trình địch trong sương mù (mục 24c).
2. **Bước 1 (sprite thật)** khi đã có art và chốt layout sprite sheet; nên đưa luôn clip animation vào `Data/units.txt`.
3. **Phần còn lại của bước 5 và tạm dừng**: tileset thật + autotile (cần art); tạm dừng (bước 6) là việc rẻ và cải thiện trải nghiệm nhiều. HUD, Ctrl+số (kể cả nhóm nhà), số rồi Space tới nhóm, phím H về nhà chính, Shift+click, double-click chọn cùng loại, minimap, thông báo bị tấn công và fog of war đã xong (xem mục 21–25 về giới hạn).
4. **Cải thiện nhanh ở bước 5** (phần còn lại): thông báo bị tấn công (minimap đã có thể nháy chấm / vùng bị đánh), tạm dừng. Rẻ nhưng cải thiện trải nghiệm nhiều. HUD, Ctrl+số, Shift+click, double-click chọn cùng loại và minimap đã xong (xem mục 21 và 23 về giới hạn).
5. Sau đó **AI kinh tế (bước 6)**: AI dùng lại `PlaceBuilding`, `EnqueueUnit`, `OrderGather`, `IssueBuildOrder` đã dùng chung hai phe.
