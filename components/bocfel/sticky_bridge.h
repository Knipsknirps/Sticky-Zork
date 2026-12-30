// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <string>

// Implemented by the embedding application when STICKY_BOCFEL_BRIDGE is set.
// Calls occur on the interpreter thread. Read blocks until input or shutdown,
// returning 0 on shutdown; otherwise it returns at most length bytes. Write
// must preserve byte order and block for backpressure, returning the number of
// bytes accepted (at most length). Flush makes prior output visible before
// waiting for input. The embedding application owns synchronization and must
// not call LVGL from this thread.
//
// choose_file returns false on cancellation. It must handle path confinement
// and explicit overwrite confirmation before returning a writable path: Bocfel
// opens it with "wb", which truncates an existing file immediately.
namespace sticky_bocfel {
enum class FilePurpose { Data, Save, Transcript, Input };
enum class FileMode { Read, Write, Append };

std::size_t read(void *buffer, std::size_t length);
std::size_t write(const void *buffer, std::size_t length);
void flush();
bool choose_file(FilePurpose purpose, FileMode mode, std::string &path);
// For a selected save, close the file before this call. Publish only after a
// successful write and close; discard any incomplete temporary file otherwise.
bool finish_save(bool success);
// Called periodically between Z-machine instructions in the touch build.
void yield();
}
