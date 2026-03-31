add_executable(mutex_tests
    tests/unit.cpp
    mutex.hpp
)

target_compile_features(mutex_tests PRIVATE cxx_std_20)

target_link_libraries(mutex_tests PRIVATE Catch2::Catch2WithMain)
