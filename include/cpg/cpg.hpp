#ifndef CPG_HPP
#define CPG_HPP

#if defined __linux__ || defined __APPLE__
#include <sys/ioctl.h>
#include <unistd.h>
#elif _WIN32
#error Windows is not supported
#endif

#include <cassert>
#include <cmath>
#include <cstdio>

#include <array>
#include <chrono>
#include <iterator>
#include <memory>
#include <string>

namespace cpg {

namespace detail {
namespace {
template <class T>
uint8_t num_digits(T number) {
  uint8_t digits = 0;
  while (number) {
    number /= 10;
    digits++;
  }
  return digits;
}

void print_bar(double perc, int space_avail) {
  auto bar_len = static_cast<int>(perc / 10 * space_avail);
  auto frac_bar_len = bar_len % 10;
  bar_len /= 10;
  for (auto i = 0, end = bar_len; i < end; ++i) {
    putc('=', stderr);
  }
  auto blank_len = space_avail - bar_len;
  if (bar_len < space_avail) {
    if (frac_bar_len > 0) {
      putc(48 + frac_bar_len, stderr);
      blank_len -= 1;
    }
  }
  for (auto i = 0; i < blank_len; ++i) {
    putc(' ', stderr);
  }
}

void print_utf8_bar(double perc, int space_avail) {
  auto bar_len = static_cast<int>(perc / 100 * space_avail * 8);
  auto frac_bar_len = bar_len % 8;
  bar_len /= 8;

  for (auto i = 0, end = bar_len; i < end; ++i) {
    putc(0xE2, stderr);
    putc(0x96, stderr);
    putc(0x88, stderr);
  }
  auto blank_len = space_avail - bar_len;
  if (bar_len < space_avail) {
    if (frac_bar_len > 0) {
      putc(224 + (0x2590 - frac_bar_len) / 4096, stderr);
      putc(128 + (0x2590 - frac_bar_len) / 64 % 64, stderr);
      putc(128 + (0x2590 - frac_bar_len) % 64, stderr);
      blank_len -= 1;
    }
  }
  for (auto i = 0; i < blank_len; ++i) {
    putc(' ', stderr);
  }
}

int get_term_width() {
  if (isatty(fileno(stderr))) {
    struct winsize w;
    if (ioctl(0, TIOCGWINSZ, &w) < 0) {
      return -1;
    } else {
      return w.ws_col;
    }
  }
  return -1;
}

void clear_term_line(int num_cols) {
  putc('\r', stderr);
  for (auto i = 0; i < num_cols; ++i) {
    putc(' ', stderr);
  }
  putc('\r', stderr);
}

int format_unit(double num, std::array<char, 8>& buffer) {
  std::array<char, 8> units = {{'\0', 'K', 'M', 'G', 'T', 'P', 'E', 'Z'}};
  for (auto u : units) {
    if (std::abs(num) < 999.95) {
      if (std::abs(num) < 99.95) {
        if (std::abs(num) < 9.995) {
          return snprintf(buffer.data(), 8, "%1.2f%c", num, u);
        }
        return snprintf(buffer.data(), 8, "%2.1f%c", num, u);
      }
      return snprintf(buffer.data(), 8, "%3.0f%c", num, u);
    }
    num /= 1000;
  }
  return snprintf(buffer.data(), 8, "%3.1fY", num);
}
}
}

struct cpg_cfg {
  std::string desc;       // done
  std::size_t total = 0;  // done
  // float maxinterval = 10;  // not supported yet
  std::size_t miniters = 0;    // done
  float smoothing = 0.3f;      // done
  int ncols = -1;              // done
  std::size_t initial = 0;     // done
  std::string unit = "it";     // done
  float mininterval = 0.1f;    // done
  bool ascii = false;          // done
  bool disable = false;        // done
  bool unit_scale = false;     // done
  bool dynamic_ncols = false;  // done
  bool leave = true;           // done
  // int16_t position = -1; not supported yet
};

class progress_base {
 private:
  struct extra_data {
    std::size_t last_done_ = 0;
    double avg_speed_ = 0.0;
    std::chrono::time_point<std::chrono::system_clock> start_;
    std::chrono::time_point<std::chrono::system_clock> last_update_;
    uint8_t total_digits_ = 1;
    cpg_cfg cfg = {};
  };

