#include <array>
#include <iostream>
#include <ios>
#include <string>
#include <cstring>
#include <cstdint>
#include <vector>
#include <cstdio>
#include <cctype>

#include "base64.hpp"

const char BASE64_ENCODE[] = {
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H',
	'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
	'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',
	'Y', 'Z',

	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h',
	'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p',
	'q', 'r', 's', 't', 'u', 'v', 'w', 'x',
	'y', 'z',

	'0', '1', '2', '3', '4', '5', '6', '7',
	'8', '9',

	'+', '/'
};

// Builds the table for decode during compile time
static constexpr std::array<int8_t, 256> make_base64_decode() {
	std::array<int8_t, 256> table{};
	for (int8_t& value : table) value = -1; // -1 means invalid

	for (int8_t i = 0; i < 26; i++) {
		table[static_cast<unsigned char>('A' + i)] = i;
		table[static_cast<unsigned char>('a' + i)] = i + 26;
	}
	for (int8_t i = 0; i < 10; i++) {
		table[static_cast<unsigned char>('0' + i)] = i + 52;
	}
	table[static_cast<unsigned char>('+')] = 62;
	table[static_cast<unsigned char>('/')] = 63;
	table[static_cast<unsigned char>('=')] = 0; // Padding character

	return table;
}

static constexpr std::array<int8_t, 256> BASE64_DECODE = make_base64_decode();

// Calculates the length of the binary data of the associated base64 string
// Does not check if the input length is a valid Base64 string length
std::size_t binary_length(std::size_t length) {
	return length * 3 / 4;
}

// Encodes the bytes in in_buffer to base64 and writes them to the out_buffer
// Does not perform any safety checks and assumes that the buffers are perfectly sized for the operation
// in_buffer must hold a multiple of 3 bytes + 1 for correct operation
// 1 extra byte is required to avoid reading out of bounds with memcpy when reading the last 3 bytes
std::size_t base64_encode_fast(std::uint8_t* in_buffer, std::size_t in_buffer_size, char* out_buffer) {
	std::size_t in_index = 0;
	std::size_t out_index = 0;
	while (in_index < in_buffer_size) {
		std::uint32_t bytes = (in_buffer[in_index] << 16) | (in_buffer[in_index + 1] << 8) | in_buffer[in_index + 2];
		in_index += 3;

		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 18) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 12) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 6) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[bytes  & 0b00111111];
	}

	return out_index;
}

