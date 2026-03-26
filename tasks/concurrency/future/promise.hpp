#pragma once

#include "future.hpp"

#include <memory>

namespace stdlike {

template <typename T>
class Promise {
 public:
  Promise() : state_(std::make_shared<detail::SharedState<T>>()) {
  }

  // Non-copyable
  Promise(const Promise&) = delete;
  Promise& operator=(const Promise&) = delete;

  // Movable
  Promise(Promise&&) = default;
  Promise& operator=(Promise&&) = default;

  Future<T> MakeFuture() {
    return Future<T>(state_);
  }

  void SetValue(T value) {
    state_->Set(std::move(value));
  }

  void SetException(std::exception_ptr ex) {
    state_->SetException(std::move(ex));
  }

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
};

}  // namespace stdlike
