#include "shyam/io/fast_read_reverse_write.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <ratio>

int main() {
  auto in = shyam::io::MemoryMappedFile{EXPERIMENT_DIR "/data/big_input.txt"};
  auto out = shyam::io::MemoryMappedFile{EXPERIMENT_DIR "/data/big_output.txt",
                                         true, in.size()};
  const char *src = in.data();
  char *dst = out.data();
  const std::size_t n = in.size();
  std::size_t line_begin = 0;

  // i tried two ways of reversing the lines.
  // on linux the buffered version was a bit faster, on macos reverse_copy was a
  // bit faster. so the ranking is not stable across machines. both are fine.
  //
  // ---------------------------------------------------------------------
  // STD::REVERSE_COPY() version
  //
  // linux (warm cache, output deleted each run, -O3 -march=native):
  //   ~0.83 s elapsed, ~0.33 s user, ~7.40 B instructions
  // macos: ~310 ms
  //
  auto start = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < n; ++i) {
    if (src[i] != '\n') {
      continue;
    }
    std::reverse_copy(src + line_begin, src + i, dst + line_begin);
    dst[i] = '\n';
    line_begin = i + 1;
  }
  if (line_begin < n) {
    std::reverse_copy(src + line_begin, src + n, dst + line_begin);
  }
  auto end = std::chrono::steady_clock::now();
  std::cout << std::chrono::duration<double, std::milli>(end - start).count()
            << " ms\n";
  //
  //
  // ----------------------------------------------------------------
  // BUFFERED VERSION
  // i thought copying each line into a stack buffer first would cut cache
  // misses (because reverse walks backwards and the prefetcher doesn't like
  // that). turns out L1-dcache-load-misses were basically the same. the only
  // real difference was instruction count.
  //
  // linux: ~0.77 s elapsed, ~0.25 s user, ~6.38 B instructions
  // macos: ~335 ms
  //
  // auto start = std::chrono::steady_clock::now();
  // char buf[4096];
  // for (std::size_t i = 0; i < n; ++i) {
  //   if (src[i] != '\n') {
  //     continue;
  //   }
  //   const std::size_t len = i - line_begin;
  //   std::memcpy(buf, src + line_begin, len);
  //   for (std::size_t j = 0; j < len; ++j) {
  //     dst[line_begin + j] = buf[len - 1 - j];
  //   }
  //   dst[i] = '\n';
  //   line_begin = i + 1;
  // }
  // if (line_begin < n) {
  //   const std::size_t len = n - line_begin;
  //   std::memcpy(buf, src + line_begin, len);
  //   for (std::size_t j = 0; j < len; ++j) {
  //     dst[line_begin + j] = buf[len - 1 - j];
  //   }
  // }
  // auto end = std::chrono::steady_clock::now();
  // std::cout << std::chrono::duration<double, std::milli>(end - start).count()
  //           << " ms\n";
  // ----------------------------------------------------------------
}
