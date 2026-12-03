// formjecter: puts values from forms into lines of other programs' config files. Reads
// ~/.config/formjecter/formjecter.conf, else its built-in one, applies every inject form once and
// exits; 1 when any form was not applied. --install and --uninstall are shaped like sc2's.
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "forms.h"

#define EMBED(NAME, PATH)                                                                         \
    __asm__(".section .rodata\n.global " #NAME "\n" #NAME ":\n.incbin \"" PATH "\"\n.byte 0\n" \
            ".previous\n");                                                                       \
    extern const char NAME[]

EMBED(built_in_config, "formjecter.conf");
EMBED(notices, "build/NOTICES");  // build.sh writes it
EMBED(readme, "../README.md");

static const char config_path[] = "~/.config/formjecter/formjecter.conf";
static const char binaries_path[] = "~/.local/bin";
static const char binary_path[] = "~/.local/bin/formjecter";

// The whole file, \0 ended, its length without the \0 in length; 0 when it cannot be read.
static char *file_load(const char *path, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (!stream)
        return nullptr;
    char *text = nullptr;
    long  size;
    if (fseek(stream, 0, SEEK_END) == 0 && (size = ftell(stream)) >= 0 && fseek(stream, 0, SEEK_SET) == 0 &&
        (text = malloc(size + 1)) && fread(text, 1, size, stream) == (size_t)size) {
        text[size] = '\0';
        *length = (size_t)size;
    } else {
        free(text);
        text = nullptr;
    }
    fclose(stream);
    return text;
}

