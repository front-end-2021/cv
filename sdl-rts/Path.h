#pragma once
#include <cstddef>
#include <utility>
#include <vector>
#include "Common.h"
class Path {
public:
    Path() = default;
    explicit Path(std::vector<Waypoint> points) : pts_(std::move(points)) {}
    bool empty() const { return head_ >= pts_.size(); }
    std::size_t size() const { return empty() ? 0 : pts_.size() - head_; }
    const Waypoint& front() const { return pts_[head_]; }
    const Waypoint& back() const { return pts_.back(); }
    void pop_front() {
        if (empty()) return;
        if (++head_ >= pts_.size()) clear();
    }
    void clear() { pts_.clear(); head_ = 0; }
    void assign(std::vector<Waypoint> points) { pts_ = std::move(points); head_ = 0; }
    const Waypoint* begin() const { return pts_.data() + head_; }
    const Waypoint* end() const { return pts_.data() + pts_.size(); }
private:
    std::vector<Waypoint> pts_;
    std::size_t head_ = 0;
};
