cmake_minimum_required(VERSION 3.14)


project("ssd-ftl-simulator" LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable("flash" "src/main.cpp" "src/flashmemory.cpp" "src/ftl.cpp")
