#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <utility>

/*
 * How Function can hold any callable
 * ==================================
 *
 * Every lambda has its own type, so normally we can't keep different lambdas
 * in one variable type.  Function<int(int)> can hold any callable that takes
 * an int and returns an int.
 *
 * The trick is type erasure: the constructor is the last place that knows the
 * real type F.  There we do two things:
 *   1. store the callable in buf_, which is just raw bytes
 *   2. point table_ at a table of functions generated for F
 *
 * After that, F is forgotten.  buf_ doesn't know what it holds.  Only the
 * functions in the table know, and they cast the bytes back to F.
 *
 * There is one table per callable type, shared by all objects holding it.
 * It's a vtable maintained.
 *
 * Where the callable lives
 *   small (<= 32 bytes): buf_ = [ F ]
 *   big   (>  32 bytes): buf_ = [ F* ] ---> F on the heap
 */

// primary template: Function takes one type, the signature.
// no body, because only signatures like R(Args...) make sense.
template <typename Signature> class Function;

// specialization: splits int(int, int) into R = int, Args = int, int
template <typename R, typename... Args> class Function<R(Args...)> {
public:
  template <typename F> Function(F f) {
    if constexpr (fits<F>) {
      // if the size fits, store inline
      new (buf_) F(std::move(f));
    } else {
      // if size is large, store in the heap
      F *ptr = new F(std::move(f));
      new (buf_) F *(ptr);
    }

    // [IMPORTANT] generate the functions for type F
    table_ = &table_for<F>;

    // thats it, after this, the type F is forgotten
    // only the already generated functions use that type
  }

  Function() { table_ = &table_for_empty; }

  R operator()(Args... args) {
    return table_->call(buf_, std::forward<Args>(args)...);
  }

  explicit operator bool() const { return table_ != &table_for_empty; }

  Function(const Function &other) {
    table_ = other.table_;
    table_->copy(other.buf_, buf_);
  }

  // copy assignment: copy first, then move it in.
  // if the copy throws, our old callable is untouched.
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
      // hand over the address, and null the old one,
      // so the old Function's delete does nothing.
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
      // each Function needs its own callable on the heap.
      F *old = *static_cast<F *const *>(from);
      F *fresh = new F(*old);
      new (to) F *(fresh);
    }
  }

  static R empty_call(void *, Args &&...) { throw std::bad_function_call(); }

  static void empty_move(void *, void *) {}

  static void empty_copy(const void *, void *) {}

  static void empty_destroy(void *) {}

  // one slot for each operation that needs the real type
  template <typename F>
  static constexpr Table table_for = {
      &call_impl<F>,
      &destory_impl<F>,
      &move<F>,
      &copy<F>,
  };

  // table for "nothing stored", so operator() never needs an empty check.
  // calling it throws std::bad_function_call.
  static constexpr Table table_for_empty = {
      &empty_call,
      &empty_destroy,
      &empty_move,
      &empty_copy,
  };

  alignas(std::max_align_t) std::byte buf_[32];

  const Table *table_;
};
