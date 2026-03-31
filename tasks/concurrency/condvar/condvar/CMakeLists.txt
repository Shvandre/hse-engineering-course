add_executable(condvar_tests
    tests/unit.cpp
    condvar.hpp
)

target_compile_features(condvar_tests PRIVATE cxx_std_20)

target_link_libraries(condvar_tests PRIVATE Catch2::Catch2WithMain)
