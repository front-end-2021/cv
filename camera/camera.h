#pragma once
struct Input {
	const bool* keys = nullptr;
	float mouseX = 0.0f, mouseY = 0.0f;
	bool  mouseInWindow = false;
};
class Camera {
public:
	float x = 0.0f;
	float y = 0.0f;
	float bottomInset = 0.0f;
	float topInset = 0.0f;
	float scrollSpeed = 700.0f; // px/giây, dùng chung cho phím mũi tên và chuột ở mép màn hình
	Camera(float startX, float startY);
	void ClampCamera(float px, float py, int windowW, int windowH, float worldW, float worldH);
	void UpdateCamera(const Input& in, float dt, int windowW, int windowH, float worldW, float worldH);
private:
	float edgeScrollMargin = 20.0f;
};