 public:
  progress_base(cpg_cfg cfg)
      : done_(cfg.initial),
        next_update_(cfg.initial + 1),
        extra_(std::make_unique<extra_data>()) {
    extra_->start_ = std::chrono::system_clock::now();
    extra_->last_done_ = done_;
    extra_->last_update_ = std::chrono::system_clock::now();
    extra_->cfg = std::move(cfg);
    if (extra_->cfg.ncols == -1) {
      extra_->cfg.ncols = detail::get_term_width();
    }
    if (extra_->cfg.disable) {
      next_update_ = std::numeric_limits<std::size_t>::max();
    }
  }

  progress_base(progress_base&&) = default;

  progress_base& operator=(progress_base&&) = default;

  void set_description(std::string desc) { extra_->cfg.desc = std::move(desc); }

  void close();

  void refresh() { refresh_intern(); }

  void update(std::size_t steps = 1) {
    done_ += steps;
    if (done_ >= next_update_) {
      refresh();
    }
  }

 protected:
  ~progress_base() { close(); }

  std::size_t done_;
  std::size_t next_update_;
  std::unique_ptr<extra_data> extra_;

 private:
  void refresh_intern(int* written_chars = nullptr) {
    if (extra_->cfg.total != 0) {
      refresh_w_total(written_chars);
    } else {
      refresh_wo_total(written_chars);
    }
  }

  void refresh_wo_total(int* written_chars = nullptr);
  void refresh_w_total(int* written_chars = nullptr);

  double update_speed(
      const std::chrono::time_point<std::chrono::system_clock>& now) {
    auto elapsed = now - extra_->start_;
    auto elapsed_total_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
    // elapsed since last update
    auto elapsed_since_last =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            now - extra_->last_update_)
            .count();
    auto done_since_last = done_ - extra_->last_done_;
    double smoothing = static_cast<double>(extra_->cfg.smoothing);
    if (smoothing != 0.) {
      if (extra_->avg_speed_ != 0.0) {
        extra_->avg_speed_ =
            smoothing * elapsed_since_last /
                static_cast<double>(done_since_last * 1000000000) +
            (1.0 - smoothing) * extra_->avg_speed_;
      } else {
        extra_->avg_speed_ = elapsed_since_last /
                             static_cast<double>(done_since_last * 10000000000);
      }
    }
    auto it_s = 0.0;
    if (smoothing != 0.) {
      it_s = 1 / extra_->avg_speed_;
    } else {
      it_s = 1000000000.0 * done_ / elapsed_total_ns;
    }

    // dynamically determine next update based on the current rate
    if (extra_->cfg.miniters <= 0) {
      if (elapsed_total_ns <= 1'000'000) {
        next_update_++;
      } else {
        next_update_ =
            done_ +
            std::max(1ul,
                     static_cast<std::size_t>(
                         static_cast<double>(extra_->cfg.mininterval) * it_s));
      }
    } else {  // next step is already pre determined
      next_update_ += extra_->cfg.miniters;
    }
    return it_s;
  }
};

inline void progress_base::close() {
  if (extra_->cfg.disable) {
    return;
  }
  if (extra_->cfg.leave) {
    if (extra_->cfg.total != 0) {
      if (extra_->last_done_ < extra_->cfg.total) {
        refresh();
      }
    } else {
      refresh();
    }
    putc('\n', stderr);
    fflush(stderr);
  } else {
    putc('\r', stderr);
    if (extra_->cfg.ncols != -1) {
      for (auto i = 0; i < extra_->cfg.ncols; ++i) {
        putc(' ', stderr);
      }
      putc('\r', stderr);
    } else {
      int written_chars = 0;
      refresh_intern(&written_chars);
      for (auto i = 0; i < written_chars; ++i) {
        putc(' ', stderr);
      }
      putc('\r', stderr);
    }
  }
  extra_->cfg.disable = true;
}

