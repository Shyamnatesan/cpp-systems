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

  // ---------------------------------------------------------------------
  // STD::REVERSE_COPY() version
  // this version is slightly slow, as it emits more instructions
  //
  // measured (warm cache, output file deleted each run, -O3 -march=native):
  //   ~0.83 s elapsed, ~0.33 s user, ~7.40 B instructions
  //
  // for (std::size_t i = 0; i < n; ++i) {
  //   if (src[i] != '\n') {
  //     continue;
  //   }
  //   std::reverse_copy(src + line_begin, src + i, dst + line_begin);
  //   dst[i] = '\n';
  //   line_begin = i + 1;
  // }
  // if (line_begin < n) {
  //   std::reverse_copy(src + line_begin, src + n, dst + line_begin);
  // }
  //
  //
  // ----------------------------------------------------------------
  // ----------------------------------------------------------------
  // BUFFERED VERSION
  // this version is faster than the above, as it emits much less instructions
  // i came up with this buffered approach thinking this might solve a different
  // issue(relating to a couple of cache miss, because of the prefetcher), turns
  // out i was wrong about that, this is simply faster as it emits less
  // instructions compared to the above approach
  //
  // measured (same conditions):
  //   ~0.77 s elapsed, ~0.25 s user, ~6.38 B instructions
  // L1-dcache-load-misses were essentially identical between the two versions,
  // so the win is just fewer instructions, not better cache behavior.
  //
  char buf[4096];
  for (std::size_t i = 0; i < n; ++i) {
    if (src[i] != '\n') {
      continue;
    }
    const std::size_t len = i - line_begin;
    // sequential fill of the stack buffer
    std::memcpy(buf, src + line_begin, len);
    // reverse from the hot buffer
    for (std::size_t j = 0; j < len; ++j) {
      dst[line_begin + j] = buf[len - 1 - j];
    }
    dst[i] = '\n';
    line_begin = i + 1;
  }
  if (line_begin < n) {
    const std::size_t len = n - line_begin;
    std::memcpy(buf, src + line_begin, len);
    for (std::size_t j = 0; j < len; ++j) {
      dst[line_begin + j] = buf[len - 1 - j];
    }
  }
  // ----------------------------------------------------------------
}
