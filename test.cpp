#include "cpg.hpp"

#include <iostream>
#include <vector>

#include <cmath>

#include <chrono>
#include <thread>

using namespace std::chrono_literals;

int main(int argc, char* argv[]) {
  std::vector<int> v(100000);
  auto prog = cpg::cpg(v.begin(), v.end());
  auto sum = 0.0;
  for (auto i : prog) {
    sum += std::sqrt(i);
    std::this_thread::sleep_for(1ns);
  }
  std::cout << sum << std::endl;
  return 0;
}
