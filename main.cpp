#include <array>
#include <iostream>
#include <ios>
#include <fstream>
#include <filesystem>
#include <string>
#include <sstream>
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <optional>

constexpr std::size_t FILE_BUFFER_SIZE = 4 * 1024 * 1024; // 4MB buffer size for file operations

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

constexpr std::array<int8_t, 256> BASE64_DECODE = make_base64_decode();

// This follows the modern RFC 4648 format which does not include line breaks in the output
bool base64_encode(std::istream& in, std::ostream& out) {
	const std::size_t CHUNK_SIZE = 3 * 1024; // Choosing 3kb to keep it a multiple of 3
	std::vector<std::uint8_t> buffer(CHUNK_SIZE);
	// Extra array to carry the leftover bits in case of incomplete reads
	std::uint8_t leftover[2]{ 0, 0 };
	std::size_t leftover_count = 0;

	std::vector<char> out_buffer;
	out_buffer.reserve(CHUNK_SIZE * 4 / 3);

	while (in.good()) {
		// Read the next chunk of bytes
		in.read(reinterpret_cast<char*>(buffer.data()), CHUNK_SIZE);

		// Error checks
		if (!in.good() && !in.eof()) {
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		std::size_t bytes_read;
		if (in.eof()) bytes_read = in.gcount();
		else bytes_read = CHUNK_SIZE;

		// Process the current buffer
		// If the end of buffer is reached without 3 whole bytes to process then add those bytes to the
		// leftover buffer to be processed in the next iteration or at the end
		std::size_t i = 0;
		while (i + 3 <= bytes_read) {
			std::uint8_t a = buffer[i++];
			std::uint8_t b = buffer[i++];
			std::uint8_t c = buffer[i++];
			std::uint32_t bytes = (a << 16) | (b << 8) | c;

			for (int j = 3; j >= 0; j--) {
				// Only take the least significant 6 bits out of the 8 bits for encoding
				std::uint8_t bitset = (bytes >> (6 * j)) & 0b00111111;
				out_buffer.push_back(BASE64_ENCODE[bitset]);
			}
		}

		while (i < bytes_read) {
			leftover[leftover_count++] = buffer[i++];
		}

		out.write(out_buffer.data(), out_buffer.size());
		out_buffer.clear();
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

	out.flush();
	if (out.bad()) {
		std::cerr << "Error: Failed to write output!\n";
		return false;
	}

	// No errors encountered
	return true;
}

// This follows the modern RFC 4648 format which does not expect line breaks in the input
bool base64_decode(std::istream& in, std::ostream& out) {
	// Initial file length measurement
	in.seekg(0, std::ios::end);
	if (in.tellg() % 4 != 0) {
		std::cerr << "Error: Base64 string length is not a multiple of 4!\n";
		return false;
	}
	in.seekg(0);

	// Choosing 4kb as it is divisble by 4 and nice
	const std::size_t CHUNK_SIZE = 4 * 1024;
	std::vector<unsigned char> buffer(CHUNK_SIZE);

	bool padding_seen = false;

	std::vector<unsigned char> out_buffer;
	out_buffer.reserve(CHUNK_SIZE * 3 / 4);

	while (in.good()) {
		// Read the next chunk of bytes
		in.read(reinterpret_cast<char*>(buffer.data()), CHUNK_SIZE);

		// Error checks
		if (!in.good() && !in.eof()) {
			std::cerr << "Error: Failed to read input!\n";
			return false;
		}

		std::size_t bytes_read;
		if (in.eof()) bytes_read = in.gcount();
		else bytes_read = CHUNK_SIZE;

		// Process the current buffer
		std::size_t i = 0;
		while (i < bytes_read) {
			unsigned char a = buffer[i++];
			unsigned char b = buffer[i++];
			unsigned char c = buffer[i++];
			unsigned char d = buffer[i++];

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
				out_buffer.push_back((bytes >> 16) & 0b11111111);
				out_buffer.push_back((bytes >> 8) & 0b11111111);
				out_buffer.push_back(bytes & 0b11111111);
			}
			else if (padding == 1) {
				out_buffer.push_back((bytes >> 16) & 0b11111111);
				out_buffer.push_back((bytes >> 8) & 0b11111111);
			}
			if (padding == 2) {
				out_buffer.push_back((bytes >> 16) & 0b11111111);
			}
		}

		// Empty the buffer into the stream
		out.write(reinterpret_cast<const char*>(out_buffer.data()), out_buffer.size());
		out_buffer.clear();
	}

	// Closing error checks
	out.flush();
	if (out.bad()) {
		std::cerr << "Error: Failed to write output!\n";
		return false;
	}

	return true;
}

void print_help() {
	std::cout << "Usage: b64.exe <OPTIONS> <INPUT> [FLAGS...]\n\n";
	std::cout << "Options:\n";
	std::cout << "\t-h, --help\tShow this help message\n";
	std::cout << "\t-e, --encode\tEncode a string to its Base64 equivalent\n";
	std::cout << "\t-d, --decode\tDecode a Base64 string to its ASCII equivalent\n";
	std::cout << "\nFlags:\n";
	std::cout << "\t-f, --file <path>\tRead input from a file instead of a command-line string\n";
	std::cout << "\t-o, --output <path>\tWrite output to a file instead of stdout\n";
	std::cout << "\nExamples:\n";
	std::cout << "\tb64.exe -e \"Hello World\"\n";
	std::cout << "\tb64.exe -e -f input.png -o output.txt\n";
	std::cout << "\tb64.exe -d SGVsbG8gV29ybGQ= -o output.txt";
	std::cout << "\tb64.exe -d -f encoded.txt\n";
}

std::tuple<bool, std::filesystem::path, std::filesystem::path, std::string, int> parse_arguments(int argc, char* argv[]) {
	// Check if there is an -e or -d
	std::string option = argv[1];
	if (option != "-e" && option != "--encode" && option != "-d" && option != "--decode") {
		std::cerr << "Error: Unknown option: " + option << '\n';
		return { false, "", "", "", 1 };
	}
	bool is_encode = (option == "-e" || option == "--encode");

	std::string inline_input;
	bool input_provided = false;
	std::filesystem::path input_file, output_file;

	// Parse remaining flags
	for (int i = 2; i < argc; i++) {
		std::string arg = argv[i];
		if (arg == "-f" || arg == "--file") {
			if (i + 1 >= argc || argv[i + 1][0] == '-') {
				std::cerr << "Error: -f requires a file path argument\n";
				return { false, "", "", "", 1, };
			}
			if (!input_file.empty()) {
				std::cerr << "Error: Multiple input files provided\n";
				return { false, "", "", "", 1 };
			}
			input_file = argv[++i];
			if (!std::filesystem::exists(input_file)) {
				std::cerr << "Error: Input file does not exist: " << input_file << '\n';
				return { false, "", "", "", 1 };
			}
			if (!std::filesystem::is_regular_file(input_file)) {
				std::cerr << "Error: Input file is not a regular file: " << input_file << '\n';
				return { false, "", "", "", 1 };
			}
			input_provided = true;
		}
		else if (arg == "-o" || arg == "--output") {
			if (i + 1 >= argc || argv[i + 1][0] == '-') {
				std::cerr << "Error: -o requires a file path argument\n";
				return { false, "", "", "", 1 };
			}
			if (!output_file.empty()) {
				std::cerr << "Error: Multiple output files provided\n";
				return { false, "", "", "", 1 };
			}
			output_file = argv[++i];
			if (std::filesystem::exists(output_file) && !std::filesystem::is_regular_file(output_file)) {
				std::cerr << "Error: Output file exists and is not a regular file: " << output_file << '\n';
				return { false, "", "", "", 1 };
			}
		}
		else if (arg[0] != '-') {
			if (!inline_input.empty()) {
				std::cerr << "Error: Multiple inline inputs provided\n";
				return { false, "", "", "", 1 };
			}
			inline_input = arg;
			input_provided = true;
		}
		else {
			std::cerr << "Error: Unknown flag: " + arg << '\n';
			return { false, "", "", "", 1 };
		}
	}

	// Both and neither input file and inline input provided
	if (!input_file.empty() && !inline_input.empty()) {
		std::cerr << "Error: cannot use both -f and an inline input string\n";
		return { false, "", "", "", 1 };
	}
	if (!input_provided) {
		std::cerr << "Error: no input provided\n";
		return { false, "", "", "", 1 };
	}

	return { is_encode, input_file, output_file, inline_input, 0 };
}

int main(int argc, char* argv[]) {
	// Help for invalid inputs
	if (argc == 1) {
		std::cout << "No input provided!!!\n\n";
		print_help();
		return 1;
	}
	if (argc == 2 && (std::string_view(argv[1]) == "-h" || std::string_view(argv[1]) == "--help")) {
		print_help();
		return 0;
	}
	if (argc < 3) {
		std::cout << "Invalid Input!!!\n\n";
		print_help();
		return 1;
	}

	auto [is_encode, input_file, output_file, inline_input, error_code] = parse_arguments(argc, argv);
	if (error_code != 0) return error_code;

	// Handle encode operations
	if (is_encode) {

		// File input -> stream encoder
		if (!input_file.empty()) {
			char* in_buffer = new char[FILE_BUFFER_SIZE];
			std::ifstream input;
			input.rdbuf()->pubsetbuf(in_buffer, FILE_BUFFER_SIZE);
			input.open(input_file, std::ios::binary);
			if (!input) {
				std::cerr << "Error: could not open file: " << input_file << '\n';
				return 1;
			}

			if (!output_file.empty()) {
				char* out_buffer = new char[FILE_BUFFER_SIZE];
				std::ofstream output;
				output.rdbuf()->pubsetbuf(out_buffer, FILE_BUFFER_SIZE);
				output.open(output_file, std::ios::trunc);
				if (!output) {
					std::cerr << "Error: could not open output file: " << output_file << '\n';
					return 1;
				}

				if (!base64_encode(input, output)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
			}
			else {
				if (!base64_encode(input, std::cout)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
				std::cout << '\n';
			}
		}

		// Inline input -> normal encoder
		else {
			std::istringstream input(inline_input);

			if (!output_file.empty()) {
				std::ofstream output(output_file, std::ios::trunc);
				if (!output) {
					std::cerr << "Error: could not open output file: " << output_file << '\n';
					return 1;
				}


				if (!base64_encode(input, output)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
			}
			else {
				if (!base64_encode(input, std::cout)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
				std::cout << '\n';
			}
		}
	}

	// Handle decode operations
	else {

		// File input -> stream decoder
		if (!input_file.empty()) {
			char* in_buffer = new char[FILE_BUFFER_SIZE];
			std::ifstream input;
			input.rdbuf()->pubsetbuf(in_buffer, FILE_BUFFER_SIZE);
			input.open(input_file);
			if (!input) {
				std::cerr << "Error: could not open file: "
					<< input_file << '\n';
				return 1;
			}

			if (!output_file.empty()) {
				char* out_buffer = new char[FILE_BUFFER_SIZE];
				std::ofstream output;
				output.rdbuf()->pubsetbuf(out_buffer, FILE_BUFFER_SIZE);
				output.open(output_file, std::ios::binary);
				if (!output) {
					std::cout << "Error: could not open output file: " << output_file << '\n';
					return 1;
				}

				if (!base64_decode(input, output)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
			}
			else {
				if (!base64_decode(input, std::cout)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
				std::cout << '\n';
			}
		}

		// Inline input -> normal decoder
		else {
			std::istringstream input(inline_input);

			if (!output_file.empty()) {
				std::ofstream output(output_file, std::ios::binary);
				if (!output) {
					std::cerr << "Error: could not open output file: " << output_file << '\n';
					return 1;
				}

				if (!base64_decode(input, output)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
			}
			else {
				if (!base64_decode(input, std::cout)) {
					std::cout << "Aborting, operation failed!!!\n";
					return 1;
				}
				std::cout << '\n';
			}
		}
	}

	return 0;
}