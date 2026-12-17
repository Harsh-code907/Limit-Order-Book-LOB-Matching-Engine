cmake_minimum_required(VERSION 3.20)
project(fifo_order_book LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(order_book src/order_book.cpp)
target_include_directories(order_book PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(MSVC)
    target_compile_options(order_book PRIVATE /W4 /permissive-)
else()
    target_compile_options(order_book PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(lob_cli src/main.cpp)
target_link_libraries(lob_cli PRIVATE order_book)

add_executable(test_order_book tests/test_order_book.cpp)
target_link_libraries(test_order_book PRIVATE order_book)
if(MSVC)
    target_compile_options(test_order_book PRIVATE /UNDEBUG)
else()
    target_compile_options(test_order_book PRIVATE -UNDEBUG)
endif()

enable_testing()
add_test(NAME order_book_tests COMMAND test_order_book)
