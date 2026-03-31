#pragma once

#include <atomic>
#include <cstdint>

namespace stdlike {

// 3-state mutex:
//   0 = unlocked
//   1 = locked, no waiters
//   2 = locked, has waiters

class Mutex {
 public:
  void Lock() {
    uint32_t expected = 0;
    if (state_.compare_exchange_strong(expected, 1)) {
      return;  // fast path: was unlocked
    }
    // contention: mark as having waiters and wait
    while (expected != 0 || !state_.compare_exchange_strong(expected, 2)) {
      if (expected != 0) {
        state_.store(2);
        state_.wait(2);
      }
      expected = 0;
    }
  }

  void Unlock() {
    if (state_.exchange(0) == 2) {
      state_.notify_one();
    }
  }

 private:
  std::atomic<uint32_t> state_{0};
};

}  // namespace stdlike
