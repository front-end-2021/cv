// Sprite Grid Demo – C++17 / SDL3
// 3 nhân vật trong lưới 3 ô, trạng thái lần lượt IDLE / WALK / ATTACK.
//
// Phím: 1/2/3 đổi trạng thái nhân vật tương ứng | SPACE tạm dừng | <- -> tua từng bước khi dừng
//       + / - tốc độ | G lưới | B debug khung & điểm neo | R đặt lại | F11 toàn màn hình | ESC thoát

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "Character.h"
#include "SpriteSheet.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int   kCanvasW = 1200;  // độ phân giải logic, tự co giãn theo cửa sổ (giữ tỉ lệ)
constexpr int   kCanvasH = 480;
constexpr int   kCells   = 3;
constexpr int   kCellW   = kCanvasW / kCells;
constexpr float kScale   = 2.f;   // phóng sprite 2x (số nguyên -> pixel sắc nét)
constexpr int   kGroundY = 392;   // đường mặt đất trong mỗi ô
constexpr int   kHudH    = 28;    // dải hướng dẫn phía dưới
constexpr int   kTile    = 32;    // ô lưới nền

struct Color { Uint8 r, g, b; };
constexpr Color kAccent[] = {{110, 200, 140}, {110, 170, 240}, {240, 110, 100}}; // idle / walk / attack

void setColor(SDL_Renderer* r, Color c, Uint8 a = 255) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, a); }

// Chữ debug của SDL3 (8x8 px), có phóng to
void text(SDL_Renderer* r, float x, float y, const std::string& s, float size = 1.f) {
    SDL_SetRenderScale(r, size, size);
    SDL_RenderDebugText(r, x / size, y / size, s.c_str());
    SDL_SetRenderScale(r, 1.f, 1.f);
}

// Dữ liệu hoạt cảnh: ánh xạ sprites.json -> các trạng thái
AnimSet buildAnimations(const SpriteSheet& sheet) {
    AnimSet set;

    // IDLE: sheet không có khung idle -> dùng tư thế đứng ngắm đầu tiên của vùng
    // "frame-die.png" (góc trên-trái, rộng 140 x cao 131 px). Thở = hạ nửa thân trên 1 pixel art.
    set.idle.frames = {sheet.frameIn("frame-die.png", {0, 0, 140, 131})};
    set.idle.splitRow = 64; // ngay dưới thắt lưng (16 pixel art tính từ đỉnh mũ)
    set.idle.steps = {{0, 0.90f, false, 0}, {0, 0.70f, false, 4}};

    // WALK: "frame-walk.png" là lưới 3 cột x 2 hàng, 6 khung chạy
    set.walk.frames = sheet.gridFrames("frame-walk.png", 3, 2);
    for (int i = 0; i < int(set.walk.frames.size()); ++i) set.walk.steps.push_back({i, 0.09f});

    // ATTACK: "frame-attack.png" là 2 khung: 0 = ngắm, 1 = nổ súng
    // Nhịp: ngắm -> loạt 3 phát -> nghỉ -> lặp lại
    set.attack.frames = sheet.gridFrames("frame-attack.png", 2, 1);
    set.attack.steps = {
        {0, 0.45f},
        {1, 0.06f, true}, {0, 0.07f},
        {1, 0.06f, true}, {0, 0.07f},
        {1, 0.06f, true}, {0, 0.60f},
    };
    return set;
}

