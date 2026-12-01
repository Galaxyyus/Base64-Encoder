#pragma once

#include <cstdio>
#include <cstdint>

std::size_t binary_length(std::size_t length);
bool base64_encode(FILE* in, FILE* out, std::size_t in_buffer_size, std::size_t out_buffer_size);
bool base64_decode(FILE* in, FILE* out, std::size_t in_buffer_size, std::size_t out_buffer_size);
