#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <tuple>

#include "sheet.hpp"

using namespace fold;
namespace fs = std::filesystem;

unsigned number(const std::string& arg) {
  if (arg.empty() || arg.find_first_not_of("0123456789") != std::string::npos)
    throw std::runtime_error("Expected unsigned integer");
  auto n = std::stoull(arg);
  if (n > UINT32_MAX) throw std::runtime_error("Integer exceeds uint32");
  return n;
}

void benchmark(const Net& net) {
  if (!net.clear()) {
    std::cout << "overlap\n";
    return;
  }
  auto start = std::chrono::steady_clock::now();
  Problem problem(net);
  Solver solver(problem);
  auto best = solver.solve();
  auto nodes = solver.nodes;
  auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - start);
  auto uniform = solver.solve(true);
  auto single = solver.solve(false, true);
  auto greedy = solver.greedy();
  auto flat = Solver(problem, false).solve();
  for (auto& s : {best, uniform, single, greedy})
    if (s && !problem.valid(s.selected))
      throw std::runtime_error("Invalid solution");
  std::cout << std::fixed << std::setprecision(6) << "net," << net.seams.size();
  for (auto& s : {best, uniform, single, greedy, flat})
    std::cout << "," << s.depth << "," << s.area / area_unit;
  std::cout << "," << problem.valid(flat.selected) << "," << nodes << ","
            << elapsed.count() << "\n";
}

void save(const fs::path& path, const std::string& svg) {
  auto staging = path;
  staging += ".part";
  if (!fs::create_directory(staging))
    throw std::runtime_error("Output staging directory already exists");
  auto file = staging / "sheet.svg";
  try {
    std::ofstream output(file);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output << svg;
    output.close();
    fs::rename(file, path);
  } catch (...) {
    std::error_code error;
    fs::remove(file, error);
    fs::remove(staging, error);
    throw;
  }
  fs::remove(staging);
}

void export_best(const Mesh& mesh, unsigned first, unsigned count,
                 const fs::path& path) {
  if (!count || count > 10000 || first > UINT32_MAX - (count - 1))
    throw std::runtime_error("Use 1..10000 seeds without uint32 overflow");
  Solution best;
  unsigned chosen = first;
  std::string svg;
  for (unsigned i = 0; i < count; ++i) {
    auto net = unfold(mesh, first + i);
    if (!net.clear()) continue;
    Problem problem(net);
    auto trial = Solver(problem).solve();
    if (std::tie(trial.depth, trial.area) <= std::tie(best.depth, best.area))
      continue;
    if (!problem.valid(trial.selected))
      throw std::runtime_error("Invalid solution");
    best = trial;
    chosen = first + i;
    std::ostringstream output;
    Sheet(output).write(net, problem, best, chosen);
    svg = output.str();
  }
  if (!best)
    throw std::runtime_error(
        "No complete assignment. Try another seed range or scale.");
  save(path, svg);
  std::cout << "Seed " << chosen << " | " << mesh.faces.size() << " faces | "
            << best.selected.size() << " seams\n";
  std::cout << std::fixed << std::setprecision(2) << "Minimum depth "
            << best.depth << " mm | contact " << best.area / area_unit
            << " mm^2\n";
}

int main(int argc, char** argv) {
  try {
    if (argc < 3 || argc > 5)
      throw std::runtime_error(
          "Usage: foldseat mesh.obj seed [sheet.svg [count]]");
    std::ifstream input(argv[1]);
    if (!input) throw std::runtime_error("Cannot open OBJ");
    auto mesh = read(input);
    auto seed = number(argv[2]);
    if (argc == 3) {
      benchmark(unfold(mesh, seed));
    } else {
      fs::path path = argv[3];
      if (path.extension() != ".svg" ||
          (fs::exists(path) && fs::equivalent(path, argv[1])))
        throw std::runtime_error("Use a separate .svg output");
      export_best(mesh, seed, argc == 5 ? number(argv[4]) : 1, path);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
