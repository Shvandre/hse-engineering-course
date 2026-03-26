add_executable(semaphore_tests
    tests/unit.cpp
    semaphore.hpp
    tagged_semaphore.hpp
    blocking_queue.hpp
)

target_compile_features(semaphore_tests PRIVATE cxx_std_20)

target_link_libraries(semaphore_tests PRIVATE Catch2::Catch2WithMain)