void drawCell(SDL_Renderer* r, SDL_Texture* tex, const Character& c, int index,
              bool showGrid, bool debug, float animTime) {
    const int x0 = index * kCellW;
    const int cellH = kCanvasH - kHudH;
    const Color accent = kAccent[int(c.state())];

    // Rung ô khi nổ súng
    float sx = 0.f, sy = 0.f;
    if (c.shake() > 0.f) {
        sx = std::round(std::sin(animTime * 97.f) * 3.f);
        sy = std::round(std::cos(animTime * 71.f) * 2.f);
    }

    SDL_Rect clip{x0, 0, kCellW, cellH};
    SDL_SetRenderClipRect(r, &clip);

    // Nền
    SDL_SetRenderDrawColor(r, 26, 30, 42, 255);
    SDL_FRect bg{float(x0), 0.f, float(kCellW), float(cellH)};
    SDL_RenderFillRect(r, &bg);

    // Lưới nền (cuộn theo quãng đường chạy -> cảm giác di chuyển)
    const float scroll = std::fmod(c.groundScroll() * kScale, float(kTile));
    if (showGrid) {
        SDL_SetRenderDrawColor(r, 38, 44, 60, 255);
        for (float x = x0 - scroll; x < x0 + kCellW + kTile; x += kTile) SDL_RenderLine(r, x, 0, x, float(kGroundY));
        for (int y = kGroundY; y > 0; y -= kTile) SDL_RenderLine(r, float(x0), float(y), float(x0 + kCellW), float(y));
    }

    // Mặt đất: dải gạch xen kẽ màu, cuộn theo nhân vật
    SDL_SetRenderDrawColor(r, 44, 40, 46, 255);
    SDL_FRect ground{float(x0), float(kGroundY), float(kCellW), float(cellH - kGroundY)};
    SDL_RenderFillRect(r, &ground);
    const float bigScroll = std::fmod(c.groundScroll() * kScale, float(kTile * 2));
    for (float x = x0 - bigScroll; x < x0 + kCellW; x += kTile * 2) {
        SDL_SetRenderDrawColor(r, 56, 50, 58, 255);
        SDL_FRect t{x, float(kGroundY), float(kTile), 8.f};
        SDL_RenderFillRect(r, &t);
        SDL_SetRenderDrawColor(r, 36, 33, 38, 255);
        SDL_FRect t2{x + kTile, float(kGroundY + 16), float(kTile), 8.f};
        SDL_RenderFillRect(r, &t2);
    }
    setColor(r, accent, 120);
    SDL_RenderLine(r, float(x0), float(kGroundY), float(x0 + kCellW), float(kGroundY));

    // Nhân vật (ô ATTACK lùi trái một chút để nòng súng không sát mép)
    const float footX = x0 + kCellW * (c.state() == State::Attack ? 0.42f : 0.5f) + sx;
    c.draw(r, tex, footX, float(kGroundY) + sy, kScale, debug);

    // Bỏ clip trước khi vẽ chữ: clip rect bị nhân theo SDL_SetRenderScale nên sẽ cắt mất nhãn
    SDL_SetRenderClipRect(r, nullptr);

    // Nhãn
    setColor(r, accent);
    text(r, x0 + 16.f, 16.f, std::to_string(index + 1) + "  " + stateName(c.state()), 3.f);
    SDL_SetRenderDrawColor(r, 150, 156, 175, 255);
    char info[64];
    std::snprintf(info, sizeof info, "frame %d/%d   step %d/%d",
                  c.frameIndex() + 1, c.frameCount(), c.step() + 1, c.stepCount());
    text(r, x0 + 18.f, 48.f, info);

    // Viền ô
    SDL_SetRenderDrawColor(r, 60, 66, 84, 255);
    SDL_FRect border{float(x0), 0.f, float(kCellW), float(cellH)};
    SDL_RenderRect(r, &border);
}

void drawHud(SDL_Renderer* r, bool paused, float speed) {
    SDL_SetRenderDrawColor(r, 14, 16, 22, 255);
    SDL_FRect bar{0.f, float(kCanvasH - kHudH), float(kCanvasW), float(kHudH)};
    SDL_RenderFillRect(r, &bar);
    SDL_SetRenderDrawColor(r, 170, 176, 195, 255);
    text(r, 12.f, kCanvasH - 18.f,
         "1/2/3 doi trang thai   SPACE dung   <- -> tung buoc   +/- toc do   G luoi   B debug   R dat lai   F11 toan man hinh   ESC thoat");

    char s[48];
    std::snprintf(s, sizeof s, "%s  x%.2f", paused ? "PAUSED" : "PLAY", speed);
    if (paused) SDL_SetRenderDrawColor(r, 255, 200, 80, 255);
    else        SDL_SetRenderDrawColor(r, 120, 220, 150, 255);
    text(r, kCanvasW - 8.f * float(std::strlen(s)) - 12.f, kCanvasH - 18.f, s);
}

// Vẽ canvas lên cửa sổ, giữ tỉ lệ (letterbox)
void present(SDL_Renderer* r, SDL_Texture* canvas) {
    SDL_SetRenderTarget(r, nullptr);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    const float s = std::fmin(float(w) / kCanvasW, float(h) / kCanvasH);
    SDL_FRect dst{std::floor((w - kCanvasW * s) * 0.5f), std::floor((h - kCanvasH * s) * 0.5f), kCanvasW * s, kCanvasH * s};
    SDL_RenderTexture(r, canvas, nullptr, &dst);
    SDL_RenderPresent(r);
}

bool saveCanvas(SDL_Renderer* r, SDL_Texture* canvas, const std::string& path) {
    SDL_SetRenderTarget(r, canvas);
    SDL_Surface* shot = SDL_RenderReadPixels(r, nullptr);
    if (!shot) return false;
    const bool ok = SDL_SavePNG(shot, path.c_str());
    SDL_DestroySurface(shot);
    return ok;
}

} // namespace

