#pragma once
struct Input {
	const bool* keys = nullptr;
	float mouseX = 0.0f, mouseY = 0.0f;
	bool  mouseInWindow = false;
};
// x, y là tọa độ THẾ GIỚI của góc trên-trái cửa sổ. zoom = số pixel màn hình cho 1 pixel thế giới:
//   screen = (world - camera) * zoom,  world = camera + screen / zoom.
class Camera {
public:
	static constexpr float kMinZoom = 0.35f;
	static constexpr float kMaxZoom = 2.0f;
	static constexpr float kWheelZoomStep = 1.15f; // mỗi nấc lăn chuột nhân/chia zoom cho số này
	float x = 0.0f;
	float y = 0.0f;
	float zoom = 1.0f;
	float bottomInset = 0.0f;
	float topInset = 0.0f;
	float scrollSpeed = 700.0f; // px MÀN HÌNH/giây, cho phím mũi tên và chuột đá mép màn
	Camera(float startX, float startY);
	float ToWorldX(float screenX) const { return x + screenX / zoom; }
	float ToWorldY(float screenY) const { return y + screenY / zoom; }
	float ToScreenX(float worldX) const { return (worldX - x) * zoom; }
	float ToScreenY(float worldY) const { return (worldY - y) * zoom; }
	// Bề rộng / cao (theo pixel thế giới) của vùng nhìn thấy giữa thanh trên và bảng dưới.
	float ViewW(int windowW) const;
	float ViewH(int windowH) const;
	// Zoom nhỏ nhất cho phép: không thu nhỏ quá mức bản đồ vừa khít vùng nhìn (nhưng không ép > 1).
	float MinZoomFor(int windowW, int windowH, float worldW, float worldH) const;
	void ClampCamera(float px, float py, int windowW, int windowH, float worldW, float worldH);
	void CenterOn(float wx, float wy, int windowW, int windowH, float worldW, float worldH);
	// Đổi zoom, giữ điểm thế giới nằm dưới (screenX, screenY) đứng yên. Trả về true nếu zoom đổi.
	bool SetZoomAt(float newZoom, float screenX, float screenY, int windowW, int windowH, float worldW, float worldH);
	void UpdateCamera(const Input& in, float dt, int windowW, int windowH, float worldW, float worldH);
private:
	float edgeScrollMargin = 20.0f;
};
