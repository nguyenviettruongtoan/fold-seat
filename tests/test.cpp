#include <cassert>
#include <iostream>

#include "solver.hpp"
using namespace fold;

// Independent half-plane clipping oracle. Normalize clip winding first.
double area(const Polygon& p) {
  double twice = 0;
  for (size_t i = 0; i < p.size(); ++i)
    twice += p[i].cross(p[(i + 1) % p.size()]).z;
  return twice / 2;
}

double intersection(Polygon subject, Polygon clip) {
  if (area(clip) < 0) std::reverse(clip.begin(), clip.end());
  for (size_t i = 0; i < clip.size(); ++i) {
    Polygon next;
    auto a = clip[i], n = (clip[(i + 1) % clip.size()] - a).left();
    for (size_t j = 0; j < subject.size(); ++j) {
      auto p = subject[j], q = subject[(j + 1) % subject.size()];
      double u = n.dot(p - a), v = n.dot(q - a);
      if (u >= 0) next.push_back(p);
      if ((u < 0) != (v < 0)) next.push_back(p + (q - p) * (u / (u - v)));
    }
    subject = next;
  }
  return std::abs(area(subject));
}

void geometry() {
  Polygon square{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  Segment edge{{0, 0}, {10, 0}};
  assert(!overlaps(square, edge.flap(-3, 1)));
  assert(contains(square, edge.flap(3, 1)));
  assert(!contains(square, edge.flap(11, 1)));
  assert(overlaps(square, square));
  std::mt19937 gen(81);
  std::uniform_real_distribution<double> coord(-15, 15);
  for (int i = 0; i < 5000; ++i) {
    Point p{coord(gen), coord(gen)};
    auto a =
        Segment{p, p + Point{coord(gen), coord(gen)}.unit() * 8}.flap(4, 1);
    assert(overlaps(a, square) == (intersection(a, square) > 1e-9));
    assert(overlaps(a, square) == overlaps(square, a));
  }
}

using Score = std::pair<int, Area>;
Score brute(const Problem& p, size_t i, std::vector<int>& indices, int depth,
            Area sum) {
  if (i == p.tabs.size()) {
    if (p.valid(indices)) return {depth, sum};
    return {};
  }
  Score best{};
  for (size_t j = 0; j < p.tabs[i].size(); ++j) {
    auto& t = p.tabs[i][j];
    indices.push_back(j);
    best = std::max(
        best, brute(p, i + 1, indices, std::min(depth, t.depth), sum + t.area));
    indices.pop_back();
  }
  return best;
}

void optimization() {
  std::ifstream file("examples/box.obj");
  auto box = read(file);
  std::mt19937 gen(47);
  int checked = 0;
  for (int seed = 200; seed < 320; ++seed) {
    auto net = unfold(box, seed);
    assert(net.clear() && net.seams.size() == 7 && net.hinges.size() == 5);
    for (auto seam : net.seams)
      assert(std::abs(net.edge(seam[0]).length() - net.edge(seam[1]).length()) <
             eps);
    Problem problem(net);
    auto s = Solver(problem).solve();
    assert(problem.valid(s.selected));
    for (size_t i = 0; i < s.selected.size(); ++i) {
      auto& t = problem.tabs[i][s.selected[i]];
      for (auto& face : net.faces) assert(intersection(t.flat, face) < eps);
      assert(std::abs(intersection(t.seat, net.faces[t.receiver]) -
                      t.area / area_unit) < eps);
      for (size_t j = 0; j < i; ++j) {
        auto& other = problem.tabs[j][s.selected[j]];
        assert(intersection(t.flat, other.flat) < eps);
        if (t.receiver == other.receiver)
          assert(intersection(t.seat, other.seat) < eps);
      }
    }
    // Subsample each sorted domain so enumerating all products is practical.
    for (auto& options : problem.tabs) {
      while (options.size() > 3)
        options.erase(options.begin() + gen() % options.size());
    }
    auto restricted = Solver(problem).solve();
    std::vector<int> selected;
    auto expected = brute(problem, 0, selected, max_depth, 0);
    assert(expected == Score(restricted.depth, restricted.area));
    ++checked;
  }
  std::istringstream tetra(
      "v 8 8 8\nv -8 -8 8\nv -8 8 -8\nv 8 -8 -8\nf 1 2 3\nf 1 3 4\nf 1 4 2\nf "
      "2 4 3\n");
  auto mesh = read(tetra);
  for (int seed = 0; seed < 16; ++seed) {
    Problem p(unfold(mesh, seed));
    auto s = Solver(p).solve();
    std::vector<int> selected;
    assert(brute(p, 0, selected, max_depth, 0) == Score(s.depth, s.area));
    ++checked;
  }
  std::cout << checked
            << " exhaustive comparisons and 5000 geometry trials passed\n";
}
int main() {
  geometry();
  optimization();
}
