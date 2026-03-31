#include "../mutex.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <thread>
#include <ctime>

using namespace std::chrono_literals;

TEST_CASE("mutex", "[mutex,unit]") {
  SECTION("simple") {
    stdlike::Mutex mutex;
    mutex.Lock();
    mutex.Unlock();
  }

  SECTION("lock&unlock") {
    stdlike::Mutex mutex;
    mutex.Lock();
    mutex.Unlock();
    mutex.Lock();
    mutex.Unlock();
  }

  SECTION("no shared location") {
    stdlike::Mutex mutex;
    mutex.Lock();

    stdlike::Mutex mutex2;
    mutex2.Lock();
    mutex2.Unlock();

    mutex.Unlock();
  }

  SECTION("mutual exclusion") {
    stdlike::Mutex mutex;
    bool cs = false;

    std::thread locker([&]() {
      mutex.Lock();
      cs = true;
      std::this_thread::sleep_for(3s);
      cs = false;
      mutex.Unlock();
    });

    std::this_thread::sleep_for(1s);
    mutex.Lock();
    REQUIRE(!cs);
    mutex.Unlock();

    locker.join();
  }

  SECTION("blocking") {
    stdlike::Mutex mutex;

    // Warmup
    mutex.Lock();
    mutex.Unlock();

    std::thread sleeper([&]() {
      mutex.Lock();
      std::this_thread::sleep_for(3s);
      mutex.Unlock();
    });

    std::thread waiter([&]() {
      std::this_thread::sleep_for(1s);

      auto cpu_start = std::clock();

      mutex.Lock();
      mutex.Unlock();

      auto cpu_end = std::clock();
      double cpu_ms = 1000.0 * (cpu_end - cpu_start) / CLOCKS_PER_SEC;

      // Must block, not spin — CPU time should be minimal
      REQUIRE(cpu_ms < 200);
    });

    sleeper.join();
    waiter.join();
  }
}
