// The problem line, "PATH:LINE: what", against hostile paths: one too long is cut, never written
// past, and a short one keeps its whole line. Number reads against hostile values: only all of one
// finite number is read, a whole one past its range is refused, or the nearer end when clamped.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "forms.h"

enum { PROBLEM_CAPACITY = 512 };

static int failures;

static void check(bool passed, const char *name) {
    if (!passed) {
        printf("FAIL %s\n", name);
        failures++;
    }
}

static void test_problem(void) {
    forms_file *file = forms_read_text("/short.conf", "(button :run");
    const char *problem = forms_problem(file);
    check(problem && strncmp(problem, "/short.conf:1: ", 15) == 0 && strlen(problem) > 15,
          "a short path keeps its whole problem line");
    forms_close(file);

    static const size_t lengths[] = {PROBLEM_CAPACITY - 20, PROBLEM_CAPACITY - 4, PROBLEM_CAPACITY - 1,
                                     PROBLEM_CAPACITY, PROBLEM_CAPACITY + 1, 4 * PROBLEM_CAPACITY, 64 * PROBLEM_CAPACITY};
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        char *name = malloc(lengths[index] + 1);
        name[0] = '/';
        memset(name + 1, 'p', lengths[index] - 1);
        name[lengths[index]] = 0;
        file = forms_read_text(name, "(button :run");
        problem = forms_problem(file);
        char requirement[64];
        snprintf(requirement, sizeof requirement, "a %zu byte path gives a problem cut to fit", lengths[index]);
        check(problem && *problem && strlen(problem) < PROBLEM_CAPACITY
                  && strncmp(problem, name, strlen(problem) < lengths[index] ? strlen(problem) : lengths[index]) == 0,
              requirement);
        forms_close(file);
        free(name);
    }

    file = forms_read_text("/%s%n%x.conf", "(button :run");
    problem = forms_problem(file);
    check(problem && strncmp(problem, "/%s%n%x.conf:1: ", 16) == 0, "a path holding printf's % is said as it is");
    forms_close(file);
}

// forms_decimal, forms_integer and forms_integer_clamped of (n :v VALUE), each "refused" or its number.
static void numbers(int64_t low, int64_t high, const char *value_text, char results[3][32]) {
    char text[4096];
    snprintf(text, sizeof text, "(n :v %s)", value_text);
    forms_file *file = forms_read_text("/number.conf", text);
    const forms_value *value = forms_field(file, &forms_all(file)->items[0], "v");
    double  decimal;
    int64_t integer, clamped;
    if (forms_decimal(value, &decimal))
        snprintf(results[0], 32, "%.17g", decimal);
    else
        snprintf(results[0], 32, "refused");
    if (forms_integer(value, low, high, &integer))
        snprintf(results[1], 32, "%" PRId64, integer);
    else
        snprintf(results[1], 32, "refused");
    if (forms_integer_clamped(value, low, high, &clamped))
        snprintf(results[2], 32, "%" PRId64, clamped);
    else
        snprintf(results[2], 32, "refused");
    forms_close(file);
}

static void test_numbers(void) {
    static const struct { const char *value, *wanted[3], *requirement; } cases[] = {
        {"5", {"5", "5", "5"}, "a whole number is read by all three"},
        {"\"-7\"", {"-7", "-7", "-7"}, "a number in text is read as one in a symbol"},
        {"1.5", {"1.5", "refused", "refused"}, "a fraction is a decimal, never a whole number"},
        {"101", {"101", "refused", "100"}, "a whole number past high is refused, or high when clamped"},
        {"-101", {"-101", "refused", "-100"}, "a whole number under low is refused, or low when clamped"},
        {"99999999999999999999", {"1e+20", "refused", "100"}, "a whole number past int64 is refused, or high when clamped"},
        {"-99999999999999999999", {"-1e+20", "refused", "-100"}, "one under int64 is low when clamped"},
        {"\"\"", {"refused", "refused", "refused"}, "empty text is no number, never 0"},
        {"\" 5\"", {"refused", "refused", "refused"}, "a number after a space is no number"},
        {"5x", {"refused", "refused", "refused"}, "a number with more after it is no number"},
        {"1e400", {"refused", "refused", "refused"}, "a decimal too big to hold is refused"},
        {"nan", {"refused", "refused", "refused"}, "nan is no number"},
        {"inf", {"refused", "refused", "refused"}, "inf is no number"},
        {"(5)", {"refused", "refused", "refused"}, "a list is no number"},
        {"(from \"/missing.conf\" :v)", {"refused", "refused", "refused"}, "a missing value is no number"},
    };
    char results[3][32];
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        numbers(-100, 100, cases[index].value, results);
        bool same = true;
        for (int kind = 0; kind < 3; kind++)
            same &= strcmp(results[kind], cases[index].wanted[kind]) == 0;
        check(same, cases[index].requirement);
    }
    numbers(INT64_MIN, INT64_MAX, "99999999999999999999", results);
    char highest[32];
    snprintf(highest, sizeof highest, "%" PRId64, INT64_MAX);
    check(strcmp(results[1], "refused") == 0 && strcmp(results[2], highest) == 0,
          "with int64's whole range, a number past it is still refused, and its end when clamped");
}

int main(void) {
    test_problem();
    test_numbers();
    if (failures)
        printf("%d failed\n", failures);
    else
        printf("all passed\n");
    return failures != 0;
}
