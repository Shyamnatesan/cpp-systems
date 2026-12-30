

#include "shyam/design/function.hpp"
#include "shyam/design/type_erasure.hpp"

#include <cassert>
#include <memory>
#include <vector>

int add(int a, int b) { return a + b; }

int main() {
  auto position = std::make_shared<int>(0);
  {
    std::vector<AnyStrategy> strategies;
    strategies.push_back(MarketMaker{position});
    strategies.push_back(Momentum{std::make_unique<double>(0.0)});

    for (auto &s : strategies) {
      s.on_quote(Quote{99.0, 101.0});
    }

    for (auto &s : strategies) {
      s.on_fill(Fill{100, 50.25});
    }

    assert(*position == 100);
    assert(position.use_count() == 2);

    strategies[0] = Momentum{std::make_unique<double>(0.0)};
    assert(position.use_count() == 1);
  }
  assert(position.use_count() == 1);

  Function<int(int, int)> f = add;
  assert(f(2, 3) == 5);

  auto count = std::make_shared<int>(0);
  {
    std::array<int, 100> big{};
    big[99] = 7;
    Function<int()> h = [big, count] { return big[99]; };
    Function<int()> h2 = h; // copy
    assert(h() == 7 && h2() == 7);
    assert(count.use_count() == 3);

    Function<int()> h3 = std::move(h);
    assert(h3() == 7);
    assert(count.use_count() == 3);
  }
  assert(count.use_count() == 1);

  std::cout << "all good\n";
}