int main(int argc, char* argv[]) {
    // --capture <thư_mục>: chạy với bước thời gian cố định, lưu vài khung hình PNG rồi thoát (để kiểm thử)
    std::string captureDir;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--capture") captureDir = argv[i + 1];
    const bool capture = !captureDir.empty();

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init loi: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Sprite Grid Demo - SDL3", kCanvasW, kCanvasH,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer)) {
        SDL_Log("Tao cua so loi: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, kCanvasW / 2, kCanvasH / 2);
    if (!capture) SDL_SetRenderVSync(renderer, 1);

    SDL_Texture* canvas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, kCanvasW, kCanvasH);
    SDL_SetTextureScaleMode(canvas, SDL_SCALEMODE_PIXELART);

    // Tải tài nguyên từ thư mục assets/ cạnh file .exe
    const std::string assets = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "assets/";
    auto sheet = std::make_unique<SpriteSheet>();
    AnimSet anims;
    try {
        sheet->load(renderer, assets + "sprites.png", assets + "sprites.json");
        anims = buildAnimations(*sheet);
    } catch (const std::exception& e) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Loi tai tai nguyen", e.what(), window);
        SDL_Log("%s", e.what());
        SDL_Quit();
        return 1;
    }

    std::vector<Character> chars;
    auto reset = [&] {
        chars.clear();
        chars.emplace_back(anims, State::Idle);
        chars.emplace_back(anims, State::Walk);
        chars.emplace_back(anims, State::Attack);
    };
    reset();

    bool running = true, paused = false, showGrid = true, debug = false;
    float speed = 1.f, animTime = 0.f;
    Uint64 last = SDL_GetTicksNS();

    // Kịch bản chụp: (thời điểm, tên file, bật debug?)
    struct Shot { float t; const char* name; bool debug; };
    const Shot shots[] = {{0.20f, "t020", false}, {0.50f, "t050", false}, {0.97f, "t097", false},
                          {1.25f, "t125", false}, {1.30f, "t130", true}, {2.25f, "t225", false}};
    size_t nextShot = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type != SDL_EVENT_KEY_DOWN) continue;
            const SDL_Keycode k = e.key.key;
            if (k == SDLK_ESCAPE) running = false;
            else if (k == SDLK_1 || k == SDLK_KP_1) chars[0].cycleState();
            else if (k == SDLK_2 || k == SDLK_KP_2) chars[1].cycleState();
            else if (k == SDLK_3 || k == SDLK_KP_3) chars[2].cycleState();
            else if (k == SDLK_SPACE && !e.key.repeat) paused = !paused;
            else if (k == SDLK_RIGHT && paused) for (auto& c : chars) c.stepFrame(+1);
            else if (k == SDLK_LEFT  && paused) for (auto& c : chars) c.stepFrame(-1);
            else if (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS) speed = std::fmin(2.f, speed + 0.25f);
            else if (k == SDLK_MINUS || k == SDLK_KP_MINUS) speed = std::fmax(0.25f, speed - 0.25f);
            else if (k == SDLK_G) showGrid = !showGrid;
            else if (k == SDLK_B) debug = !debug;
            else if (k == SDLK_R) { reset(); speed = 1.f; paused = false; }
            else if (k == SDLK_F11 && !e.key.repeat)
                SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        }

        // Delta time (giới hạn 0.1s để không nhảy cóc khi kéo cửa sổ)
        const Uint64 now = SDL_GetTicksNS();
        float dt = capture ? 1.f / 60.f : float(double(now - last) / 1e9);
        last = now;
        dt = std::fmin(dt, 0.1f);

        if (!paused) {
            animTime += dt * speed;
            for (auto& c : chars) c.update(dt * speed);
        }

        // Vẽ toàn bộ lên canvas
        SDL_SetRenderTarget(renderer, canvas);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        const bool dbg = debug || (capture && nextShot < std::size(shots) && shots[nextShot].debug);
        for (int i = 0; i < kCells; ++i) drawCell(renderer, sheet->texture(), chars[i], i, showGrid, dbg, animTime);
        drawHud(renderer, paused, speed);

        if (capture && nextShot < std::size(shots) && animTime >= shots[nextShot].t) {
            const std::string path = captureDir + "/" + shots[nextShot].name + ".png";
            if (!saveCanvas(renderer, canvas, path)) SDL_Log("Luu anh loi: %s", SDL_GetError());
            if (++nextShot == std::size(shots)) running = false;
        }

        present(renderer, canvas);
    }

    sheet.reset(); // hủy texture trước renderer
    SDL_DestroyTexture(canvas);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
