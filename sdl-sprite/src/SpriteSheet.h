#pragma once
#include <SDL3/SDL.h>

#include <string>
#include <unordered_map>
#include <vector>

// Một khung hình đã cắt sẵn trên texture.
struct Frame {
    SDL_FRect src{};   // vùng bao sát (tight bbox) của khung trên texture
    SDL_FPoint pivot{}; // điểm neo, tính trong hệ tọa độ của src:
                        //   x = giữa đỉnh mũ, y = mép dưới (chân chạm đất)
};

// Đọc atlas PNG + file JSON mô tả các vùng (định dạng như sprites.json).
// Nền trắng/trong suốt được xóa bằng flood fill từ mép vào, nên các điểm
// trắng bắt sáng nằm bên trong nhân vật vẫn được giữ nguyên.
class SpriteSheet {
public:
    SpriteSheet() = default;
    ~SpriteSheet();
    SpriteSheet(const SpriteSheet&) = delete;
    SpriteSheet& operator=(const SpriteSheet&) = delete;

    // Ném std::runtime_error nếu lỗi.
    void load(SDL_Renderer* renderer, const std::string& pngPath, const std::string& jsonPath);

    SDL_Rect region(const std::string& name) const;

    // Chia một vùng thành lưới cols x rows ô đều nhau, đọc theo hàng (trái->phải, trên->dưới).
    std::vector<Frame> gridFrames(const std::string& name, int cols, int rows) const;

    // Lấy một khung trong vùng con `sub` (tọa độ tương đối với vùng `name`).
    Frame frameIn(const std::string& name, SDL_Rect sub) const;

    SDL_Texture* texture() const { return texture_; }

private:
    void clearBackground();
    Frame makeFrame(SDL_Rect area) const;

    SDL_Surface* surface_ = nullptr; // giữ lại bản RGBA để dò pixel
    SDL_Texture* texture_ = nullptr;
    std::unordered_map<std::string, SDL_Rect> regions_;
};
