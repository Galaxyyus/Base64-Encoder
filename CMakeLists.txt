cmake_minimum_required(VERSION 3.20)
project(b64 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(b64
    src/main.cpp
)

add_library(base64 STATIC
	src/base64.cpp
)
target_include_directories(base64 PUBLIC include)

add_library(portable_helpers STATIC
    src/portable_helpers.cpp
)
target_include_directories(portable_helpers PUBLIC include)

target_link_libraries(b64 PRIVATE base64 portable_helpers)

if(MSVC)
    target_compile_options(b64 PRIVATE /W4)
    target_compile_options(base64 PRIVATE /W4)
    target_compile_options(portable_helpers PRIVATE /W4)
else()
    target_compile_options(b64 PRIVATE -Wall -Wextra)
    target_compile_options(base64 PRIVATE -Wall -Wextra)
    target_compile_options(portable_helpers PRIVATE -Wall -Wextra)
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)

if(ipo_supported)
    set_target_properties(b64 PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    set_target_properties(base64 PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    set_target_properties(portable_helpers PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

option(ENABLE_NATIVE_OPT "Enable -march=native CPU optimizations" OFF)
if(ENABLE_NATIVE_OPT)
    target_compile_options(portable_helpers PRIVATE -march=native)
    target_compile_options(base64 PRIVATE -march=native)
    target_compile_options(b64 PRIVATE -march=native)
else()
	target_compile_options(portable_helpers PRIVATE -march=x86-64-v3)
	target_compile_options(base64 PRIVATE -march=x86-64-v3)
	target_compile_options(b64 PRIVATE -march=x86-64-v3)
endif()

include(GNUInstallDirs)
install(TARGETS b64 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
