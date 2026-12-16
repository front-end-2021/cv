# Sprite Grid Demo (C++17 / SDL3)

3 nhân vật trong lưới 3 ô, trạng thái lần lượt **IDLE / WALK / ATTACK**, dùng sprite sheet `assets/sprites.png` + `assets/sprites.json`.

## Build trên Windows

**Cần có:** Visual Studio 2022 (workload *Desktop development with C++*, đã kèm CMake) và **Git** (CMake dùng Git để tải SDL3).
Lần build đầu CMake tự tải SDL 3.4.22 + nlohmann/json và biên dịch SDL (vài phút). Các lần sau nhanh.

### Cách 1: Visual Studio
1. *File → Open → Folder…* và chọn thư mục này.
2. Đợi CMake cấu hình xong, chọn `SpriteGridDemo.exe` làm mục khởi động, nhấn **F5**.

### Cách 2: dòng lệnh (Developer PowerShell / cmd)
```bat
cmake -S . -B build
cmake --build build --config Release
build\Release\SpriteGridDemo.exe
```

SDL3 được link tĩnh nên chỉ có một file `.exe`. Thư mục `assets\` tự được chép cạnh file `.exe` sau mỗi lần build.
Nếu máy đã cài SDL3 ≥ 3.4 (vcpkg, MSYS2…), có thể thêm `-DUSE_SYSTEM_SDL3=ON`.

## Phím điều khiển
| Phím | Chức năng |
|---|---|
| `1` `2` `3` | Đổi trạng thái nhân vật ô tương ứng (Idle → Walk → Attack) |
| `Space` | Tạm dừng / chạy |
| `←` `→` | Tua từng bước khi đang dừng |
| `+` / `-` | Tốc độ 0.25x – 2x |
| `G` | Bật/tắt lưới nền |
| `B` | Debug: khung bao và điểm neo của sprite |
| `R` | Đặt lại |
| `F11` | Toàn màn hình |
| `Esc` | Thoát |

## Cấu trúc
```
CMakeLists.txt
assets/            sprites.png, sprites.json
src/main.cpp       cửa sổ, vòng lặp, vẽ lưới 3 ô, bảng ánh xạ hoạt cảnh (buildAnimations)
src/SpriteSheet.*  đọc PNG + JSON, xóa nền trắng, cắt khung, tính điểm neo
src/Character.*    state machine, bước hoạt cảnh, giật súng, vỏ đạn
```

## Cách dùng sprite sheet
- `sprites.json` chỉ cho biết **vùng** của mỗi hoạt cảnh. Số khung trong từng vùng được khai báo trong `buildAnimations()` (`main.cpp`):
  - `frame-walk.png`: lưới 3×2 = 6 khung, mỗi khung 0.09 giây.
  - `frame-attack.png`: lưới 2×1 gồm khung ngắm và khung bắn. Nhịp: ngắm → loạt 3 phát → nghỉ.
  - **Idle**: sheet không có khung idle, nên demo dùng tư thế đứng ngắm đầu tiên trong `frame-die.png`. Hiệu ứng thở làm bằng cách hạ nửa thân trên xuống 1 pixel art.
- Nền ảnh lẫn giữa trắng và trong suốt, nên được xóa bằng flood fill từ mép vào. Các điểm trắng bắt sáng bên trong nhân vật vẫn giữ nguyên.
- Điểm neo của mỗi khung là giữa đỉnh mũ (theo trục ngang) và mép dưới chân (theo trục dọc). Nhờ vậy nhân vật không bị trượt khi các khung có kích thước khác nhau.

Muốn thêm hoạt cảnh (ví dụ `frame-die.png`): thêm một `Anim` vào `AnimSet`, gán khung bằng `gridFrames(...)` hoặc `frameIn(...)`, thêm giá trị vào `enum State`.

Tùy chọn kiểm thử: `SpriteGridDemo.exe --capture <thư_mục>` chạy với bước thời gian cố định, lưu vài ảnh PNG rồi thoát.
