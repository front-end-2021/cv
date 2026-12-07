#include "Utils.h"
#include <SDL3/SDL.h>
#include <cmath>
float Utils::Axis(const bool* keys, SDL_Scancode neg, SDL_Scancode pos) {
    return (keys[pos] ? 1.0f : 0.0f) - (keys[neg] ? 1.0f : 0.0f);
};
void Utils::NormalizeDirection(float& dx, float& dy) {
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > 0.0f) { dx /= len; dy /= len; }
};
std::string Utils::AssetPath(const std::string& subDir) {
    const char* basePath = SDL_GetBasePath();
    return basePath ? std::string(basePath) + subDir : subDir;
}
