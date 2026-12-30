#pragma once

#include <cstddef>
#include <iostream>
#include <memory>
#include <utility>

struct Quote {
  double bid;
  double ask;
};

struct Fill {
  int qty;
  double px;
};

// assume strategy written by one team
struct MarketMaker {
  std::shared_ptr<int> position;
  void on_quote(const Quote &q) {
    std::cout << "MM mid " << (q.bid + q.ask) / 2 << "\n";
  }
  void on_fill(const Fill &f) { *position += f.qty; }
};

// strategy written by another team
struct Momentum {
  std::unique_ptr<double> last_bid;
  void on_quote(const Quote &q) { *last_bid = q.bid; }
  void on_fill(const Fill &f) {
    std::cout << "Momentum fill " << f.qty << "\n";
  }
};

// type erasure
class AnyStrategy {
public:
  template <typename F> AnyStrategy(F f) {
    static_assert(sizeof(F) <= sizeof(buf_), "strategy too big for the buffer");
    new (buf_) F(std::move(f));
    table_ = &table_for<F>;
  }

  void on_quote(const Quote &quote) { table_->on_quote(buf_, quote); }

  void on_fill(const Fill &fill) { table_->on_fill(buf_, fill); }

  AnyStrategy(const AnyStrategy &) = delete;
  AnyStrategy &operator=(const AnyStrategy &) = delete;

  AnyStrategy(AnyStrategy &&other) noexcept {
    table_ = other.table_;
    table_->move(other.buf_, buf_);
  }

  AnyStrategy &operator=(AnyStrategy &&other) noexcept {
    if (this == &other) {
      return *this;
    }

    table_->destroy(buf_);
    table_ = other.table_;
    table_->move(other.buf_, buf_);
    return *this;
  }

  ~AnyStrategy() { table_->destroy(buf_); }

private:
  struct Table {
    void (*on_quote)(void *, const Quote &quote);
    void (*on_fill)(void *, const Fill &fill);
    void (*destroy)(void *);
    void (*move)(void *, void *);
  };

  template <typename F>
  static void on_quote_impl(void *obj, const Quote &quote) {
    F *f = static_cast<F *>(obj);
    f->on_quote(quote);
  }

  template <typename F> static void on_fill_impl(void *obj, const Fill &fill) {
    F *f = static_cast<F *>(obj);
    f->on_fill(fill);
  }

  template <typename F> static void destroy_impl(void *obj) {
    F *f = static_cast<F *>(obj);
    f->~F();
  }

  template <typename F> static void move_impl(void *from, void *to) {
    F *old = static_cast<F *>(from);
    new (to) F(std::move(*old));
  }

  template <typename F>
  static constexpr Table table_for = {
      &on_quote_impl<F>,
      &on_fill_impl<F>,
      &destroy_impl<F>,
      &move_impl<F>,
  };

  alignas(std::max_align_t) std::byte buf_[32];
  const Table *table_;
};