// This follows the modern RFC 4648 format which does not include line breaks in the output
bool base64_encode(FILE* in, FILE* out, std::size_t in_buffer_size, std::size_t out_buffer_size) {
	std::uint8_t* in_buffer = new (std::nothrow) std::uint8_t[in_buffer_size + 1]; // +1 to avoid reading out of bounds
	char* out_buffer = new (std::nothrow) char[out_buffer_size];
	if (!in_buffer || !out_buffer) {
		if (in_buffer) delete[] in_buffer;
		if (out_buffer) delete[] out_buffer;
		std::cerr << "Error: Failed to allocate buffers!\n";
		return false;
	}

	// Extra array to carry the leftover bits in case of incomplete reads
	std::uint8_t leftover[2]{ 0, 0 };
	std::size_t leftover_count = 0;

	while (true) {
		// Copy the leftover bytes from the previous read into the beginning of the buffer
		if (leftover_count > 0) {
			std::memcpy(in_buffer, leftover, leftover_count);
		}

		// Read the next chunk of bytes
		std::size_t bytes_read = std::fread(in_buffer + leftover_count, sizeof(std::uint8_t), in_buffer_size - leftover_count, in);

		// EOF check
		if (bytes_read == 0 && feof(in)) {
			break;
		}
		bytes_read += leftover_count;

		// Error checks
		if (ferror(in)) {
			delete[] in_buffer;
			delete[] out_buffer;
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		if (bytes_read == in_buffer_size) {
			std::size_t bytes_encoded = base64_encode_fast(in_buffer, in_buffer_size, out_buffer);
			std::fwrite(out_buffer, sizeof(char), bytes_encoded, out);
		}
		else {
			std::size_t extra_bytes = bytes_read % 3;
			std::size_t bytes_encoded = base64_encode_fast(in_buffer, bytes_read - extra_bytes, out_buffer);
			std::fwrite(out_buffer, sizeof(char), bytes_encoded, out);

			leftover_count = extra_bytes;
			std::memcpy(leftover, in_buffer + bytes_read - extra_bytes, leftover_count);
		}

		if (ferror(out)) {
			delete[] in_buffer;
			delete[] out_buffer;
			std::cerr << "Error: Failed to write output!\n";
			return false;
		}
	}

	// If some bytes were not process at the end of the encoding
	if (leftover_count > 0) {
		// Process those bytes
		std::uint32_t bytes = (leftover[0] << 16) | (leftover[1] << 8);
		if (leftover_count == 1) {
			std::fputc(BASE64_ENCODE[(bytes >> 18) & 0b00111111], out);
			std::fputc(BASE64_ENCODE[(bytes >> 12) & 0b00111111], out);
		}
		else if (leftover_count == 2) {
			std::fputc(BASE64_ENCODE[(bytes >> 18) & 0b00111111], out);
			std::fputc(BASE64_ENCODE[(bytes >> 12) & 0b00111111], out);
			std::fputc(BASE64_ENCODE[(bytes >> 6) & 0b00111111], out);
		}
		// Pad the remaining bytes with '='
		for (std::size_t i = 3; i > leftover_count; i--) {
			std::fputc('=', out);
		}
	}

	std::fputc('\n', out); // Add a newline at the end of the output

	// Releasing the buffers
	delete[] in_buffer;
	delete[] out_buffer;

	if (ferror(out)) {
		std::cerr << "Error: Failed to write output!\n";
		return false;
	}

	// No errors encountered
	return true;
}

// This follows the modern RFC 4648 format which does not expect line breaks in the input
bool base64_decode(FILE* in, FILE* out, std::size_t in_buffer_size, std::size_t out_buffer_size) {
	unsigned char* in_buffer = new (std::nothrow) unsigned char[in_buffer_size];
	std::uint8_t* out_buffer = new (std::nothrow) std::uint8_t[out_buffer_size];
	if (!in_buffer || !out_buffer) {
		if (in_buffer) delete[] in_buffer;
		if (out_buffer) delete[] out_buffer;
		std::cerr << "Error: Failed to allocate buffers!\n";
		return false;
	}

	bool padding_seen = false;

	// Extra bytes still unread across chunks
	unsigned char leftover[3]{ 0, 0, 0 };
	std::size_t leftover_count = 0;

	while (true) {
		std::size_t i = 0;
		for (std::size_t j = 0; j < leftover_count; j++) {
			if (std::isspace(leftover[j])) continue;
			in_buffer[i++] = leftover[j];
		}
		leftover_count = 0;

		// Read the next chunk of bytes
		std::size_t bytes_read = std::fread(in_buffer + i, sizeof(unsigned char), in_buffer_size - i, in);

		// EOF check
		if (bytes_read == 0 && feof(in)) {
			break;
		}
		bytes_read += i;

		// Error checks
		if (ferror(in)) {
			delete[] in_buffer;
			delete[] out_buffer;
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		// Process the current buffer
		std::size_t in_index = 0;
		std::size_t out_index = 0;
		while (in_index < bytes_read) {
			unsigned char characters[4];
			std::size_t found = 0;
			while (in_index < bytes_read && found < 4) {
				if (!std::isspace(in_buffer[in_index])) {
					characters[found++] = in_buffer[in_index];
				}
				in_index++;
			}
			if (found < 4) {
				std::memcpy(leftover, characters, found);
				leftover_count = found;
				break;
			}

			// Check for padding '='
			if (characters[0] == '=' || characters[1] == '=') {
				delete[] in_buffer;
				delete[] out_buffer;
				std::cerr << "Error: '=' found at unexpected postion!\n";
				return false;
			}
			int padding = 0;
			if (characters[2] == '=') {
				padding++;
				if (characters[3] != '=') {
					delete[] in_buffer;
					delete[] out_buffer;
					std::cerr << "Error: '=' found at unexpected postion!\n";
					return false;
				}
			}
			if (characters[3] == '=') padding++;
			// Check if the '=' are correct
			if (padding_seen) {
				delete[] in_buffer;
				delete[] out_buffer;
				std::cerr << "Error: data found after padding!\n";
				return false;
			}
			if (padding > 0) {
				padding_seen = true;
			}

			auto v0 = BASE64_DECODE[characters[0]];
			auto v1 = BASE64_DECODE[characters[1]];
			auto v2 = BASE64_DECODE[characters[2]];
			auto v3 = BASE64_DECODE[characters[3]];

			if (v0 == -1 || v1 == -1 || v2 == -1 || v3 == -1) {
				delete[] in_buffer;
				delete[] out_buffer;
				std::cerr << "Error: invalid Base64 character!\n";
				return false;
			}

			std::uint32_t bytes = (v0 << 18) | (v1 << 12) | (v2 << 6) | (v3);

			// Deal with the padding bytes
			if (padding == 0) {
				out_buffer[out_index++] = (bytes >> 16) & 0b11111111;
				out_buffer[out_index++] = (bytes >> 8) & 0b11111111;
				out_buffer[out_index++] = bytes & 0b11111111;
			}
			else if (padding == 1) {
				out_buffer[out_index++] = (bytes >> 16) & 0b11111111;
				out_buffer[out_index++] = (bytes >> 8) & 0b11111111;
			}
			if (padding == 2) {
				out_buffer[out_index++] = (bytes >> 16) & 0b11111111;
			}
		}

		// Empty the buffer into the stream
		std::fwrite(out_buffer, sizeof(char), out_index, out);
		if (ferror(out)) {
			delete[] in_buffer;
			delete[] out_buffer;
			std::cerr << "Error: Failed to write output!\n";
			return false;
		}
	}

	if (leftover_count > 0) {
		delete[] in_buffer;
		delete[] out_buffer;
		std::cerr << "Error: Invalid Base64 input!!!\n";
		return false;
	}

	// Releasing the buffers
	delete[] in_buffer;
	delete[] out_buffer;

	return true;
}