inline void progress_base::refresh_wo_total(int* written_chars) {
  if (extra_->cfg.ncols != -1) {
    detail::clear_term_line(extra_->cfg.ncols);
  }
  auto now = std::chrono::system_clock::now();
  auto elapsed = now - extra_->start_;
  auto elapsed_h =
      std::chrono::duration_cast<std::chrono::hours>(elapsed).count();
  auto elapsed_min =
      std::chrono::duration_cast<std::chrono::minutes>(elapsed).count() -
      60 * elapsed_h;
  auto elapsed_s = static_cast<long>(
      std::chrono::duration_cast<std::chrono::seconds>(elapsed).count() -
      60 * elapsed_min);

  auto it_s = update_speed(now);

  if (extra_->cfg.ncols > 0) {
    if (extra_->cfg.dynamic_ncols) {
      extra_->cfg.ncols = detail::get_term_width();
      detail::clear_term_line(extra_->cfg.ncols);
    }
  }

  putc('\r', stderr);
  auto& desc = extra_->cfg.desc;
  if (!desc.empty()) {
    fprintf(stderr, "%s: ", desc.c_str());
  }

  // rbar
  char buffer[128];
  auto r_bar_size = 0;

  // frac format
  if (!extra_->cfg.unit_scale) {
    r_bar_size +=
        snprintf(buffer, 128, "%ld%s ", done_, extra_->cfg.unit.c_str());
  } else {
    std::array<char, 8> fmt_done;
    detail::format_unit(done_, fmt_done);
    r_bar_size += snprintf(buffer, 128, "%s%s ", fmt_done.data(),
                           extra_->cfg.unit.c_str());
  }
  if (elapsed_h > 0) {
    r_bar_size += snprintf(
        buffer + r_bar_size, static_cast<std::size_t>(128 - r_bar_size),
        "[%ld:%02ld:%02ld, ", elapsed_h, elapsed_min, elapsed_s);
  } else {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "[%02ld:%02ld, ", elapsed_min, elapsed_s);
  }
  // rate
  if (!extra_->cfg.unit_scale) {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%5.2f%s/s]", it_s, extra_->cfg.unit.c_str());
  } else {
    std::array<char, 8> fmt;
    detail::format_unit(it_s, fmt);
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%s%s/s]", fmt.data(), extra_->cfg.unit.c_str());
  }

  auto l_bar_size = 4;
  if (!desc.empty()) {
    l_bar_size += static_cast<int>(desc.size()) + 2;
  }
  fwrite(buffer, sizeof(char), static_cast<std::size_t>(r_bar_size), stderr);
  fflush(stderr);
  if (written_chars) {
    *written_chars = l_bar_size + r_bar_size;
  }
  extra_->last_done_ = done_;
  extra_->last_update_ = now;
}

inline void progress_base::refresh_w_total(int* written_chars) {
  auto total = extra_->cfg.total;
  auto perc = static_cast<double>(done_) * 100 / total;
  auto now = std::chrono::system_clock::now();

  // elapsed
  auto elapsed = now - extra_->start_;
  auto elapsed_h =
      std::chrono::duration_cast<std::chrono::hours>(elapsed).count();
  auto elapsed_min =
      std::chrono::duration_cast<std::chrono::minutes>(elapsed).count() -
      60 * elapsed_h;
  auto elapsed_s = static_cast<long>(
      std::chrono::duration_cast<std::chrono::seconds>(elapsed).count() -
      60 * elapsed_min - 3600 * elapsed_h);

  auto it_s = update_speed(now);

  // eta
  auto eta_total_s = static_cast<double>(total - done_) / done_ *
                     std::chrono::duration_cast<std::chrono::seconds>(elapsed);
  auto eta_h =
      std::chrono::duration_cast<std::chrono::hours>(eta_total_s).count();
  auto eta_min =
      std::chrono::duration_cast<std::chrono::minutes>(eta_total_s).count() -
      60 * eta_h;
  auto eta_s = static_cast<long>(
      std::chrono::duration_cast<std::chrono::seconds>(eta_total_s).count() -
      60 * eta_min - 3600 * eta_h);

  if (extra_->cfg.ncols > 0) {
    if (extra_->cfg.dynamic_ncols) {
      extra_->cfg.ncols = detail::get_term_width();
      detail::clear_term_line(extra_->cfg.ncols);
    }
  }
  putc('\r', stderr);
  auto& desc = extra_->cfg.desc;
  if (!desc.empty()) {
    fwrite(desc.c_str(), sizeof(char), desc.size(), stderr);
    putc(':', stderr);
    putc(' ', stderr);
  }
  fprintf(stderr, "%3.0f%%", perc);

  // rbar
  char buffer[128];
  auto r_bar_size = 0;
  // frac format
  if (!extra_->cfg.unit_scale) {
    r_bar_size += snprintf(buffer, 128, " %*ld/%ld ", extra_->total_digits_,
                           done_, total);
  } else {
    std::array<char, 8> fmt_done;
    std::array<char, 8> fmt_total;
    auto total_size = detail::format_unit(total, fmt_total);
    detail::format_unit(done_, fmt_done);
    r_bar_size += snprintf(buffer, 128, " %*s/%s ", total_size, fmt_done.data(),
                           fmt_total.data());
  }
  if (elapsed_h > 0) {
    r_bar_size += snprintf(
        buffer + r_bar_size, static_cast<std::size_t>(128 - r_bar_size),
        "[%ld:%02ld:%02ld<", elapsed_h, elapsed_min, elapsed_s);
  } else {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "[%02ld:%02ld<", elapsed_min, elapsed_s);
  }
  if (eta_h > 0) {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%ld:%02ld:%02ld, ", eta_h, eta_min, eta_s);
  } else {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%02ld:%02ld, ", eta_min, eta_s);
  }

  // rate
  if (!extra_->cfg.unit_scale) {
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%5.2f%s/s]", it_s, extra_->cfg.unit.c_str());
  } else {
    std::array<char, 8> fmt;
    detail::format_unit(it_s, fmt);
    r_bar_size += snprintf(buffer + r_bar_size,
                           static_cast<std::size_t>(128 - r_bar_size),
                           "%s%s/s]", fmt.data(), extra_->cfg.unit.c_str());
  }

  auto l_bar_size = 4;
  if (!desc.empty()) {
    l_bar_size += static_cast<int>(desc.size()) + 2;
  }
  auto bar_space_avail = 8;
  if (extra_->cfg.ncols > 0) {
    bar_space_avail =
        std::max(1, extra_->cfg.ncols - l_bar_size - r_bar_size - 2);
  }
  if (extra_->cfg.ncols != 0) {
    putc('|', stderr);
    if (extra_->cfg.ascii) {
      detail::print_bar(perc, bar_space_avail);
    } else {
      detail::print_utf8_bar(perc, bar_space_avail);
    }
    putc('|', stderr);
  }
  fwrite(buffer, sizeof(char), static_cast<std::size_t>(r_bar_size), stderr);
  fflush(stderr);
  if (written_chars) {
    *written_chars = l_bar_size + bar_space_avail + r_bar_size;
  }
  extra_->last_done_ = done_;
  extra_->last_update_ = now;
}