static void folders_make(const char *path) {
    char folder[PATH_MAX];
    snprintf(folder, sizeof folder, "%s", path);
    for (char *slash = strchr(folder + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        mkdir(folder, 0755);
        *slash = '/';
    }
}

// Staged beside path, synced and renamed over it, so no reader sees half of it and a running copy
// keeps its old file.
static bool file_replace(const char *path, const char *bytes, size_t length, mode_t mode) {
    char staged[PATH_MAX];
    if (snprintf(staged, sizeof staged, "%s.XXXXXX", path) >= (int)sizeof staged)
        return false;
    int descriptor = mkostemp(staged, O_CLOEXEC);
    if (descriptor < 0)
        return false;
    size_t written = 0;
    while (written < length) {
        ssize_t count = write(descriptor, bytes + written, length - written);
        if (count > 0)
            written += (size_t)count;
        else if (count == 0 || errno != EINTR)
            break;
    }
    bool filled = written == length && fchmod(descriptor, mode) == 0 && fsync(descriptor) == 0;
    filled = close(descriptor) == 0 && filled;
    if (filled && rename(staged, path) == 0)
        return true;
    unlink(staged);
    return false;
}

// A symbol or text; 0 when missing or a list.
static const char *field_text(forms_file *config, const forms_value *form, const char *key) {
    const forms_value *value = forms_field(config, form, key);
    return value && value->type != FORMS_LIST ? value->text : nullptr;
}

// Every line of text that starts with the part of line before $ and ends with the part after it
// becomes those parts around value. Returns how many did.
static size_t lines_inject(const char *text, const char *line, const char *value, FILE *output) {
    const char *mark = strchr(line, '$');
    size_t      before = mark - line, after = strlen(mark + 1), matched = 0;
    for (const char *start = text; *start;) {
        const char *end = strchrnul(start, '\n');
        size_t      length = end - start;
        if (length >= before + after && strncmp(start, line, before) == 0 &&
            strncmp(end - after, mark + 1, after) == 0) {
            fprintf(output, "%.*s%s%s", (int)before, line, value, mark + 1);
            matched++;
        } else {
            fwrite(start, 1, length, output);
        }
        start = end;
        if (*start == '\n')
            fputc(*start++, output);
    }
    return matched;
}

static bool inject(forms_file *config, const forms_value *form) {
    const char *file = field_text(config, form, "file"), *line = field_text(config, form, "line");
    const char *value = field_text(config, form, "value"), *times = field_text(config, form, "times");
    if (!file || !line) {
        printf("formjecter: an inject form needs :file and :line\n");
        return false;
    }
    const char *mark = strchr(line, '$');
    if (!mark || strchr(mark + 1, '$')) {
        printf("formjecter: %s: :line needs one $\n", file);
        return false;
    }
    if (!value) {
        printf("formjecter: %s: no :value, so the file is left as it is\n", file);
        return false;
    }
    char number[64];
    if (times) {
        double value_number, times_number;
        if (!forms_decimal(forms_field(config, form, "value"), &value_number) ||
            !forms_decimal(forms_field(config, form, "times"), &times_number) || !isfinite(value_number * times_number)) {
            printf("formjecter: %s: :times needs a number, and a :value that is one, with a finite product\n", file);
            return false;
        }
        snprintf(number, sizeof number, "%g", value_number * times_number);
        value = number;
    }

    char        path[PATH_MAX], real[PATH_MAX];
    struct stat status;
    char       *text = nullptr;
    size_t      length;
    if (!forms_path(file, path, sizeof path)) {
        printf("formjecter: %s: :file needs a full path or ~/\n", file);
        return false;
    }
    if (access(path, F_OK) != 0) {
        printf("formjecter: %s: no such file, so nothing to inject into\n", file);
        return false;
    }
    if (!realpath(path, real) || stat(real, &status) != 0 || !(text = file_load(real, &length))) {
        printf("formjecter: %s: cannot read it\n", file);
        return false;
    }
    char  *injected = nullptr;
    size_t injected_size = 0;
    FILE  *output = open_memstream(&injected, &injected_size);
    size_t matched = output ? lines_inject(text, line, value, output) : 0;
    if (output)
        fclose(output);

    bool applied = true;
    if (!matched) {
        printf("formjecter: %s: no line like %s, so it is left as it is\n", file, line);
        applied = false;
    } else if (strcmp(injected, text) != 0 && !file_replace(real, injected, injected_size, status.st_mode & 07777)) {
        printf("formjecter: %s: cannot write it\n", file);
        applied = false;
    }
    free(text);
    free(injected);
    return applied;
}

// (hole formjecter-gsetting :tags formjecter :sev gap) (gsetting :schema :key :value) is not built: GTK4 and libadwaita on Wayland take icon-theme, cursor-theme and color-scheme from gsettings through the settings portal, and dconf is binary, so no inject reaches them; set it with gio's C API, no shell.
static bool gsetting(forms_file *config, const forms_value *form) {
    (void)config;
    (void)form;
    printf("formjecter: gsetting forms are not built yet\n");
    return false;
}

static bool expand(const char *path, char expanded[PATH_MAX]) {
    if (forms_path(path, expanded, PATH_MAX))
        return true;
    printf("formjecter: %s does not expand; is $HOME set?\n", path);
    return false;
}

static bool on_path(const char *folder) {
    const char *entry = getenv("PATH");
    size_t      length = strlen(folder);
    while (entry && *entry) {
        if (strncmp(entry, folder, length) == 0 && (entry[length] == ':' || entry[length] == '\0'))
            return true;
        entry = strchr(entry, ':');
        entry = entry ? entry + 1 : nullptr;
    }
    return false;
}

// The binary into ~/.local/bin, and the built-in config where none is; one there is the user's and stays.
static int install(void) {
    char binaries[PATH_MAX], target[PATH_MAX], running[PATH_MAX], config[PATH_MAX];
    if (!expand(binaries_path, binaries) || !expand(binary_path, target) || !expand(config_path, config))
        return 1;
    folders_make(target);
    if (!realpath("/proc/self/exe", running) || strcmp(running, target) != 0) {
        size_t length;
        char  *bytes = file_load("/proc/self/exe", &length);
        bool   published = bytes && file_replace(target, bytes, length, 0755);
        free(bytes);
        if (!published) {
            printf("formjecter: cannot write %s\n", target);
            return 1;
        }
    }
    printf("  %s\n", target);
    if (access(config, F_OK) != 0) {
        folders_make(config);
        if (!file_replace(config, built_in_config, strlen(built_in_config), 0644)) {
            printf("formjecter: cannot write %s\n", config);
            return 1;
        }
        printf("  %s\n", config);
    }
    if (!on_path(binaries))
        printf("  %s is not on your PATH. Add it:\n    export PATH=\"%s:$PATH\"\n", binaries, binaries);
    printf("installed. Run it as: formjecter\n");
    return 0;
}

static int entry_remove(const char *path, const struct stat *status, int kind, struct FTW *walk) {
    (void)status, (void)kind, (void)walk;
    return remove(path);
}

// The binary and the config folder, which is the user's but formjecter's alone.
static int uninstall(void) {
    static const char *const owned[] = {binary_path, "~/.config/formjecter"};
    char path[PATH_MAX];
    int  removed = 0, failed = 0;
    for (size_t index = 0; index < sizeof owned / sizeof owned[0]; index++) {
        struct stat status;
        if (!expand(owned[index], path))
            return 1;
        if (lstat(path, &status) != 0)
            continue;
        if (S_ISDIR(status.st_mode) ? nftw(path, entry_remove, 16, FTW_DEPTH | FTW_PHYS) : unlink(path)) {
            printf("  cannot remove %s\n", path);
            failed++;
            continue;
        }
        printf("  removed %s\n", path);
        removed++;
    }
    if (failed) {
        printf("uninstall left files it had no rights to remove.\n");
        return 1;
    }
    printf(removed ? "uninstalled.\n" : "nothing of formjecter is here to remove.\n");
    return 0;
}

static int apply(void) {
    char path[PATH_MAX];
    if (!expand(config_path, path))
        return 1;
    forms_file *config = access(path, F_OK) == 0 ? forms_read(path)
                                                 : forms_read_text("the built-in formjecter.conf", built_in_config);
    if (!config)
        return 1;
    bool applied = true;
    if (forms_problem(config)) {
        printf("formjecter: %s\n", forms_problem(config));
        applied = false;
    } else {
        const forms_value *forms = forms_all(config);
        for (uint32_t index = 0; index < forms->length; index++) {
            const forms_value *form = &forms->items[index];
            if (strcmp(forms_kind(form), "inject") == 0) {
                applied = inject(config, form) && applied;
            } else if (strcmp(forms_kind(form), "gsetting") == 0) {
                applied = gsetting(config, form) && applied;
            } else {
                printf("formjecter: no kind %s\n", forms_kind(form));
                applied = false;
            }
        }
    }
    forms_close(config);
    return applied ? 0 : 1;
}

int main(int argument_count, char **arguments) {
    if (argument_count == 2 && strcmp(arguments[1], "--install") == 0)
        return install();
    if (argument_count == 2 && strcmp(arguments[1], "--uninstall") == 0)
        return uninstall();
    if (argument_count == 2 && strcmp(arguments[1], "--license") == 0)
        return fputs(notices, stdout) == EOF;
    if (argument_count == 2 && strcmp(arguments[1], "--readme") == 0)
        return fputs(readme, stdout) == EOF;
    if (argument_count != 1) {
        printf("usage: formjecter [--install | --uninstall | --license | --readme]\n");
        return 1;
    }
    return apply();
}
