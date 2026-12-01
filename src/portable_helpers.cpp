#include <cstdio>
#include <filesystem>

#include "portable_helpers.hpp"

FILE* portable_fopen(const std::filesystem::path& p, const char* mode) {
#if defined(_WIN32)
	// Convert ASCII mode string to wide string for _wfopen
	wchar_t wmode[8] = { 0 };
	for (size_t i = 0; mode[i] && i < 7; ++i) {
		wmode[i] = static_cast<wchar_t>(mode[i]);
	}
	return _wfopen(p.c_str(), wmode);
#else
	return std::fopen(p.c_str(), mode);
#endif
}

#if defined(_WIN32)
#include <io.h>
#include <fcntl.h>

FILE* pipeopen_win32(const void* data, size_t size, const char* mode) {
	int fds[2];
	// Ensure the pipe buffer is always at least 1 byte to avoid errors with _pipe on Windows
	unsigned int psize = static_cast<unsigned int>(std::max<size_t>(size, 1));

	// _O_BINARY ensures no newline CRLF translation corrupts binary data
	if (_pipe(fds, psize, _O_BINARY) != 0) {
		return nullptr;
	}

	if (size > 0 && data != nullptr) {
		// Write the inline string into the pipe's write-end
		int written = _write(fds[1], data, static_cast<unsigned int>(size));
		if (written < 0) {
			_close(fds[0]);
			_close(fds[1]);
			return nullptr;
		}
	}

	// Close write-end immediately so the consumer hits EOF cleanly at the end of the data
	_close(fds[1]);

	// Wrap the read descriptor fds[0] into a standard FILE*
	// _fdopen automatically inherits the descriptor; fclose(input) closes fds[0]
	return _fdopen(fds[0], mode);
}
#endif

FILE* string_view_to_file(const std::string_view& str, const char* mode) {
#if defined(_WIN32)
	return pipeopen_win32(str.data(), str.size(), mode);
#else
	return fmemopen(const_cast<char*>(str.data()), str.size(), mode);
#endif
}
