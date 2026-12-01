#include <iostream>
#include <ios>
#include <fstream>
#include <filesystem>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "base64.hpp"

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
			std::ifstream input;
			input.rdbuf()->pubsetbuf(nullptr, 0);
			input.open(input_file, std::ios::binary);
			if (!input) {
				std::cerr << "Error: could not open file: " << input_file << '\n';
				return 1;
			}

			if (!output_file.empty()) {
				std::ofstream output;
				output.rdbuf()->pubsetbuf(nullptr, 0);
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
			if (std::filesystem::file_size(input_file) % 4 != 0) {
				std::cerr << "Error: Base64 string length is not a multiple of 4!\n";
				return 1;
			}

			std::ifstream input;
			input.rdbuf()->pubsetbuf(nullptr, 0);
			input.open(input_file);
			if (!input) {
				std::cerr << "Error: could not open file: "
					<< input_file << '\n';
				return 1;
			}

			if (!output_file.empty()) {
				std::ofstream output;
				output.rdbuf()->pubsetbuf(nullptr, 0);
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
			if (inline_input.size() % 4 != 0) {
				std::cerr << "Error: Base64 string length is not a multiple of 4!\n";
				return 1;
			}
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