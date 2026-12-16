#include "SpriteSheet.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <stdexcept>

namespace {

std::string sdlError(const std::string& what) {
    return what + ": " + SDL_GetError();
}

// Con trỏ tới pixel (x, y) của surface RGBA32 (bộ nhớ: R, G, B, A).
inline Uint8* pixelAt(SDL_Surface* s, int x, int y) {
    return static_cast<Uint8*>(s->pixels) + y * s->pitch + x * 4;
}

inline bool isBackground(const Uint8* p) {
    return p[3] == 0 || (p[0] == 255 && p[1] == 255 && p[2] == 255);
}

} // namespace

SpriteSheet::~SpriteSheet() {
    if (texture_) SDL_DestroyTexture(texture_);
    if (surface_) SDL_DestroySurface(surface_);
}

void SpriteSheet::load(SDL_Renderer* renderer, const std::string& pngPath, const std::string& jsonPath) {
    // --- JSON (đọc bằng SDL_LoadFile để hỗ trợ đường dẫn UTF-8 trên Windows) ---
    size_t size = 0;
    void* data = SDL_LoadFile(jsonPath.c_str(), &size);
    if (!data) throw std::runtime_error(sdlError("Khong doc duoc " + jsonPath));
    nlohmann::json doc;
    try {
        doc = nlohmann::json::parse(static_cast<const char*>(data), static_cast<const char*>(data) + size);
    } catch (const std::exception& e) {
        SDL_free(data);
        throw std::runtime_error("JSON loi (" + jsonPath + "): " + e.what());
    }
    SDL_free(data);

    for (const auto& s : doc.at("sprites")) {
        SDL_Rect r{s.at("x").get<int>(), s.at("y").get<int>(), s.at("width").get<int>(), s.at("height").get<int>()};
        regions_[s.at("name").get<std::string>()] = r;
    }

    // --- PNG (SDL 3.4 có sẵn SDL_LoadPNG, không cần SDL_image) ---
    SDL_Surface* loaded = SDL_LoadPNG(pngPath.c_str());
    if (!loaded) throw std::runtime_error(sdlError("Khong doc duoc " + pngPath));
    surface_ = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (!surface_) throw std::runtime_error(sdlError("SDL_ConvertSurface"));

    clearBackground();

    texture_ = SDL_CreateTextureFromSurface(renderer, surface_);
    if (!texture_) throw std::runtime_error(sdlError("SDL_CreateTextureFromSurface"));
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST); // giữ pixel sắc nét
    SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND);
}

// Loang từ mép ảnh và mép từng vùng: mọi pixel nền nối liền với mép -> trong suốt.
void SpriteSheet::clearBackground() {
    const int w = surface_->w, h = surface_->h;
    std::vector<Uint8> seen(static_cast<size_t>(w) * h, 0);
    std::vector<int> stack;

    auto push = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        const int i = y * w + x;
        if (seen[i] || !isBackground(pixelAt(surface_, x, y))) return;
        seen[i] = 1;
        stack.push_back(i);
    };
    auto seedBorder = [&](SDL_Rect r) {
        for (int x = r.x; x < r.x + r.w; ++x) { push(x, r.y); push(x, r.y + r.h - 1); }
        for (int y = r.y; y < r.y + r.h; ++y) { push(r.x, y); push(r.x + r.w - 1, y); }
    };

    seedBorder({0, 0, w, h});
    for (const auto& kv : regions_) seedBorder(kv.second);

    while (!stack.empty()) {
        const int i = stack.back();
        stack.pop_back();
        const int x = i % w, y = i / w;
        Uint8* p = pixelAt(surface_, x, y);
        p[0] = p[1] = p[2] = p[3] = 0;
        push(x + 1, y); push(x - 1, y); push(x, y + 1); push(x, y - 1);
    }

    // Khử viền: sprite gốc phóng 4x nên mọi chi tiết thật dày >= 4 px. Một hàng
    // xám/trắng chỉ dày 1 px nằm sát nền trong suốt bên dưới là viền răng cưa còn
    // sót lại từ nền trắng (thấy rõ dưới chân nhân vật) -> xóa.
    auto isLightGray = [](const Uint8* p) {
        const int mn = std::min({p[0], p[1], p[2]}), mx = std::max({p[0], p[1], p[2]});
        return p[3] > 0 && mn >= 130 && mx - mn < 20;
    };
    std::vector<int> fringe;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const Uint8* p = pixelAt(surface_, x, y);
            if (!isLightGray(p)) continue;
            const bool belowClear = (y + 1 >= h) || pixelAt(surface_, x, y + 1)[3] == 0;
            const bool aboveSame  = (y > 0) && SDL_memcmp(pixelAt(surface_, x, y - 1), p, 4) == 0;
            if (belowClear && !aboveSame) fringe.push_back(y * w + x);
        }
    for (int i : fringe) {
        Uint8* p = pixelAt(surface_, i % w, i / w);
        p[0] = p[1] = p[2] = p[3] = 0;
    }
}

SDL_Rect SpriteSheet::region(const std::string& name) const {
    auto it = regions_.find(name);
    if (it == regions_.end()) throw std::runtime_error("sprites.json khong co vung: " + name);
    return it->second;
}

Frame SpriteSheet::makeFrame(SDL_Rect area) const {
    // Kẹp vào trong ảnh
    const int x0 = std::max(area.x, 0), y0 = std::max(area.y, 0);
    const int x1 = std::min(area.x + area.w, surface_->w), y1 = std::min(area.y + area.h, surface_->h);

    int minX = x1, minY = y1, maxX = -1, maxY = -1;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (pixelAt(surface_, x, y)[3] > 0) {
                minX = std::min(minX, x); maxX = std::max(maxX, x);
                minY = std::min(minY, y); maxY = std::max(maxY, y);
            }
    if (maxX < 0) throw std::runtime_error("Khung hinh rong (khong co pixel nao)");

    // Điểm neo ngang = giữa 4 hàng pixel trên cùng (đỉnh mũ) -> nhân vật không bị
    // trượt ngang giữa các khung có độ rộng khác nhau (ví dụ khung bắn có tia lửa).
    int topMin = maxX, topMax = minX;
    for (int y = minY; y <= std::min(minY + 3, maxY); ++y)
        for (int x = minX; x <= maxX; ++x)
            if (pixelAt(surface_, x, y)[3] > 0) { topMin = std::min(topMin, x); topMax = std::max(topMax, x); }

    Frame f;
    f.src = {float(minX), float(minY), float(maxX - minX + 1), float(maxY - minY + 1)};
    f.pivot = {(topMin + topMax + 1) * 0.5f - minX, float(maxY - minY + 1)};
    return f;
}

std::vector<Frame> SpriteSheet::gridFrames(const std::string& name, int cols, int rows) const {
    const SDL_Rect r = region(name);
    std::vector<Frame> out;
    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < cols; ++col) {
            // Chia nguyên, ô cuối nhận phần dư
            const int x0 = r.x + r.w * col / cols, x1 = r.x + r.w * (col + 1) / cols;
            const int y0 = r.y + r.h * row / rows, y1 = r.y + r.h * (row + 1) / rows;
            out.push_back(makeFrame({x0, y0, x1 - x0, y1 - y0}));
        }
    return out;
}

Frame SpriteSheet::frameIn(const std::string& name, SDL_Rect sub) const {
    const SDL_Rect r = region(name);
    return makeFrame({r.x + sub.x, r.y + sub.y, sub.w, sub.h});
}
