cmake_minimum_required(VERSION 3.14)


project("ssd-ftl-simulator" LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable("flash" "src/main.cpp" )
target_compile_options(flash PRIVATE -Wall -Wextra)
add_library("flashsim" "src/flashmemory.cpp" "src/ftl.cpp")
target_compile_options(flashsim PRIVATE -Wall -Wextra)
target_include_directories(flashsim PUBLIC src)
target_link_libraries(flash PRIVATE flashsim)

enable_testing()
add_executable(tests tests/test_flash.cpp tests/test_ftl.cpp)
target_link_libraries(tests PRIVATE flashsim GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(tests)