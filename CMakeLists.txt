cmake_minimum_required(VERSION 3.16)
project(FillingShoppingCart LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CART_COMPILE_OPTIONS /W4 /O2)
else()
    set(CART_COMPILE_OPTIONS -Wall -Wextra -Wpedantic -O2)
endif()

add_library(cart_core
    src/dataset.cpp
    src/greedy_solver.cpp
    src/dp_solver.cpp
    src/bnb_solver.cpp
    src/graph_solver.cpp
    src/benchmark.cpp
)

target_include_directories(cart_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(cart_core PRIVATE ${CART_COMPILE_OPTIONS})

add_executable(shopping_cart src/main.cpp)
target_link_libraries(shopping_cart PRIVATE cart_core)
target_compile_options(shopping_cart PRIVATE ${CART_COMPILE_OPTIONS})

enable_testing()
add_executable(test_suite tests/test_suite.cpp)
target_link_libraries(test_suite PRIVATE cart_core)
target_compile_options(test_suite PRIVATE ${CART_COMPILE_OPTIONS})
add_test(NAME AllAlgorithmTests COMMAND test_suite)
