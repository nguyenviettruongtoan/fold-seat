#pragma once
#include <iomanip>

#include "solver.hpp"

namespace fold {
class Sheet {
  std::ostream& out;
  double x0 = 1e100, y0 = 1e100, x1 = -1e100, y1 = -1e100;
  void include(const Polygon& poly) {
    for (auto p : poly) {
      x0 = std::min(x0, p.x);
      y0 = std::min(y0, p.y);
      x1 = std::max(x1, p.x);
      y1 = std::max(y1, p.y);
    }
  }
  void fill(const Polygon& poly, const char* color) {
    out << "<polygon fill='" << color << "' points='";
    for (auto p : poly) out << p.x << "," << p.y << " ";
    out << "'/>\n";
  }
  void line(Segment s, bool score = false) {
    out << "<path d='M" << s.a.x << " " << s.a.y << "L" << s.b.x << " " << s.b.y
        << "' class='" << (score ? "fold" : "cut") << "'/>\n";
  }
  void label(Point p, int index, double size, const char* color) {
    out << "<text x='" << p.x << "' y='" << p.y + size * .35
        << "' text-anchor='middle' fill='" << color << "' font-size='" << size
        << "'>" << index << "</text>\n";
  }

 public:
  explicit Sheet(std::ostream& stream) : out(stream) {}
  void write(const Net& net, const Problem& problem, const Solution& solution,
             unsigned seed) {
    for (auto& face : net.faces) include(face);
    std::vector<Tab> tabs;
    for (size_t i = 0; i < net.seams.size(); ++i) {
      tabs.push_back(problem.tabs[i][solution.selected[i]]);
      include(tabs.back().flat);
    }
    double width = std::max(146., x1 - x0 + 16), height = y1 - y0 + 47;
    out << std::fixed << std::setprecision(6)
        << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width
        << "mm' height='" << height << "mm' viewBox='0 0 " << width << " "
        << height << "'>\n"
        << "<title>FoldSeat assembly sheet, seed " << seed << "</title>\n"
        << "<style>text{font-family:Arial,sans-serif}.cut{stroke:#142e39;"
           "stroke-width:.40}.fold{stroke:#245d70;stroke-width:.28;stroke-"
           "dasharray:1.5 1}</style>\n"
        << "<rect width='100%' height='100%' fill='white'/>"
        << "<text x='7' y='10' font-size='6' font-weight='bold' "
           "fill='#132d3e'>FoldSeat</text>"
        << "<text x='" << width - 7
        << "' y='9.5' text-anchor='end' font-size='3.3' fill='#2b5465'>"
        << tabs.size() << " seams  /  " << solution.depth << " mm minimum  /  "
        << std::setprecision(1) << solution.area / area_unit << " mm²</text>\n"
        << std::setprecision(6)
        << "<text x='7' y='17' font-size='3' fill='#315766'>Cut solid lines. "
           "Score dashes. Match each teal tab to its numbered gold "
           "seat.</text>\n"
        << "<g transform='translate(" << (width - x1 - x0) * 0.5 << " "
        << 25 - y0 << ")'>\n";
    for (auto& face : net.faces) fill(face, "#eef4f6");
    for (auto& tab : tabs) {
      fill(tab.flat, "#207c78");
      fill(tab.seat, "#f7d38d");
    }
    for (auto h : net.hinges) line(net.edge(h), true);
    for (size_t i = 0; i < tabs.size(); ++i) {
      auto& tab = tabs[i];
      auto& p = tab.flat;
      line({p[0], p[1]}, true);
      for (int k = 1; k < 4; ++k) line({p[k], p[(k + 1) % 4]});
      line(net.edge(net.seams[i][1 - tab.side]));
      auto center = [](const Polygon& poly) {
        return (poly[0] + poly[1] + poly[2] + poly[3]) * .25;
      };
      double size = std::min(3.6, tab.depth * .48);
      label(center(tab.flat), i + 1, size, "white");
      label(center(tab.seat), i + 1, size, "#59401d");
    }
    out << "</g>\n<text x='7' y='" << height - 7
        << "' font-size='3' fill='#315766'>Seed " << seed
        << "  /  Print at 100%  /  Check the scale bar</text>"
        << "<path class='cut' fill='none' d='M" << width - 27 << " "
        << height - 9 << "v2h20v-2'/>"
        << "<text x='" << width - 17 << "' y='" << height - 10
        << "' font-size='2.7' text-anchor='middle'>20 mm</text></svg>\n";
  }
};
}  // namespace fold
