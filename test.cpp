#include <cmath>

#include <chrono>
#include <iostream>
#include <numeric>
#include <thread>
#include <vector>

#include <cpg/cpg.hpp>

template <typename precision = std::chrono::milliseconds,
          typename clock_type = std::chrono::high_resolution_clock>
class timer {
 public:
  timer() : start_(clock_type::now()) {}

  typename precision::rep elapsed() {
    auto end = clock_type::now();
    auto elapsed = std::chrono::duration_cast<precision>(end - start_);
    return elapsed.count();
  }

  void reset() { start_ = clock_type::now(); }

 private:
  typename clock_type::time_point start_;
};

using namespace std::chrono_literals;

namespace {
double fun1() {
  std::vector<int> v(1000000);
  std::iota(v.begin(), v.end(), 1);
  auto sum = 0.0;
  for (auto i : v) {
    sum += std::sqrt(i);
    sum = std::log(sum);
  }
  return sum;
}

double prog_fun1() {
  std::vector<int> v(1000000);
  std::iota(v.begin(), v.end(), 1);
  auto sum = 0.0;
  cpg::cpg_cfg cfg = {};
  cfg.desc = "Test";
  cfg.leave = true;
  cfg.dynamic_ncols = false;
  cfg.ascii = false;
  cfg.mininterval = 0.1f;
  for (auto i : cpg::cpg(v, cfg)) {
    sum += std::sqrt(i);
    sum = std::log(sum);
  }
  return sum;
}

void speed1() {
  std::size_t reps = 10ul;
  auto res = fun1();  // warmup
  timer<std::chrono::microseconds> t;
  for (auto i = 0ul; i < reps; ++i) {
    res += fun1();
  }
  auto elapsed = static_cast<double>(t.elapsed()) / reps;
  auto res2 = prog_fun1();
  t.reset();
  for (auto i = 0ul; i < reps; ++i) {
    res2 += prog_fun1();
  }
  auto elapsed2 = static_cast<double>(t.elapsed()) / reps;
  if (res != res2) {
    std::cerr << "Results have to be identical!" << std::endl;
    return;
  }
  auto diff = std::abs(elapsed - elapsed2);
  if (diff > 10000) {
    std::cout << "The time difference is too large! (with progbar: " << elapsed2 << "us vs without progbar: "
              << elapsed << "us)" << diff << std::endl;
  }
}

double fun2() {
  auto sum = 0.0;
  for (auto i = 1; i < 200000000; ++i) {
    sum += std::sqrt(i);
    sum = std::log(sum);
  }
  return sum;
}

double prog_fun2() {
  auto sum = 0.0;
  cpg::cpg_cfg cfg;
  cfg.smoothing = 0.3;
  cfg.mininterval = 0.1;
  cfg.unit = "op";
  cfg.unit_scale = true;
  for (auto i : cpg::cpg(1, 1000000000, cfg)) {
    sum += std::sqrt(i);
    sum = std::log(sum);
  }
  return sum;
}

void speed2() {
  std::size_t reps = 10ul;
  auto res = fun2();  // warmup
  timer<std::chrono::microseconds> t;
  for (auto i = 0ul; i < reps; ++i) {
    res += fun2();
  }
  auto elapsed = static_cast<double>(t.elapsed()) / reps;
  auto res2 = prog_fun2();
  t.reset();
  for (auto i = 0ul; i < reps; ++i) {
    res2 += prog_fun2();
  }
  auto elapsed2 = static_cast<double>(t.elapsed()) / reps;
  if (res != res2) {
    std::cerr << "Results have to be identical!" << std::endl;
    return;
  }
  auto diff = std::abs(elapsed - elapsed2);
  if (diff > 10) {
    std::cout << "The time difference is too large! (" << elapsed2 << " vs "
              << elapsed << ")" << std::endl;
  }
}

void prog_fun3() {
  cpg::cpg_cfg cfg;
  cfg.total = 20000000;
  auto prog = cpg::cpg(cfg);
  for (auto i = 0; i < 10000000; ++i) {
    prog.update(2);
  }
}

double prog_fun4() {
  cpg::cpg_cfg cfg;
  cfg.unit_scale = true;
  cfg.desc = "Test 4";
  double sum = 0.;
  auto prog = cpg::cpg(cfg);
  for (auto i = 1; i < 200000000; ++i) {
    prog.update(1);
    sum += std::sqrt(i);
    sum = std::log(sum);
  }
  return sum;
}

void speed4() {
  std::size_t reps = 1ul;
  auto res = fun2();  // warmup
  timer<std::chrono::milliseconds> t;
  for (auto i = 0ul; i < reps; ++i) {
     res += fun2();
  }
  auto elapsed = static_cast<double>(t.elapsed()) / reps;
  auto res2 = prog_fun4();
  t.reset();
  for (auto i = 0ul; i < reps; ++i) {
    res2 += prog_fun4();
  }
  auto elapsed2 = static_cast<double>(t.elapsed()) / reps;
  if (res != res2) {
    std::cerr << "Results have to be identical!" << std::endl;
    return;
  }
  auto diff = std::abs(elapsed - elapsed2);
  if (diff > 600) {
    std::cout << "The time difference is too large! (with progbar: " << elapsed2 << "ms vs without progbar: "
              << elapsed << "ms)" << std::endl;
  }
}
}

int main(int argc, char* argv[]) {
  std::cout << "--------------------- Short test ---------------------" << std::endl;
  speed1();
  //      speed2();
  prog_fun3();
  std::cout << "--------------------- Long test ---------------------" << std::endl;
  speed4();
  return 0;
}
