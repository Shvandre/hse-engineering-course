#pragma once

#include <mutex>
#include <condition_variable>
#include <cstdint>

namespace solutions {

class Semaphore {
 public:
  explicit Semaphore(size_t initial) : count_(initial) {
  }

  void Acquire() {
    std::unique_lock lock(mutex_);
    while (count_ == 0) {
      cv_.wait(lock);
    }
    --count_;
  }

  void Release() {
    std::lock_guard lock(mutex_);
    ++count_;
    cv_.notify_one();
  }

 private:
  size_t count_;
  std::mutex mutex_;
  std::condition_variable cv_;
};

}  // namespace solutions