template <typename Iterator>
class progress : public progress_base {
 public:
  using base_iterator = Iterator;

 public:
  template <class BaseIt, bool is_arith = std::is_arithmetic<Iterator>::value>
  class iterator {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = typename std::iterator_traits<BaseIt>::value_type;
    using difference_type = std::ptrdiff_t;
    using pointer = typename std::iterator_traits<BaseIt>::pointer;
    using reference = typename std::iterator_traits<BaseIt>::reference;

    iterator(progress& prog, Iterator& it) : it_(it), prog_(prog) {}

    // prefix increment
    iterator& operator++() {
      ++it_;
      prog_.update();
      return *this;
    }

    // postfix increment
    iterator operator++(int) {
      iterator res(it_++);
      prog_.update();
      return res;
    }

    bool operator==(const iterator& rhs) const { return it_ == rhs.it_; }
    bool operator!=(const iterator& rhs) const { return it_ != rhs.it_; }

    reference operator*() const { return *it_; }

    pointer operator->() const { return &(*it_); }

   private:
    Iterator it_;
    progress& prog_;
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
      ++it_;
      prog_.update();
      return *this;
    }

    // postfix increment
    iterator operator++(int) {
      iterator res(it_++);
      prog_.update();
      return res;
    }

    bool operator==(const iterator& rhs) const { return it_ == rhs.it_; }
    bool operator!=(const iterator& rhs) const { return it_ != rhs.it_; }

    reference operator*() const { return it_; }

   private:
    progress& prog_;
    Iterator& it_;
  };

  progress(Iterator begin, Iterator end, cpg_cfg cfg)
      : progress_base(std::move(cfg)) {
    assert(begin <= end);
    begin_ = begin;
    end_ = end;
    if (this->extra_->cfg.total == 0) {
      this->extra_->cfg.total = static_cast<std::size_t>(end - begin);
    }
    this->extra_->total_digits_ = detail::num_digits(this->extra_->cfg.total);
  }

  progress(progress&&) = default;

  progress& operator=(progress&&) = default;

  iterator<Iterator> begin() { return iterator<Iterator>(*this, begin_); }

  iterator<Iterator> end() { return iterator<Iterator>(*this, end_); }

 private:
  Iterator begin_;
  Iterator end_;
};

template <>
class progress<void> : public progress_base {
 private:
  struct extra_data {
    std::chrono::time_point<std::chrono::system_clock> start_;
    uint8_t total_digits_ = 1;
    cpg_cfg cfg = {};
  };

 public:
  explicit progress(cpg_cfg cfg) : progress_base(std::move(cfg)) {}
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
auto cpg(Range&& range, const cpg_cfg& cfg = {})
    -> progress<decltype(begin(range))> {
  using std::begin;
  using std::end;
  return progress<decltype(begin(range))>(begin(range), end(range), cfg);
}

inline auto cpg(const cpg_cfg& cfg = {}) { return progress<void>(cfg); }
}

#endif  // CPG_HPP
