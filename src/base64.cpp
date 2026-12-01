#include <array>
#include <iostream>
#include <ios>
#include <string>
#include <cstring>
#include <cstdint>
#include <vector>

#include "base64.hpp"

constexpr std::size_t BINARY_BUFFER_SIZE = 3 * 1024 * 1024; // 3MB buffer size for original binary data
constexpr std::size_t BASE64_BUFFER_SIZE = 4 * 1024 * 1024; // 4MB buffer size for base64 data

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

inline int base64_length(std::size_t length) {
	return length / 3 * 4;
}

// Encodes the bytes in in_buffer to base64 and writes them to the out_buffer
// Does not perform any safety checks and assumes that the buffers are perfectly sized for the operation
// in_buffer must hold a multiple of 3 bytes for correct operation
inline std::size_t base64_encode_fast(std::uint8_t* in_buffer, std::size_t in_buffer_size, char* out_buffer) {
	std::size_t in_index = 0;
	std::size_t out_index = 0;
	while (in_index < in_buffer_size) {
		std::uint32_t bytes;
		std::memcpy(&bytes, in_buffer + in_index, sizeof(std::uint32_t));
		bytes = __builtin_bswap32(bytes);
		in_index += 3;

		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 18) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 12) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[(bytes >> 6) & 0b00111111];
		out_buffer[out_index++] = BASE64_ENCODE[bytes & 0b00111111];
	}

	return out_index;
}

// This follows the modern RFC 4648 format which does not include line breaks in the output
bool base64_encode(std::istream& in, std::ostream& out) {
	std::uint8_t* in_buffer = new std::uint8_t[BINARY_BUFFER_SIZE];
	char* out_buffer = new char[BASE64_BUFFER_SIZE];

	// Extra array to carry the leftover bits in case of incomplete reads
	std::uint8_t leftover[2]{ 0, 0 };
	std::size_t leftover_count = 0;

	while (in.good()) {
		// Read the next chunk of bytes
		in.read(reinterpret_cast<char*>(in_buffer), BINARY_BUFFER_SIZE);

		// Error checks
		if (!in.good() && !in.eof()) {
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		if (!in.eof()) {
			std::size_t bytes_encoded = base64_encode_fast(in_buffer, BINARY_BUFFER_SIZE, out_buffer);
			out.write(out_buffer, bytes_encoded);
		}
		else {
			std::size_t bytes_read = in.gcount();
			std::size_t extra_bytes = bytes_read % 3;
			std::size_t bytes_encoded = base64_encode_fast(in_buffer, bytes_read - extra_bytes, out_buffer);
			out.write(out_buffer, bytes_encoded);

			leftover_count = extra_bytes;
			leftover[0] = in_buffer[bytes_read - extra_bytes];
			if (extra_bytes == 2) leftover[1] = in_buffer[bytes_read - extra_bytes + 1];
		}
	}

	// If some bytes were not process at the end of the encoding
	if (leftover_count > 0) {
		// Process those bytes
		std::uint32_t bytes = (leftover[0] << 16) | (leftover[1] << 8);
		if (leftover_count == 1) {
			out.put(BASE64_ENCODE[(bytes >> (18)) & 0b00111111]);
			out.put(BASE64_ENCODE[(bytes >> (12)) & 0b00111111]);
		}
		else if (leftover_count == 2) {
			out.put(BASE64_ENCODE[(bytes >> 18) & 0b00111111]);
			out.put(BASE64_ENCODE[(bytes >> 12) & 0b00111111]);
			out.put(BASE64_ENCODE[(bytes >> 6) & 0b00111111]);
		}
		// Pad the remaining bytes with '='
		for (std::size_t i = 3; i > leftover_count; i--) {
			out.put('=');
		}
	}

	// Releasing the buffers
	delete[] in_buffer;
	delete[] out_buffer;

	if (out.bad()) {
		std::cerr << "Error: Failed to write output!\n";
		return false;
	}

	// No errors encountered
	return true;
}

// This follows the modern RFC 4648 format which does not expect line breaks in the input
bool base64_decode(std::istream& in, std::ostream& out) {
	unsigned char* in_buffer = new unsigned char[BASE64_BUFFER_SIZE];
	std::uint8_t* out_buffer = new std::uint8_t[BINARY_BUFFER_SIZE];

	bool padding_seen = false;

	while (in.good()) {
		// Read the next chunk of bytes
		in.read(reinterpret_cast<char*>(in_buffer), BASE64_BUFFER_SIZE);

		// Error checks
		if (!in.good() && !in.eof()) {
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		std::size_t bytes_read;
		if (in.eof()) bytes_read = in.gcount();
		else bytes_read = BASE64_BUFFER_SIZE;

		// Process the current buffer
		std::size_t in_index = 0;
		std::size_t out_index = 0;
		while (in_index < bytes_read) {
			unsigned char a = in_buffer[in_index++];
			unsigned char b = in_buffer[in_index++];
			unsigned char c = in_buffer[in_index++];
			unsigned char d = in_buffer[in_index++];

			// Check for padding '='
			if (a == '=' or b == '=') {
				std::cerr << "Error: '=' found at unexpected postion!\n";
				return false;
			}
			int padding = 0;
			if (c == '=') {
				padding++;
				if (d != '=') {
					std::cerr << "Error: '=' found at unexpected postion!\n";
					return false;
				}
			}
			if (d == '=') padding++;
			// Check if the '=' are correct
			if (padding_seen) {
				std::cerr << "Error: data found after padding!\n";
				return false;
			}
			if (padding > 0) {
				padding_seen = true;
			}

			auto v0 = BASE64_DECODE[a];
			auto v1 = BASE64_DECODE[b];
			auto v2 = BASE64_DECODE[c];
			auto v3 = BASE64_DECODE[d];

			if (v0 == -1 || v1 == -1 || v2 == -1 || v3 == -1) {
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
		out.write(reinterpret_cast<const char*>(out_buffer), out_index);
	}

	// Releasing the buffers
	delete[] in_buffer;
	delete[] out_buffer;

	// Closing error checks
	if (out.bad()) {
		std::cerr << "Error: Failed to write output!\n";
		return false;
	}

	return true;
}