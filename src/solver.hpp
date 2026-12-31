#pragma once
#include <bit>
#include <cstdint>

#include "mesh.hpp"

namespace fold {
using Mask = std::uint64_t;
using Area = std::int64_t;
using Domains = std::vector<Mask>;
constexpr int max_depth = 12;
constexpr double area_unit = 1e6;
inline Mask bit(int j) { return Mask{1} << j; }
struct Tab {
  int side, depth, receiver;
  double taper;
  Area area;
  Polygon flat, seat;
  bool fits;
};

inline bool conflict(const Tab& a, const Tab& b, bool seats) {
  return overlaps(a.flat, b.flat) ||
         (seats && a.receiver == b.receiver && overlaps(a.seat, b.seat));
}

inline std::vector<Tab> candidates(const Net& net, Pair seam) {
  std::vector<Tab> choices;
  for (int side : {0, 1}) {
    auto base = net.edge(seam[side]);
    auto other = seam[1 - side];
    double len = base.length();
    for (int d = 2; d <= max_depth; d += 2)
      for (double taper : {0.65, 1.05, 1.8}) {
        double inset = d * taper;
        if (2 * inset + eps >= len) continue;
        auto flat = base.flap(-d, inset);
        bool clear = true;
        for (auto& poly : net.faces)
          if (overlaps(poly, flat)) {
            clear = false;
            break;
          }
        if (!clear) continue;
        auto seat = net.edge(other).flap(d, inset);
        choices.push_back({side, d, other.face, taper,
                           std::llround(area_unit * d * (len - inset)), flat,
                           seat, contains(net.faces[other.face], seat)});
      }
  }
  // Low bits always have the highest area, with a stable tie break.
  std::stable_sort(
      choices.begin(), choices.end(),
      [](const auto& a, const auto& b) { return a.area > b.area; });
  return choices;
}

struct Problem {
  std::vector<std::vector<Tab>> tabs;
  explicit Problem(const Net& net) {
    if (!net.clear())
      throw std::runtime_error("Overlapping net. Choose a different seed.");
    for (auto seam : net.seams) tabs.push_back(candidates(net, seam));
  }
  bool valid(const std::vector<int>& selected) const {
    if (selected.size() != tabs.size()) return false;
    for (size_t i = 0; i < tabs.size(); ++i) {
      const auto& a = tabs[i].at(selected[i]);
      if (!a.fits) return false;
      for (size_t j = 0; j < i; ++j)
        if (conflict(a, tabs[j][selected[j]], true)) return false;
    }
    return true;
  }
};

struct Solution {
  int depth = 0;
  Area area = 0;
  std::vector<int> selected;
  explicit operator bool() const { return !selected.empty(); }
};

class Solver {
  const Problem& problem;
  bool seats;
  // blocked[i][a][j] encodes forbidden choices on j if i takes a.
  std::vector<std::vector<Domains>> blocked;
  std::vector<std::vector<int>> neighbors;
  Solution best;

  Domains initial(int depth, bool uniform, bool single) const {
    Domains domains(problem.tabs.size());
    for (size_t i = 0; i < domains.size(); ++i) {
      for (size_t j = 0; j < problem.tabs[i].size(); ++j) {
        auto& tab = problem.tabs[i][j];
        if ((seats && !tab.fits) || tab.depth < depth ||
            (uniform && tab.depth != depth) || (single && tab.taper != 1.05))
          continue;
        domains[i] |= bit(j);
      }
    }
    return domains;
  }

  bool supported(int i, int a, const Domains& active) const {
    for (int j : neighbors[i])
      if (!(active[j] & ~blocked[i][a][j])) return false;
    return true;
  }

  // A surviving earlier choice has >= area. If it bans a subset of
  // the same live alternatives, substituting it preserves every completion.
  bool dominated(int i, int a, const Domains& active) const {
    for (Mask earlier = active[i] & (bit(a) - 1); earlier;
         earlier &= earlier - 1) {
      int b = std::countr_zero(earlier);
      bool subset = true;
      for (int j : neighbors[i]) {
        if (active[j] & blocked[i][b][j] & ~blocked[i][a][j]) {
          subset = false;
          break;
        }
      }
      if (subset) return true;
    }
    return false;
  }

  bool reduce(Domains& active) const {
    bool changed;
    do {
      changed = false;
      for (int i = 0; i < int(active.size()); ++i) {
        for (Mask choices = active[i]; choices; choices &= choices - 1) {
          int a = std::countr_zero(choices);
          if (!supported(i, a, active) || dominated(i, a, active)) {
            active[i] &= ~bit(a);
            changed = true;
          }
        }
        if (!active[i]) return false;
      }
    } while (changed);
    return true;
  }

  void search(Domains active, int depth) {
    ++nodes;
    if (!reduce(active)) return;
    int branch = -1, width = 65;
    Area upper = 0;
    for (int i = 0; i < int(active.size()); ++i) {
      int count = std::popcount(active[i]);
      upper += problem.tabs[i][std::countr_zero(active[i])].area;
      if (count > 1 &&
          (count < width || (count == width &&
                             neighbors[i].size() > neighbors[branch].size()))) {
        branch = i;
        width = count;
      }
    }
    if (upper <= best.area) return;
    if (branch < 0) {
      best = {depth, upper, {}};
      for (auto domain : active)
        best.selected.push_back(std::countr_zero(domain));
      return;
    }
    for (Mask choices = active[branch]; choices; choices &= choices - 1) {
      active[branch] = bit(std::countr_zero(choices));
      search(active, depth);
      if (best.area == upper) break;
    }
  }

 public:
  std::uint64_t nodes = 0;
  explicit Solver(const Problem& p, bool check_seats = true)
      : problem(p), seats(check_seats) {
    int n = p.tabs.size();
    blocked.resize(n);
    neighbors.resize(n);
    for (int i = 0; i < n; ++i) {
      if (p.tabs[i].size() > 64)
        throw std::runtime_error("Domain exceeds bit capacity");
      blocked[i].resize(p.tabs[i].size(), Domains(n));
      for (int j = 0; j < i; ++j) {
        bool linked = false;
        for (size_t a = 0; a < p.tabs[i].size(); ++a)
          for (size_t b = 0; b < p.tabs[j].size(); ++b) {
            if (!conflict(p.tabs[i][a], p.tabs[j][b], seats)) continue;
            blocked[i][a][j] |= bit(b);
            blocked[j][b][i] |= bit(a);
            linked = true;
          }
        if (linked) {
          neighbors[i].push_back(j);
          neighbors[j].push_back(i);
        }
      }
    }
  }

  Solution solve(bool uniform = false, bool single = false) {
    nodes = 0;
    best = {};
    for (int d = max_depth; d >= 2; d -= 2) {
      search(initial(d, uniform, single), d);
      if (best) break;
    }
    return best;
  }

  Solution greedy() const {
    for (int d = max_depth; d >= 2; d -= 2) {
      auto active = initial(d, false, false);
      Solution trial{max_depth, 0, {}};
      for (size_t i = 0; i < active.size(); ++i) {
        if (!active[i]) break;
        int a = std::countr_zero(active[i]);
        const auto& tab = problem.tabs[i][a];
        trial.selected.push_back(a);
        trial.area += tab.area;
        trial.depth = std::min(trial.depth, tab.depth);
        for (int j : neighbors[i]) active[j] &= ~blocked[i][a][j];
      }
      if (trial.selected.size() == active.size()) return trial;
    }
    return {};
  }
};
}  // namespace fold
