#include <iostream>
#include <ios>
#include <fstream>
#include <filesystem>
#include <string>
#include <string_view>
#include <cstring>
#include <sstream>
#include <vector>
#include <unordered_map>
#include <charconv>
#include <system_error>

#include "base64.hpp"
#include "portable_helpers.hpp"

const std::size_t BASE64_BUFFER_SIZE = 128 * 1024; // 128KiB buffer size for base64 data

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

std::tuple<bool, FILE*, FILE*, std::size_t, int> parse_arguments(int argc, char* argv[]) {
	bool is_encode = true;
	std::string_view inline_input;
	bool use_stdin = false;
	bool input_provided = false;
	std::size_t buffer_size = BASE64_BUFFER_SIZE;
	std::filesystem::path input_file, output_file;

	// Parse all flags
	for (int i = 1; i < argc; i++) {
		std::string_view arg{ argv[i] };
		// Encode flag
		if (arg == "-e" || arg == "--encode") {
			is_encode = true;
		}
		// Decode flag
		else if (arg == "-d" || arg == "--decode") {
			is_encode = false;
		}
		// Custom buffer size flag
		else if (arg == "-b" || arg == "--buffer-size") {
			if (i + 1 >= argc || argv[i + 1][0] == '-') {
				std::cerr << "Error: -b requires a valid integer buffer size argument\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			i++;
			auto [ptr, ec] = std::from_chars(argv[i], argv[i] + std::strlen(argv[i]), buffer_size, 10);
			if (ec == std::errc::invalid_argument) {
				std::cerr << "Error: Provide a valid integer for buffer size\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			else if (ec == std::errc::result_out_of_range) {
				std::cerr << "Error: Provided integer is too large\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			if (buffer_size == 0) {
				std::cerr << "Error: Buffer size must be greater than 0\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			if (buffer_size % 4 != 0) {
				std::cerr << "Error: Buffer size must be a multiple of 4\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
		}
		// Input file flag
		else if (arg == "-f" || arg == "--file") {
			if (i + 1 >= argc || argv[i + 1][0] == '-') {
				std::cerr << "Error: -f requires a file path argument\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			if (!input_file.empty()) {
				std::cerr << "Error: Multiple input files provided\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			input_file = argv[++i];
			std::error_code ec;
			if (!std::filesystem::exists(input_file, ec)) {
				if (ec) std::cerr << "Error: failed to inspect the input file: " << ec.message() << '\n';
				else std::cerr << "Error: Input file does not exist: " << input_file << '\n';
				return { false, nullptr, nullptr, 0, 1 };
			}
			ec.clear();
			if (!(std::filesystem::is_regular_file(input_file, ec) || std::filesystem::is_fifo(input_file, ec) || std::filesystem::is_character_file(input_file, ec))) {
				if (ec) std::cerr << "Error: failed to inspect the input file: " << ec.message() << '\n';
				else std::cerr << "Error: Input file type is not a readable stream: " << input_file << '\n';
				return { false, nullptr, nullptr, 0, 1 };
			}
			input_provided = true;
		}
		// Output file flag
		else if (arg == "-o" || arg == "--output") {
			if (i + 1 >= argc || argv[i + 1][0] == '-') {
				std::cerr << "Error: -o requires a file path argument\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			if (!output_file.empty()) {
				std::cerr << "Error: Multiple output files provided\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			output_file = argv[++i];
			std::error_code ec;
			if (std::filesystem::exists(output_file, ec) && (!(std::filesystem::is_regular_file(output_file, ec) || std::filesystem::is_fifo(output_file, ec) || std::filesystem::is_character_file(output_file, ec)))) {
				if (ec) std::cerr << "Error: failed to inspect the output file: " << ec.message() << '\n';
				else std::cerr << "Error: Output file exists and is not a writable stream: " << output_file << '\n';
				return { false, nullptr, nullptr, 0, 1 };
			}
			if (!std::filesystem::exists(output_file, ec) && !(output_file.parent_path().empty() || std::filesystem::is_directory(output_file.parent_path(), ec))) {
				if (ec) std::cerr << "Error: failed to inspect the input file: " << ec.message() << '\n';
				else std::cerr << "Error: Output file's parent directory does not exist: " << output_file.parent_path() << '\n';
				return { false, nullptr, nullptr, 0, 1 };
			}
		}
		// Interative terminal input flag
		else if (arg == "-") {
			if (use_stdin) {
				std::cerr << "Error: Cannot specify '-' twice\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			use_stdin = true;
			input_provided = true;
		}
		// Inline input
		else if (arg[0] != '-') {
			if (!inline_input.empty()) {
				std::cerr << "Error: Multiple inline inputs provided\n";
				return { false, nullptr, nullptr, 0, 1 };
			}
			inline_input = arg;
			input_provided = true;
		}
		else {
			std::cerr << "Error: Unknown flag: " << arg << '\n';
			return { false, nullptr, nullptr, 0, 1 };
		}
	}

	// Both and neither input file and inline input provided
	if ((!input_file.empty() && !inline_input.empty()) || (!inline_input.empty() && use_stdin) || (!input_file.empty() && use_stdin)) {
		std::cerr << "Error: Cannot provide more than one input source\n";
		return { false, nullptr, nullptr, 0, 1 };
	}
	if (!input_provided) {
		std::cerr << "Error: No input provided\n";
		return { false, nullptr, nullptr, 0, 1 };
	}

	if (!input_file.empty() && !output_file.empty() && input_file == output_file) {
		std::cerr << "Error: Input and output files cannot be the same\n";
		return { false, nullptr, nullptr, 0, 1 };
	}

	// Mapping the provided arguments to the correct FILE* handles
	FILE* input = nullptr;
	FILE* output = nullptr;
	std::string input_mode = is_encode ? "rb" : "r";
	std::string output_mode = is_encode ? "w" : "wb";
	if (!input_file.empty()) {
		input = portable_fopen(input_file, input_mode.c_str());
		if (!input) {
			std::cerr << "Error: Failed to open input file: " << input_file << '\n';
			return { false, nullptr, nullptr, 0, 1 };
		}
		std::setvbuf(input, nullptr, _IONBF, 0);
	}
	else if (use_stdin) {
		input = stdin;
		std::setvbuf(stdin, nullptr, _IONBF, 0);
	}
	else {
		input = string_view_to_file(inline_input, input_mode.c_str());
		if (!input) {
			std::perror("Error: Inline input conversion failed");
			return { false, nullptr, nullptr, 0, 1 };
		}
	}
	if (!output_file.empty()) {
		output = portable_fopen(output_file, output_mode.c_str());
		if (!output) {
			std::cerr << "Error: Failed to open output file: " << output_file << '\n';
			return { false, nullptr, nullptr, 0, 1 };
		}
		std::setvbuf(output, nullptr, _IONBF, 0);
	}
	else {
		output = stdout;
		std::setvbuf(stdout, nullptr, _IONBF, 0);
	}

	return { is_encode, input, output, buffer_size, 0 };
}

int main(int argc, char* argv[]) {
	// Help for invalid inputs
	if (argc == 2 && (std::string_view(argv[1]) == "-h" || std::string_view(argv[1]) == "--help")) {
		print_help();
		return 0;
	}

	auto [is_encode, input, output, buffer_size, error_code] = parse_arguments(argc, argv);
	if (error_code != 0) return error_code;

	// Handle encode operations
	if (is_encode) {
		if (!base64_encode(input, output, binary_length(buffer_size), buffer_size)) {
			std::cout << "Aborting, operation failed!!!\n";
			return 1;
		}
	}
	// Handle decode operations
	else {
		if (!base64_decode(input, output, binary_length(buffer_size), buffer_size)) {
			std::cout << "Aborting, operation failed!!!\n";
			return 1;
		}
	}

	if (input != stdin) std::fclose(input);
	if (output != stdout) std::fclose(output);

	return 0;
}