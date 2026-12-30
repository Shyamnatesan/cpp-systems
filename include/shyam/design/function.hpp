#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <utility>

template <typename Signature> class Function;

template <typename R, typename... Args> class Function<R(Args...)> {
public:
  template <typename F> Function(F f) {

    if constexpr (fits<F>) {
      new (buf_) F(std::move(f));
    } else {
      F *ptr = new F(std::move(f));
      new (buf_) F *(ptr);
    }

    table_ = &table_for<F>;
  }

  Function() { table_ = &table_for_empty; }

  explicit operator bool() const { return table_ != &table_for_empty; }

  Function(const Function &other) {
    table_ = other.table_;
    table_->copy(other.buf_, buf_);
  }

  Function &operator=(const Function &other) {
    if (this == &other) {
      return *this;
    }

    Function temp = other;
    *this = std::move(temp);
    return *this;
  }

  Function(Function &&other) noexcept {
    table_ = other.table_;
    table_->move(other.buf_, buf_);
  }

  Function &operator=(Function &&other) noexcept {
    if (this == &other) {
      return *this;
    }

    table_->destroy(buf_);
    table_ = other.table_;
    table_->move(other.buf_, buf_);
    return *this;
  }

  R operator()(Args... args) {
    return table_->call(buf_, std::forward<Args>(args)...);
  }

  ~Function() { table_->destroy(buf_); }

private:
  template <typename F> static constexpr bool fits = sizeof(F) <= 32;

  struct Table {
    R (*call)(void *, Args &&...);
    void (*destroy)(void *);
    void (*move)(void *, void *);
    void (*copy)(const void *, void *);
  };

  template <typename F> static R call_impl(void *obj, Args &&...args) {
    if constexpr (fits<F>) {
      F *f = static_cast<F *>(obj);
      return (*f)(std::forward<Args>(args)...);
    } else {
      F **f = static_cast<F **>(obj);
      return (**f)(std::forward<Args>(args)...);
    }
  }

  template <typename F> static void destory_impl(void *obj) {
    if constexpr (fits<F>) {
      F *f = static_cast<F *>(obj);
      f->~F();
    } else {
      F **f = static_cast<F **>(obj);
      delete *f;
    }
  }

  template <typename F> static void move(void *from, void *to) {
    if constexpr (fits<F>) {
      F *old = static_cast<F *>(from);
      new (to) F(std::move(*old));
    } else {
      F **old = static_cast<F **>(from);
      new (to) F *(*old);
      *old = nullptr;
    }
  }

  template <typename F> static void copy(const void *from, void *to) {
    if constexpr (fits<F>) {
      const F *old = static_cast<const F *>(from);
      new (to) F(*old);
    } else {
      F *old = *static_cast<F *const *>(from);
      F *fresh = new F(*old);
      new (to) F *(fresh);
    }
  }

  static R empty_call(void *, Args &&...) { throw std::bad_function_call(); }

  static void empty_move(void *, void *) {}

  static void empty_copy(const void *, void *) {}

  static void empty_destroy(void *) {}

  template <typename F>
  static constexpr Table table_for = {
      &call_impl<F>,
      &destory_impl<F>,
      &move<F>,
      &copy<F>,
  };

  static constexpr Table table_for_empty = {
      &empty_call,
      &empty_destroy,
      &empty_move,
      &empty_copy,
  };

  // later use smart pointer for heap
  alignas(std::max_align_t) std::byte buf_[32];

  const Table *table_;
};
