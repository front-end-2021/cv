#pragma once

// Phe của một đơn vị. Các phe khác nhau luôn thù địch nhau; cùng phe thì không đánh nhau.
// Neutral = thú hoang (Deer, Lion, Elephant...: xem game/Wildlife.h): do AI điều khiển, không tính vào thắng / thua,
// không chọn được; giết chết thì để lại xác là nguồn thức ăn.
enum class Team { Player, Enemy, Neutral, Count };