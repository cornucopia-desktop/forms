// forms_path and forms_read on ~/ paths: HOME, each XDG folder, and paths that must not expand.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "forms.h"

static int failures;

static void check(bool passed, const char *name) {
    if (!passed) {
        printf("FAIL %s\n", name);
        failures++;
    }
}

static void expands(const char *path, const char *expected) {
    char expanded[256];
    bool done = forms_path(path, expanded, sizeof expanded);
    check(done && strcmp(expanded, expected) == 0, path);
}

static void refuses(const char *path) {
    char expanded[256] = "untouched";
    check(!forms_path(path, expanded, sizeof expanded), path);
}

static void environment_clear(void) {
    setenv("HOME", "/home/test", 1);
    unsetenv("XDG_CONFIG_HOME");
    unsetenv("XDG_DATA_HOME");
    unsetenv("XDG_STATE_HOME");
    unsetenv("XDG_CACHE_HOME");
}

static void test_home(void) {
    environment_clear();
    expands("/etc/thing.conf", "/etc/thing.conf");
    expands("~/a.conf", "/home/test/a.conf");
    expands("~/.config/a.conf", "/home/test/.config/a.conf");
    expands("~/", "/home/test/");
    refuses("");
    refuses("~");
    refuses("~user/a.conf");
    refuses("relative/a.conf");
    refuses("./a.conf");
}

static void test_xdg(void) {
    static const struct { const char *variable, *path, *expected; } folders[] = {
        {"XDG_CONFIG_HOME", "~/.config/fig/a.conf", "/x/config/fig/a.conf"},
        {"XDG_DATA_HOME", "~/.local/share/fig/a", "/x/data/fig/a"},
        {"XDG_STATE_HOME", "~/.local/state/fig/a", "/x/state/fig/a"},
        {"XDG_CACHE_HOME", "~/.cache/fig/a", "/x/cache/fig/a"},
    };
    static const char *homes[] = {"/x/config", "/x/data", "/x/state", "/x/cache"};
    for (size_t index = 0; index < sizeof folders / sizeof folders[0]; index++) {
        environment_clear();
        setenv(folders[index].variable, homes[index], 1);
        expands(folders[index].path, folders[index].expected);
    }
    environment_clear();
    setenv("XDG_CONFIG_HOME", "/x/config", 1);
    expands("~/.config", "/home/test/.config");
    expands("~/.configs/a", "/home/test/.configs/a");
    expands("~/.local/share/a", "/home/test/.local/share/a");
    setenv("XDG_CONFIG_HOME", "relative/config", 1);
    expands("~/.config/a", "/home/test/.config/a");
    setenv("XDG_CONFIG_HOME", "", 1);
    expands("~/.config/a", "/home/test/.config/a");
}

static void test_no_home(void) {
    environment_clear();
    unsetenv("HOME");
    refuses("~/a.conf");
    expands("/etc/a.conf", "/etc/a.conf");
    setenv("XDG_CONFIG_HOME", "/x/config", 1);
    expands("~/.config/a", "/x/config/a");
    environment_clear();
    setenv("HOME", "", 1);
    refuses("~/a.conf");
    setenv("HOME", "home/test", 1);
    refuses("~/a.conf");
}

static void test_size(void) {
    environment_clear();
    char expanded[16];
    check(forms_path("~/abcd", expanded, sizeof expanded), "15 bytes fit in 16");
    check(!forms_path("~/abcde", expanded, sizeof expanded), "16 bytes do not fit in 16");
    check(!forms_path("/a", expanded, 0), "size 0");
}

static void test_read(const char *folder) {
    environment_clear();
    setenv("HOME", folder, 1);
    char path[512];
    snprintf(path, sizeof path, "%s/read.conf", folder);
    FILE *stream = fopen(path, "w");
    if (!stream) {
        check(false, "cannot write the test file");
        return;
    }
    fputs("(look :size 14)\n", stream);
    fclose(stream);

    forms_file *file = forms_read("~/read.conf");
    check(!forms_problem(file) && forms_all(file)->length == 1, "forms_read reads a ~/ path");
    check(forms_source(file, 0) && strcmp(forms_source(file, 0), path) == 0, "forms_source lists the expanded path");
    forms_close(file);

    file = forms_read("~/missing.conf");
    check(!forms_problem(file) && forms_all(file)->length == 0, "a missing ~/ file is no problem");
    forms_close(file);

    file = forms_read("~user/read.conf");
    check(forms_problem(file) && forms_all(file)->length == 0, "forms_read refuses ~user/");
    forms_close(file);

    unsetenv("HOME");
    file = forms_read("~/read.conf");
    check(forms_problem(file) && forms_all(file)->length == 0, "forms_read with no HOME is a problem");
    forms_close(file);

    file = forms_read(path);
    check(!forms_problem(file) && forms_all(file)->length == 1, "forms_read still takes a full path");
    forms_close(file);
    remove(path);
}

int main(int count, char **arguments) {
    if (count != 2) {
        printf("usage: path FOLDER\n");
        return 2;
    }
    test_home();
    test_xdg();
    test_no_home();
    test_size();
    test_read(arguments[1]);
    if (failures)
        printf("%d failed\n", failures);
    else
        printf("all passed\n");
    return failures != 0;
}
