cmake_minimum_required(VERSION 3.20)
project(b64 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(b64
    src/main.cpp
)
target_compile_options(b64 PRIVATE -O3 -Wall -Wextra)

add_library(base64 STATIC
	src/base64.cpp
)
target_include_directories(base64 PUBLIC include)
target_compile_options(base64 PRIVATE -O3 -Wall -Wextra)

target_link_libraries(b64 PRIVATE base64)
