// system.h on Linux and the other POSIX systems.
#include <string.h>
#include <unistd.h>

#include "system.h"

bool system_path_full(const char *path) {
    return path[0] == '/';
}

const char *system_folder_end(const char *path) {
    return strrchr(path, '/');
}

bool system_working_folder(char *folder, size_t size) {
    return getcwd(folder, size) != nullptr;
}
