#pragma once
#include <array>
#include <fstream>
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <sstream>

#include "geometry.hpp"

namespace fold {
struct Half {
  int face, index;
};
using Pair = std::array<Half, 2>;
struct Mesh {
  Polygon vertices;
  std::vector<std::vector<int>> faces;
  std::vector<Pair> edges;

  int vertex(Half h, int offset = 0) const {
    auto& f = faces[h.face];
    return f[(h.index + offset) % f.size()];
  }
  Point point(Half h, int offset = 0) const {
    return vertices[vertex(h, offset)];
  }
  void validate() {
    if (faces.size() < 4 || faces.size() > 100 || vertices.size() > 200)
      throw std::runtime_error("Use 4..100 faces and up to 200 vertices");
    std::map<std::pair<int, int>, std::vector<Half>> incidence;
    std::set<int> used;
    edges.clear();
    for (int i = 0; i < int(faces.size()); ++i) {
      auto& f = faces[i];
      if (f.size() < 3 || f.size() > 64 ||
          std::set<int>(f.begin(), f.end()).size() != f.size())
        throw std::runtime_error("Invalid face size or repeated vertex");
      for (auto v : f) {
        if (v < 0 || v >= int(vertices.size()))
          throw std::runtime_error("Vertex out of range");
        used.insert(v);
      }
      auto origin = vertices[f[0]];
      auto normal =
          (vertices[f[1]] - origin).cross(vertices[f[2]] - origin).unit();
      for (auto v : f)
        if (std::abs(normal.dot(vertices[v] - origin)) > eps)
          throw std::runtime_error("Non-planar face");
      for (int j = 0; j < int(f.size()); ++j) {
        Half h{i, j};
        auto a = point(h), b = point(h, 1);
        if ((b - a).length() < 0.01) throw std::runtime_error("Tiny edge");
        auto inside = normal.cross(b - a).unit();
        for (auto v : f)
          if (v != vertex(h) && v != vertex(h, 1) &&
              inside.dot(vertices[v] - a) <= eps)
            throw std::runtime_error("Faces must be strictly convex");
        incidence[std::minmax(vertex(h), vertex(h, 1))].push_back(h);
      }
    }
    for (const auto& [key, sides] : incidence) {
      if (sides.size() != 2 || vertex(sides[0]) != vertex(sides[1], 1))
        throw std::runtime_error("Need two opposite face edges per seam");
      edges.push_back({sides[0], sides[1]});
    }
    if (used.size() != vertices.size() ||
        vertices.size() + faces.size() != edges.size() + 2)
      throw std::runtime_error(
          "Expected a closed genus-zero mesh without isolated vertices");
  }
};

inline Mesh read(std::istream& input) {
  Mesh m;
  std::string line;
  while (std::getline(input, line)) {
    std::istringstream row(line.substr(0, line.find('#')));
    std::string op;
    if (!(row >> op)) continue;
    if (op == "v") {
      Point p;
      std::string extra;
      if (!(row >> p.x >> p.y >> p.z) || row >> extra ||
          !(std::max({std::abs(p.x), std::abs(p.y), std::abs(p.z)}) <= 10000))
        throw std::runtime_error("Bad vertex");
      m.vertices.push_back(p);
    } else if (op == "f") {
      std::vector<int> f;
      std::string token;
      while (row >> token) {
        size_t end;
        int index = std::stoi(token, &end);
        if (end != token.size() || index <= 0)
          throw std::runtime_error("Expected positive bare indices");
        f.push_back(index - 1);
      }
      m.faces.push_back(f);
    } else
      throw std::runtime_error("Only v and f records supported");
  }
  m.validate();
  return m;
}

struct Net {
  std::vector<Polygon> faces;
  std::vector<Pair> seams;
  std::vector<Half> hinges;
  Segment edge(Half h) const {
    const auto& poly = faces[h.face];
    return {poly[h.index], poly[(h.index + 1) % poly.size()]};
  }
  bool clear() const {
    for (size_t i = 0; i < faces.size(); ++i)
      for (size_t j = 0; j < i; ++j)
        if (overlaps(faces[i], faces[j])) return false;
    return true;
  }
};

// Map the oriented edge to an existing hinge, with the interior on its left.
inline Polygon flatten(const Mesh& mesh, Half h, Segment target) {
  auto a = mesh.point(h);
  auto u = (mesh.point(h, 1) - a).unit();
  auto v = u.cross(mesh.point(h, 2) - a).unit().cross(u);
  auto x = (target.b - target.a).unit();
  Polygon p;
  for (auto id : mesh.faces[h.face]) {
    auto d = mesh.vertices[id] - a;
    p.push_back(target.a + x * d.dot(u) + x.left() * d.dot(v));
  }
  return p;
}

inline Net unfold(const Mesh& mesh, unsigned seed) {
  auto edges = mesh.edges;
  std::mt19937 rng(seed);
  // Explicit Fisher-Yates for stable seed replay across standard libraries.
  for (size_t i = edges.size(); i > 1; --i)
    std::swap(edges[i - 1], edges[rng() % i]);
  Net net;
  net.faces.resize(mesh.faces.size());
  std::vector<int> parent(mesh.faces.size());
  std::iota(parent.begin(), parent.end(), 0);
  auto root = [&](int i) {
    while (parent[i] != i) i = parent[i];
    return i;
  };
  std::vector<std::vector<Pair>> tree(parent.size());
  for (auto [a, b] : edges) {
    if (root(a.face) == root(b.face)) {
      net.seams.push_back({a, b});
    } else {
      parent[root(a.face)] = root(b.face);
      tree[a.face].push_back({a, b});
      tree[b.face].push_back({b, a});
      net.hinges.push_back(a);
    }
  }
  if (net.hinges.size() + 1 != parent.size())
    throw std::runtime_error("Disconnected mesh");
  net.faces[0] = flatten(mesh, {0, 0}, {{0, 0}, {1, 0}});
  std::vector<int> queue{0};
  for (size_t i = 0; i < queue.size(); ++i) {
    for (auto [a, b] : tree[queue[i]]) {
      if (!net.faces[b.face].empty()) continue;
      auto seg = net.edge(a);
      net.faces[b.face] = flatten(mesh, b, {seg.b, seg.a});
      queue.push_back(b.face);
    }
  }
  return net;
}
}  // namespace fold
