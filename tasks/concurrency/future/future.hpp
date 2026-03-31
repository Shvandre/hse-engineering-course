#pragma once

#include <memory>
#include <mutex>
#include <condition_variable>
#include <variant>
#include <exception>

namespace stdlike {

namespace detail {

template <typename T>
struct SharedState {
  std::mutex mutex;
  std::condition_variable cv;
  bool ready{false};
  std::variant<std::monostate, T, std::exception_ptr> result;

  void Set(T value) {
    std::lock_guard lock(mutex);
    result.template emplace<T>(std::move(value));
    ready = true;
    cv.notify_one();
  }

  void SetException(std::exception_ptr ex) {
    std::lock_guard lock(mutex);
    result.template emplace<std::exception_ptr>(std::move(ex));
    ready = true;
    cv.notify_one();
  }

  T Get() {
    std::unique_lock lock(mutex);
    cv.wait(lock, [this] { return ready; });
    if (auto* ex = std::get_if<std::exception_ptr>(&result)) {
      std::rethrow_exception(*ex);
    }
    return std::move(std::get<T>(result));
  }
};

}  // namespace detail

template <typename T>
class Future {
  template <typename U>
  friend class Promise;

 public:
  // Non-copyable
  Future(const Future&) = delete;
  Future& operator=(const Future&) = delete;

  // Movable
  Future(Future&&) = default;
  Future& operator=(Future&&) = default;

  T Get() {
    return state_->Get();
  }

 private:
  explicit Future(std::shared_ptr<detail::SharedState<T>> state)
      : state_(std::move(state)) {
  }

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
};

}  // namespace stdlike
