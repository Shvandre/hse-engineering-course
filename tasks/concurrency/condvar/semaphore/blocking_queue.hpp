#pragma once

#include "tagged_semaphore.hpp"

#include <deque>
#include <utility>

namespace solutions {

template <typename T>
class BlockingQueue {
  struct Tag {};

 public:
  explicit BlockingQueue(size_t capacity)
      : spaces_(capacity), items_(0), mutex_(1) {
  }

  void Put(T value) {
    auto space = spaces_.Acquire();
    auto guard = mutex_.Acquire();
    buffer_.push_back(std::move(value));
    mutex_.Release(std::move(guard));
    items_.Release(std::move(space));
  }

  T Take() {
    auto item = items_.Acquire();
    auto guard = mutex_.Acquire();
    T value = std::move(buffer_.front());
    buffer_.pop_front();
    mutex_.Release(std::move(guard));
    spaces_.Release(std::move(item));
    return value;
  }

 private:
  TaggedSemaphore<Tag> spaces_;
  TaggedSemaphore<Tag> items_;
  TaggedSemaphore<Tag> mutex_;
  std::deque<T> buffer_;
};

}  // namespace solutions
