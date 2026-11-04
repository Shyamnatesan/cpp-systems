#pragma once

#include <cstddef>
#include <fcntl.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace shyam::io {

class MemoryMappedFile {
public:
  explicit MemoryMappedFile(std::string path, bool writable = false,
                            std::optional<std::size_t> size = std::nullopt) {

    int flags = writable ? (O_RDWR | O_CREAT) : O_RDONLY;
    fd_ = ::open(path.c_str(), flags, 0644);
    if (fd_ < 0) {
      throw std::runtime_error("open failed");
    }

    if (writable && size.has_value()) {
      if (::ftruncate(fd_, static_cast<off_t>(*size)) < 0) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("ftruncate failed");
      }
    }

    struct stat st{};
    if (::fstat(fd_, &st) < 0) {
      ::close(fd_);
      fd_ = -1;
      throw std::runtime_error("fstat failed");
    }

    size_ = static_cast<std::size_t>(st.st_size);

    if (size_ == 0) {
      return;
    }

    // mmap the input and output file
    int prot = PROT_READ | (writable ? PROT_WRITE : 0);
    addr_ = ::mmap(nullptr, size_, prot, MAP_SHARED, fd_, 0);
    if (addr_ == MAP_FAILED) {
      addr_ = nullptr;
      ::close(fd_);
      fd_ = -1;
      throw std::runtime_error("mmap failed");
    }

    // prefault the output file, as we already know the file size
    if (writable) {
      const size_t page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
      volatile char *p = static_cast<char *>(addr_);
      for (size_t off = 0; off < size_; off += page) {
        p[off] = p[off];
      }
    }
  }

  ~MemoryMappedFile() {
    if (addr_ != nullptr && addr_ != MAP_FAILED) {
      ::munmap(addr_, size_);
      addr_ = nullptr;
    }

    if (fd_ >= 0) {
      ::close(fd_);
      fd_ = -1;
    }
  }

  MemoryMappedFile(const MemoryMappedFile &) = delete;
  MemoryMappedFile &operator=(const MemoryMappedFile &) = delete;

  MemoryMappedFile(MemoryMappedFile &&) = delete;
  MemoryMappedFile &operator=(MemoryMappedFile &&) = delete;

  char *data() noexcept { return static_cast<char *>(addr_); }

  const char *data() const noexcept { return static_cast<const char *>(addr_); }

  std::size_t size() const noexcept { return size_; }

  explicit operator bool() const noexcept { return addr_ != nullptr; }

private:
  int fd_{-1};
  void *addr_{nullptr};
  std::size_t size_{};
};

} // namespace shyam::io
