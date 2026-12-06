// system.h on Windows: a full path starts with a drive (C:\ or C:/) or is a network one (\\server); either slash
// separates folders.
#include <ctype.h>
#include <direct.h>
#include <string.h>

#include "system.h"

static bool is_separator(char character) {
    return character == '/' || character == '\\';
}

bool system_path_full(const char *path) {
    if (is_separator(path[0]) && is_separator(path[1]))
        return true;
    return isalpha((unsigned char)path[0]) && path[1] == ':' && is_separator(path[2]);
}

const char *system_folder_end(const char *path) {
    const char *end = nullptr;
    for (const char *character = path; *character; character++)
        if (is_separator(*character))
            end = character;
    return end;
}

bool system_working_folder(char *folder, size_t size) {
    return size <= 0x7fffffff && _getcwd(folder, (int)size) != nullptr;
}
