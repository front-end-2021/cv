#pragma once
#include "TileMap.h"

// ===========================================================================
// Đường nhìn (line of sight). Công trình, cây (gỗ và quả) và đá che tầm nhìn; nước và mỏ vàng thì không (xem TileMap::BlocksSight, ResourceBlocksSight).
// Dùng CHUNG cho mọi lính của cả hai phe và cho công trình:
//   - sương mù chiến trường: mỗi lính / công trình phe ta chỉ làm sáng các ô mà nó có đường nhìn tới (game/Fog.cpp)
//   - kẻ địch chỉ tự phát hiện lính phe ta khi có đường nhìn tới nó (game/Ai.cpp)
//
// Đường nhìn từ điểm A tới điểm B là đoạn thẳng AB. Nó bị chặn nếu đi xuyên qua một ô che nào đó, TRỪ ô chứa A và ô chứa B (nên bức tường / thân cây
// vẫn được nhìn thấy, chỉ phần nằm sau nó là khuất). Đoạn đi đúng qua góc chung của bốn ô thì chỉ bị chặn khi CẢ HAI ô che hai bên đường chéo đều là vật che
// (hai vật che chéo nhau thì không lọt qua khe được; sượt qua một góc đơn lẻ thì vẫn thấy). Không xét lính khác: lính không che lính.
// Đường nhìn đối xứng: A thấy B thì B thấy A.
// ===========================================================================
namespace sight {
    // Các ô KHÔNG tính là vật che với người nhìn này: thường là chính hình chữ nhật của công trình đang nhìn ra từ trong lòng nó. w = 0: không có ô nào.
    struct IgnoreRect {
        int row = 0;
        int col = 0;
        int w = 0;
        int h = 0;
        bool Contains(int r, int c) const { return r >= row && r < row + h && c >= col && c < col + w; }
    };

    // Từ điểm (x0, y0) có nhìn thấy điểm (x1, y1) không (toạ độ thế giới). Bản đồ rỗng thì không có vật che nào nên luôn thấy; điểm lệch ra ngoài bản đồ được kéo vào mép.
    // false chỉ khi toạ độ không hợp lệ (NaN / vô cực) hoặc bị vật che chặn.
    bool HasSightLine(const TileMap& map, float x0, float y0, float x1, float y1, const IgnoreRect& ignore = IgnoreRect());
}
