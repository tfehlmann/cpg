#ifndef CPG_HPP
#define CPG_HPP

#include <cstdio>

#include <chrono>
#include <iterator>

namespace cpg {

namespace detail {
namespace {
template <class T>
uint8_t num_digits(T number) {
  int digits = 0;
  while (number) {
    number /= 10;
    digits++;
  }
  return digits;
}
}
}

template <typename Iterator>
class progress {
 public:
  class iterator {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = typename std::iterator_traits<Iterator>::value_type;
    using difference_type = std::ptrdiff_t;
    using pointer = typename std::iterator_traits<Iterator>::pointer;
    using reference = typename std::iterator_traits<Iterator>::reference;

    iterator(progress& prog, Iterator& it) : prog_(prog), it_(it) {}

    // prefix increment
    iterator& operator++() {
      prog_.update();
      ++it_;
      return *this;
    }

    // postfix increment
    iterator operator++(int) {
      prog_.update();
      return iterator(it_++);
    }

    bool operator==(const iterator& rhs) const { return it_ == rhs.it_; }
    bool operator!=(const iterator& rhs) const { return it_ != rhs.it_; }

    reference operator*() const { return *it_; }

    pointer operator->() const { return &(*it_); }

   private:
    progress& prog_;
    Iterator& it_;
  };

  progress(Iterator begin, Iterator end)
      : begin_(begin),
        end_(end),
        total_(end - begin),
        start_(std::chrono::system_clock::now()),
        total_digits_(detail::num_digits(end - begin)) {}

  iterator begin() { return iterator(*this, begin_); }

  iterator end() { return iterator(*this, end_); }

  void update() {
    auto done = total_ - static_cast<std::size_t>(end_ - begin_);
    auto perc = static_cast<double>(done) * 100 / total_;
    if (perc - last_perc_ > 0.01) {
      last_perc_ = perc;
      auto now = std::chrono::system_clock::now();
      auto elapsed = now - start_;
      auto elapsed_min =
          std::chrono::duration_cast<std::chrono::minutes>(elapsed).count();
      auto elapsed_s =
          std::chrono::duration_cast<std::chrono::seconds>(elapsed).count() -
          60 * elapsed_min;
      auto elapsed_total_ms =
          std::chrono::duration_cast<std::chrono::milliseconds>(elapsed)
              .count();
      auto eta_total_s =
          static_cast<double>(total_ - done) / done *
          std::chrono::duration_cast<std::chrono::seconds>(elapsed);
      auto eta_min =
          std::chrono::duration_cast<std::chrono::minutes>(eta_total_s).count();
      auto eta_s = std::chrono::duration_cast<std::chrono::seconds>(eta_total_s)
                       .count() -
                   60 * eta_min;
      auto it_s = 1000.0 * done / elapsed_total_ms;
      printf("\r%5.2f%% [", perc);
      for (auto i = 0u, end = static_cast<unsigned int>(perc+5) / 5; i < end;
           ++i) {
        printf("=");
      }
      for (auto i = static_cast<unsigned int>(perc+5) / 5; i < 20; ++i) {
        printf(" ");
      }
      printf("] %*lu/%lu [%02d:%02d<%02d:%02d, %.2fit/s]", total_digits_, done,
             total_, elapsed_min, elapsed_s, eta_min, eta_s, it_s);
      fflush(stdout);
    }
  }

 private:
  Iterator begin_;
  Iterator end_;
  std::size_t total_;
  std::chrono::time_point<std::chrono::system_clock> start_;
  uint8_t total_digits_;
  double last_perc_;
};

template <typename Iterator>
progress<Iterator> cpg(Iterator begin, Iterator end) {
  return progress<Iterator>(begin, end);
}
}

#endif  // CPG_HPP
