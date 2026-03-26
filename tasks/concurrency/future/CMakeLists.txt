add_executable(future_tests
    tests/unit.cpp
    future.hpp
    promise.hpp
)

target_compile_features(future_tests PRIVATE cxx_std_20)

target_link_libraries(future_tests PRIVATE Catch2::Catch2WithMain)
