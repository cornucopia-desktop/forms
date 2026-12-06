// What differs between operating systems: when a path is full, where its folder ends, and the working folder.
// One system_<os>.c per system; build.sh picks it.
#pragma once
#include <stddef.h>

#define SYSTEM_PATH_MAX 4096

bool        system_path_full(const char *path);
const char *system_folder_end(const char *path); // its last separator, or nullptr without one
bool        system_working_folder(char *folder, size_t size);
