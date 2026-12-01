#pragma once

#include <cstdio>
#include <filesystem>
#include <string_view>


FILE* portable_fopen(const std::filesystem::path& p, const char* mode);
FILE* string_view_to_file(const std::string_view& str, const char* mode);
