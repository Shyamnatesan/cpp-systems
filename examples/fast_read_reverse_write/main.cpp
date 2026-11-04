#include "shyam/io/fast_read_reverse_write.hpp"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <ratio>

int main() {
  auto in = shyam::io::MemoryMappedFile{EXPERIMENT_DIR "/data/big_input.txt"};

  auto out = shyam::io::MemoryMappedFile{EXPERIMENT_DIR "/data/big_output.txt",
                                         true, in.size()};

  auto start = std::chrono::steady_clock::now();

  const char *src = in.data();
  char *dst = out.data();

  const std::size_t n = in.size();

  std::size_t line_begin = 0;
  for (std::size_t i = 0; i < n; ++i) {
    if (src[i] == '\n') {
      std::reverse_copy(src + line_begin, src + i, dst + line_begin);
      dst[i] = '\n';
      line_begin = i + 1;
    }
  }

  if (line_begin < n) {
    std::reverse_copy(src + line_begin, src + n, dst + line_begin);
  }

  auto end = std::chrono::steady_clock::now();

  std::cout << std::chrono::duration<double, std::milli>(end - start).count()
            << " ms\n";

  return 0;
}
