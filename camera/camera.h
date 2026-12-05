#pragma once

// ---- Dữ liệu input của một khung hình (gom về một chỗ cho dễ truyền đi) ----
struct Input {
	const bool* keys = nullptr;
	float mouseX = 0.0f, mouseY = 0.0f; // tọa độ chuột trong cửa sổ
	bool  mouseInWindow = false;
};

class Camera {
public:
	float x = 0.0f;
	float y = 0.0f;
	// Phần đáy cửa sổ bị HUD che (pixel): camera được phép cuộn thêm ngần này xuống dưới đáy bản đồ để ô cuối cùng của bản đồ nằm ngay trên HUD, không bị HUD che mất.
	float bottomInset = 0.0f;
	// Phần đỉnh cửa sổ bị header che (pixel): camera được phép cuộn lên trên đỉnh bản đồ ngần này (y âm tối thiểu = -topInset)
	// để hàng ô đầu tiên của bản đồ nằm ngay dưới header, không bị header che mất.
	float topInset = 0.0f;

	Camera(float startX, float startY);
	void ClampCamera(float px, float py, int windowW, int windowH, float worldW, float worldH);
	void UpdateCamera(const Input& in, float dt, int windowW, int windowH, float worldW, float worldH);

private:
	float edgeScrollMargin = 20.0f; // bề rộng vùng mép màn hình kích hoạt cuộn
	float cameraSpeed = 700.0f;    // tốc độ cuộn camera (pixel/giây)
};
