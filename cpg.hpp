#ifndef CPG_HPP
#define CPG_HPP

#ifdef __linux__
#include <sys/ioctl.h>
#include <unistd.h>
#elif _WIN32
#error Windows is not supported
#endif

#include <cstdio>

#include <chrono>
#include <iterator>
#include <memory>
#include <string>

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

void print_bar(float perc, unsigned int space_avail) {
  auto bar_len = static_cast<unsigned int>(perc / 10 * space_avail);
  auto frac_bar_len = bar_len % 10;
  bar_len /= 10;
  for (auto i = 0u, end = bar_len; i < end; ++i) {
    putchar('=');
  }
  int blank_len = space_avail - bar_len;
  if (bar_len < space_avail) {
    if (frac_bar_len > 0) {
      putchar(48 + frac_bar_len);
      blank_len -= 1;
    }
  }
  for (auto i = 0; i < blank_len; ++i) {
    putchar(' ');
  }
}

void print_utf8_bar(float perc, unsigned int space_avail) {
  auto bar_len = static_cast<unsigned int>(perc / 100 * space_avail * 8);
  auto frac_bar_len = bar_len % 8;
  bar_len /= 8;

  for (auto i = 0u, end = bar_len; i < end; ++i) {
    putchar(0xE2);
    putchar(0x96);
    putchar(0x88);
  }
  int blank_len = space_avail - bar_len;
  if (bar_len < space_avail) {
    if (frac_bar_len > 0) {
      putchar(224 + (0x2590 - frac_bar_len) / 4096);
      putchar(128 + (0x2590 - frac_bar_len) / 64 % 64);
      putchar(128 + (0x2590 - frac_bar_len) % 64);
      blank_len -= 1;
    }
  }
  for (auto i = 0; i < blank_len; ++i) {
    putchar(' ');
  }
}

int get_term_width() {
  if (isatty(fileno(stdout))) {
    struct winsize w;
    ioctl(0, TIOCGWINSZ, &w);
    if (w.ws_col < 0) {
      return -1;
    } else {
      return w.ws_col;
    }
  }
  return -1;
}

void clear_term_line(int num_cols) {
  putchar('\r');
  for (auto i = 0; i < num_cols; ++i) {
    putchar(' ');
  }
  putchar('\r');
}
}
}

struct cpg_cfg {
  std::string desc;  // done
  int64_t total = -1;
  bool leave = true;  // done
  int ncols = -1;     // done
  float mininterval = 0.1;
  float maxinterval = 10;
  int64_t miniters = -1;
  bool ascii = false;  // done
  bool disable = false;
  std::string unit = "it";
  bool unit_scale = false;
  bool dynamic_ncols = false;  // done
  float smoothing = 0.3;
  int64_t initial = 0;
  int16_t position = -1;
};

template <typename Iterator>
class progress {
 private:
  struct extra_data {
    std::chrono::time_point<std::chrono::system_clock> start_;
    std::chrono::time_point<std::chrono::system_clock> last_update_;
    uint8_t total_digits_ = 1;
    double last_perc_ = 0;
    double min_perc_ = 1;
    cpg_cfg cfg = {};
  };

 public:
  template <class BaseIt, bool is_arith = std::is_arithmetic<Iterator>::value>
  class iterator {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = typename std::iterator_traits<BaseIt>::value_type;
    using difference_type = std::ptrdiff_t;
    using pointer = typename std::iterator_traits<BaseIt>::pointer;
    using reference = typename std::iterator_traits<BaseIt>::reference;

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

  template <class BaseIt>
  class iterator<BaseIt, true> {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = BaseIt;
    using difference_type = std::ptrdiff_t;
    using pointer = BaseIt*;
    using reference = BaseIt&;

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

    reference operator*() const { return it_; }

   private:
    progress& prog_;
    Iterator& it_;
  };

  progress(Iterator begin, Iterator end, cpg_cfg cfg)
      : begin_(begin),
        end_(end),
        total_(end - begin),
        last_done_(0),
        min_iter_(0),
        extra_(std::make_unique<extra_data>()) {
    min_iter_ = std::max(
        1ul, static_cast<std::size_t>(extra_->min_perc_ * total_ / 100));
    extra_->total_digits_ = detail::num_digits(end - begin);
    extra_->start_ = std::chrono::system_clock::now();
    extra_->cfg = std::move(cfg);
    if (extra_->cfg.ncols == -1) {
      extra_->cfg.ncols = detail::get_term_width();
    }
  }

  progress(progress&&) = default;

  ~progress() { close(); }

  progress& operator=(progress&&) = default;

  iterator<Iterator> begin() { return iterator<Iterator>(*this, begin_); }

  iterator<Iterator> end() { return iterator<Iterator>(*this, end_); }

  void set_description(std::string desc) { extra_->cfg.desc = std::move(desc); }

  void close() {
    if (extra_->cfg.leave) {
      if (last_done_ < total_) {
        refresh();
      }
      putchar('\n');
      fflush(stdout);
    } else {
      putchar('\r');
      if (extra_->cfg.ncols != -1) {
        for (auto i = 0; i < extra_->cfg.ncols; ++i) {
          putchar(' ');
        }
        putchar('\r');
      } else {
        int written_chars = 0;
        refresh(&written_chars);
        for (auto i = 0; i < written_chars; ++i) {
          putchar(' ');
        }
        putchar('\r');
      }
    }
  }

