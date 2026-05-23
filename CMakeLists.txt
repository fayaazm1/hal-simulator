cmake_minimum_required(VERSION 3.21)
project(hal_simulator C CXX)

set(CMAKE_C_STANDARD   11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED   ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Pull in Google Test — pinned to a stable tag so CI is reproducible
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ---------------------------------------------------------------------------
# Compiler flags
# ---------------------------------------------------------------------------
add_compile_options(
    -Wall
    -Wextra
    -Werror
    -Wno-unused-parameter
)

# ---------------------------------------------------------------------------
# hal_iface — header-only interface target
#   Every other target links this so it picks up the include path.
# ---------------------------------------------------------------------------
add_library(hal_iface INTERFACE)
target_include_directories(hal_iface INTERFACE include)

# ---------------------------------------------------------------------------
# hal_mock — C++ simulation backend used by tests and the demo binary.
#   Provides test helpers (MockInjectRx, MockSetMISO, etc.).
# ---------------------------------------------------------------------------
add_library(hal_mock STATIC
    mock/mock_uart.cpp
    mock/mock_i2c.cpp
    mock/mock_spi.cpp
    mock/mock_can.cpp
    mock/mock_gpio.cpp
)
target_link_libraries(hal_mock PUBLIC hal_iface)

# ---------------------------------------------------------------------------
# hal_sim — pure-C simulation backend (alternative to hal_mock).
#   Useful as a porting reference; does not expose test helpers.
#   Not linked by the test binary — exists to prove the C layer compiles.
# ---------------------------------------------------------------------------
add_library(hal_sim STATIC
    src/hal_uart.c
    src/hal_i2c.c
    src/hal_spi.c
    src/hal_can.c
    src/hal_gpio.c
)
# hal_spi.c uses std::min via algorithm — compile as C++ for the sim target
set_source_files_properties(src/hal_spi.c PROPERTIES LANGUAGE CXX)
target_link_libraries(hal_sim PUBLIC hal_iface)

# ---------------------------------------------------------------------------
# hal_example — interactive demo that exercises every driver
# ---------------------------------------------------------------------------
add_executable(hal_example examples/main.cpp)
target_link_libraries(hal_example PRIVATE hal_mock)

# ---------------------------------------------------------------------------
# hal_tests — Google Test suite
# ---------------------------------------------------------------------------
enable_testing()

add_executable(hal_tests
    tests/test_uart.cpp
    tests/test_i2c.cpp
    tests/test_spi.cpp
    tests/test_can.cpp
    tests/test_gpio.cpp
)
target_link_libraries(hal_tests PRIVATE hal_mock GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(hal_tests)
