// Lock-free building blocks of the instrument (§9.4 threading). No locks, no allocation after construction.
//   SpscQueue<T>  bounded single-producer single-consumer ring (commands in, events out). The producer or the
//                 consumer role may move between threads only under the core ownership token, whose
//                 acquire/release ordering hands the role over.
//   Seqlock<T>    single-writer, multi-reader snapshot of a trivially copyable T. The payload is stored in
//                 relaxed atomic words, so readers never race; tryLoad() never spins (audio thread), load()
//                 retries (other threads).
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <thread>
#include <type_traits>

namespace vtx3::detail {

template <typename T>
class SpscQueue {
  static_assert(std::is_trivially_copyable<T>::value, "SpscQueue holds PODs");

public:
  explicit SpscQueue(std::size_t capacityPow2) : cap_(capacityPow2), mask_(capacityPow2 - 1), buf_(new T[capacityPow2]) {}

  // Fails if fewer than reserve + 1 slots are free.
  bool push(const T& v, std::size_t reserve = 0) {
    const std::size_t w = write_.load(std::memory_order_relaxed);
    const std::size_t r = read_.load(std::memory_order_acquire);
    if (w - r + reserve >= cap_) return false;
    buf_[w & mask_] = v;
    write_.store(w + 1, std::memory_order_release);
    return true;
  }
  bool front(T& v) const {
    const std::size_t r = read_.load(std::memory_order_relaxed);
    const std::size_t w = write_.load(std::memory_order_acquire);
    if (r == w) return false;
    v = buf_[r & mask_];
    return true;
  }
  void popFront() { read_.store(read_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
  bool pop(T& v) {
    if (!front(v)) return false;
    popFront();
    return true;
  }
  std::size_t capacity() const { return cap_; }

private:
  const std::size_t cap_;
  const std::size_t mask_;
  std::unique_ptr<T[]> buf_;
  alignas(64) std::atomic<std::size_t> write_{0};
  alignas(64) std::atomic<std::size_t> read_{0};
};

template <typename T>
class Seqlock {
  static_assert(std::is_trivially_copyable<T>::value, "Seqlock holds PODs");
  static constexpr std::size_t kWords = (sizeof(T) + 7) / 8;

public:
  Seqlock() : words_(new std::atomic<uint64_t>[kWords]) {
    for (std::size_t i = 0; i < kWords; ++i) words_[i].store(0, std::memory_order_relaxed);
  }

  // Single writer at a time.
  void store(const T& v) {
    uint64_t tmp[kWords];
    tmp[kWords - 1] = 0;
    std::memcpy(tmp, &v, sizeof(T));
    const uint32_t s = seq_.load(std::memory_order_relaxed);
    seq_.store(s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (std::size_t i = 0; i < kWords; ++i) words_[i].store(tmp[i], std::memory_order_relaxed);
    seq_.store(s + 2, std::memory_order_release);
  }
  // Returns false (and leaves `out` untouched) if a write was in progress.
  bool tryLoad(T& out) const {
    const uint32_t s1 = seq_.load(std::memory_order_acquire);
    if (s1 & 1u) return false;
    uint64_t tmp[kWords];
    for (std::size_t i = 0; i < kWords; ++i) tmp[i] = words_[i].load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    if (seq_.load(std::memory_order_relaxed) != s1) return false;
    std::memcpy(&out, tmp, sizeof(T));
    return true;
  }
  void load(T& out) const {
    while (!tryLoad(out)) std::this_thread::yield();
  }

private:
  std::atomic<uint32_t> seq_{0};
  std::unique_ptr<std::atomic<uint64_t>[]> words_;
};

}  // namespace vtx3::detail
