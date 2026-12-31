#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace fold {
constexpr double eps = 1e-6;
struct Point {
  double x = 0, y = 0, z = 0;
  Point operator+(Point b) const { return {x + b.x, y + b.y, z + b.z}; }
  Point operator-(Point b) const { return {x - b.x, y - b.y, z - b.z}; }
  Point operator*(double d) const { return {x * d, y * d, z * d}; }
  double dot(Point b) const { return x * b.x + y * b.y + z * b.z; }
  Point cross(Point b) const {
    return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
  }
  double length() const { return std::sqrt(dot(*this)); }
  Point unit() const {
    double len = length();
    if (len < eps) throw std::runtime_error("Degenerate vector");
    return (*this) * (1 / len);
  }
  Point left() const { return {-y, x, 0}; }
};
using Polygon = std::vector<Point>;

inline bool contains(const Polygon& face, const Polygon& tab) {
  for (size_t i = 0; i < face.size(); ++i) {
    auto normal = (face[(i + 1) % face.size()] - face[i]).unit().left();
    for (auto p : tab)
      if (normal.dot(p - face[i]) < -eps) return false;
  }
  return true;
}

// Contact is legal. Both polygons must be convex and have nonzero edges.
inline bool separated(const Polygon& a, const Polygon& b) {
  for (size_t i = 0; i < a.size(); ++i) {
    auto axis = (a[(i + 1) % a.size()] - a[i]).unit().left();
    double amin = 1e100, amax = -1e100, bmin = 1e100, bmax = -1e100;
    for (auto p : a) {
      amin = std::min(amin, axis.dot(p));
      amax = std::max(amax, axis.dot(p));
    }
    for (auto p : b) {
      bmin = std::min(bmin, axis.dot(p));
      bmax = std::max(bmax, axis.dot(p));
    }
    if (amax <= bmin + eps || bmax <= amin + eps) return true;
  }
  return false;
}
inline bool overlaps(const Polygon& a, const Polygon& b) {
  return !separated(a, b) && !separated(b, a);
}

struct Segment {
  Point a, b;
  double length() const { return (b - a).length(); }
  // Positive depth extends inside a CCW face. Inset is measured along the base.
  Polygon flap(double depth, double inset) const {
    auto along = (b - a).unit();
    auto rise = along.left() * depth;
    return {a, b, b - along * inset + rise, a + along * inset + rise};
  }
};
}  // namespace fold
