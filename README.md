# b64 — Base64 Encoder/Decoder

A high performance and lightweight command-line tool for encoding and decoding Base64, written in C++. Supports both inline strings, binary and character files, with optional file output.

---

## Features

- Encode any string or binary file to Base64
- Decode any Base64 string back to its original bytes
- Read input from the command line or a file
- Write output to stdout or a file

---

## Installation

### Pre-built Binaries
Pre-compiled binaries for both Windows and Linux are available on the [Releases page](../../releases).

### Building from Source
Requires a C++20-compatible compiler (e.g. `g++` or `clang++`) and CMake.
```bash
# Clone the repo
git clone https://github.com/Galaxyyus/Base64-Encoder.git
cd Base64-Encoder

# Build the app
cmake -B build --fresh -DCMAKE_BUILD_TYPE=Release -DENABLE_NATIVE_OPT=ON
cmake --build build --config Release

# Install
sudo cmake --install build              # Option A: Install system-wide (requires root)
cmake --install build --prefix ~/.local # Option B: Install locally for current user (no root required)

# Run the installed tool
b64 --help

# Alternatively, run directly from the build directory without installing:
./build/b64              # Linux / macOS
.\build\Release\b64.exe  # Windows
```

---

## Usage

Open the containing folder in a terminal shell and run:
```
./b64.exe <OPTIONS> <INPUT> [FLAGS...]
```

### Options

| Option | Description |
|--------|-------------|
| `-e`, `--encode` | Encode input to Base64 |
| `-d`, `--decode` | Decode Base64 input to original bytes |

### Flags

| Flag | Description |
|------|-------------|
| `-f`, `--file <path>` | Read input from a file instead of a command-line string |
| `-o`, `--output <path>` | Write output to a file instead of stdout |

---

## Examples

**Encode a string:**
```bash
b64 -e "Hello World"
# Output: SGVsbG8gV29ybGQ=
```

**Decode a Base64 string:**
```bash
b64 -d SGVsbG8gV29ybGQ=
# Output: Hello World
```

**Encode a binary file and save the result:**
```bash
b64 -e -f input.png -o output.txt
```

**Decode from a file and save the result:**
```bash
b64 -d -f encoded.txt -o output.png
```

**Decode and print to stdout:**
```bash
b64 -d -f encoded.txt
```

---

## Notes

- Inline input and `-f` are mutually exclusive; providing both is an error.
- When encoding binary files, always use `-f` to read the raw bytes correctly.
- When decoding to a binary file, use `-o` to write raw bytes — printing binary to stdout may produce garbled output in terminals.
- Padding characters (`=`) are handled automatically on both encode and decode.

---

## Implementation Details

The encoder processes input in 3-byte chunks, converting each to four 6-bit Base64 characters. Padding (`=`) is appended when the input length is not a multiple of 3.

The decoder processes input in 4-character chunks, reconstructing the original bytes and stripping any trailing padding bytes accordingly.

The Base64 alphabet used follows the standard [RFC 4648](https://datatracker.ietf.org/doc/html/rfc4648) specification (`A–Z`, `a–z`, `0–9`, `+`, `/`).
