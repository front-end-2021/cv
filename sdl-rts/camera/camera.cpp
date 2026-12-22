#include "camera.h"
#include "../Utils.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
Camera::Camera(float startX, float startY) : x(startX), y(startY) { }
float Camera::ViewW(int windowW) const {
    return static_cast<float>(windowW) / zoom;
}
float Camera::ViewH(int windowH) const {
    return std::max(0.0f, static_cast<float>(windowH) - bottomInset - topInset) / zoom;
}
float Camera::MinZoomFor(int windowW, int windowH, float worldW, float worldH) const {
    const float visibleW = static_cast<float>(windowW);
    const float visibleH = std::max(0.0f, static_cast<float>(windowH) - bottomInset - topInset);
    float fit = kMinZoom;
    if (worldW > 0.0f) fit = std::max(fit, visibleW / worldW);
    if (worldH > 0.0f) fit = std::max(fit, visibleH / worldH);
    return std::min(1.0f, fit);
}
void Camera::ClampCamera(float px, float py, int windowW, int windowH, float worldW, float worldH) {
    const float maxX = std::max(0.0f, worldW - ViewW(windowW));
    const float minY = -topInset / zoom;
    const float maxY = std::max(minY, worldH - (static_cast<float>(windowH) - bottomInset) / zoom);
    x = std::clamp(px, 0.0f, maxX);
    y = std::clamp(py, minY, maxY);
}
void Camera::CenterOn(float wx, float wy, int windowW, int windowH, float worldW, float worldH) {
    const float centerY = (topInset + static_cast<float>(windowH) - bottomInset) * 0.5f;
    ClampCamera(wx - static_cast<float>(windowW) * 0.5f / zoom, wy - centerY / zoom, windowW, windowH, worldW, worldH);
}
bool Camera::SetZoomAt(float newZoom, float screenX, float screenY, int windowW, int windowH, float worldW, float worldH) {
    if (!std::isfinite(newZoom)) return false;
    const float lo = MinZoomFor(windowW, windowH, worldW, worldH);
    newZoom = std::clamp(newZoom, lo, std::max(lo, kMaxZoom));
    if (std::abs(newZoom - zoom) < 1e-5f) return false;
    const float anchorX = ToWorldX(screenX);
    const float anchorY = ToWorldY(screenY);
    zoom = newZoom;
    ClampCamera(anchorX - screenX / zoom, anchorY - screenY / zoom, windowW, windowH, worldW, worldH);
    return true;
}
void Camera::UpdateCamera(const Input& in, float dt, int windowW, int windowH, float worldW, float worldH) {
    const float step = 1.0f;
    float dx = Utils::Axis(in.keys, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT);
    float dy = Utils::Axis(in.keys, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN);
    if (in.mouseInWindow) {
        if (in.mouseX < edgeScrollMargin)                     dx -= step;
        if (in.mouseX > static_cast<float>(windowW) - edgeScrollMargin) dx += step;
        if (in.mouseY < edgeScrollMargin)                     dy -= step;
        if (in.mouseY > static_cast<float>(windowH) - edgeScrollMargin) dy += step;
    }
    dx = std::clamp(dx, -step, step);
    dy = std::clamp(dy, -step, step);
    Utils::NormalizeDirection(dx, dy);
    // Tốc độ tính theo pixel màn hình nên khi thu nhỏ, camera đi được xa hơn trên bản đồ.
    const float speed = std::max(0.0f, scrollSpeed) / zoom;
    ClampCamera(x + dx * speed * dt, y + dy * speed * dt, windowW, windowH, worldW, worldH);
}
