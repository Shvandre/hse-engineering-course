#pragma once

#include <atomic>
#include <cstdint>

namespace stdlike {

class CondVar {
 public:
  // Mutex - BasicLockable
  // https://en.cppreference.com/w/cpp/named_req/BasicLockable
  template <class Mutex>
  void Wait(Mutex& mutex) {
    uint32_t epoch = epoch_.load();
    mutex.unlock();
    epoch_.wait(epoch);
    mutex.lock();
  }

  void NotifyOne() {
    epoch_.fetch_add(1);
    epoch_.notify_one();
  }

  void NotifyAll() {
    epoch_.fetch_add(1);
    epoch_.notify_all();
  }

 private:
  std::atomic<uint32_t> epoch_{0};
};

}  // namespace stdlike