  void refresh(int* written_chars = nullptr) {
    auto done = total_ - static_cast<std::size_t>(end_ - begin_);
    last_done_ = done;
    auto perc = static_cast<double>(done) * 100 / total_;
    extra_->last_perc_ = perc;
    auto now = std::chrono::system_clock::now();
    extra_->last_update_ = now;
    auto elapsed = now - extra_->start_;
    auto elapsed_h =
        std::chrono::duration_cast<std::chrono::hours>(elapsed).count();
    auto elapsed_min =
        std::chrono::duration_cast<std::chrono::minutes>(elapsed).count() -
        60 * elapsed_h;
    auto elapsed_s =
        std::chrono::duration_cast<std::chrono::seconds>(elapsed).count() -
        60 * elapsed_min;
    auto elapsed_total_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    auto eta_total_s =
        static_cast<double>(total_ - done) / done *
        std::chrono::duration_cast<std::chrono::seconds>(elapsed);
    auto eta_min =
        std::chrono::duration_cast<std::chrono::minutes>(eta_total_s).count();
    auto eta_s =
        std::chrono::duration_cast<std::chrono::seconds>(eta_total_s).count() -
        60 * eta_min;
    auto it_s = 1000.0 * done / elapsed_total_ms;
    if (extra_->cfg.ncols > 0) {
      if (extra_->cfg.dynamic_ncols) {
        extra_->cfg.ncols = detail::get_term_width();
        detail::clear_term_line(extra_->cfg.ncols);
      }
    }
    putchar('\r');
    auto& desc = extra_->cfg.desc;
    if (!desc.empty()) {
      printf("%s: ", desc.c_str());
    }
    printf("%3.0f%%", perc);

    // rbar
    char buffer[128];
    auto r_bar_size = 0l;
    if (elapsed_h > 0) {
      r_bar_size =
          snprintf(buffer, 128, " %*lu/%lu [%d:%02d:%02d<%02d:%02d, %5.2fit/s]",
                   extra_->total_digits_, done, total_, elapsed_h, elapsed_min,
                   elapsed_s, eta_min, eta_s, it_s);
    } else {
      r_bar_size =
          snprintf(buffer, 128, " %*lu/%lu [%02d:%02d<%02d:%02d, %5.2fit/s]",
                   extra_->total_digits_, done, total_, elapsed_min, elapsed_s,
                   eta_min, eta_s, it_s);
    }

    long l_bar_size = desc.size() + 6;
    auto bar_space_avail = 8;
    if (extra_->cfg.ncols > 0) {
      bar_space_avail =
          std::max(1l, extra_->cfg.ncols - l_bar_size - r_bar_size - 2);
    }
    if (extra_->cfg.ncols != 0) {
      putchar('|');
      if (extra_->cfg.ascii) {
        detail::print_bar(perc, bar_space_avail);
      } else {
        detail::print_utf8_bar(perc, bar_space_avail);
      }
      putchar('|');
    }
    fwrite(buffer, sizeof(char), r_bar_size, stdout);
    fflush(stdout);
    if (written_chars) {
      *written_chars = l_bar_size + bar_space_avail + r_bar_size;
    }
  }

  void update() {
    // maybe measure time for one it for a few steps and then determine how many
    // it need to be done to get updates every X seconds
    auto done = total_ - static_cast<std::size_t>(end_ - begin_);
    if (done >= last_done_ + min_iter_) {
      // auto now = std::chrono::system_clock::now();
      //    auto elapsed_since_last = now - extra_->last_update_;
      //    if (std::chrono::duration_cast<std::chrono::milliseconds>(
      //            elapsed_since_last)
      //            .count() > 100) {
      refresh();
    }
  }

 private:
  Iterator begin_;
  Iterator end_;
  std::size_t total_;
  std::size_t last_done_;
  std::size_t min_iter_;
  std::unique_ptr<extra_data> extra_;
};

template <>
class progress<void> {
 private:
  struct extra_data {
    std::chrono::time_point<std::chrono::system_clock> start_;
    std::chrono::time_point<std::chrono::system_clock> last_update_;
    uint8_t total_digits_ = 1;
    double last_perc_ = 0;
    double min_perc_ = 1;
    cpg_cfg cfg = {};
  };

 public:
  explicit progress(cpg_cfg cfg)
      : done(0), extra_(std::make_unique<extra_data>()) {
    extra_->cfg = std::move(cfg);
  }

 private:
  std::size_t done;
  std::unique_ptr<extra_data> extra_;
};

template <typename Iterator>
auto cpg(Iterator begin, Iterator end, const cpg_cfg& cfg = {}) {
  return progress<Iterator>(begin, end, cfg);
}

template <typename Iterator,
          typename = std::enable_if_t<std::is_arithmetic<Iterator>::value>>
auto cpg(Iterator end, const cpg_cfg& cfg = {}) {
  return progress<Iterator>(decltype(end)(), end, cfg);
}

template <typename Range, typename = void>
auto cpg(Range& range, const cpg_cfg& cfg = {}) {
  using std::begin;
  using std::end;
  return progress<decltype(begin(range))>(begin(range), end(range), cfg);
}

auto cpg(const cpg_cfg& cfg = {}) { return progress<void>(cfg); }
}

#endif  // CPG_HPP
