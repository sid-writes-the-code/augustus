#include "headless.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Settings for the address sanitizer, if it is used
const char *__asan_default_options(void);
const char *__asan_default_options(void)
{
    // Report requests for too much memory to the game, which should handle them, instead of ending the test
    return "allocator_may_return_null=1:max_allocation_size_mb=512:detect_leaks=0";
}

const char *__ubsan_default_options(void);
const char *__ubsan_default_options(void)
{
    return "print_stacktrace=1";
}

static int usage(void)
{
    fprintf(stderr,
        "Usage:\n"
        "  augustus_tests city <checksum file>           Check that the test city plays out as recorded\n"
        "  augustus_tests city-update <checksum file>    Record how the test city plays out\n"
        "  augustus_tests roundtrip                      Check that saving and loading keeps the city intact\n"
        "  augustus_tests damaged <part> <parts> [case]  Load damaged files, or only one of the cases\n"
        "  augustus_tests benchmark <blocks> <months to grow> <months> [saved game]\n"
        "                                                Measure how fast a large city runs, and optionally save it\n"
        "  augustus_tests benchmark-saved-game <file> <months>\n"
        "                                                Measure how fast a saved game runs\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return usage();
    }
    const char *test = argv[1];
    if (strcmp(test, "city") == 0 && argc == 3) {
        headless_init();
        return test_city_checksums(argv[2], 0) ? 0 : 1;
    } else if (strcmp(test, "city-update") == 0 && argc == 3) {
        headless_init();
        return test_city_checksums(argv[2], 1) ? 0 : 1;
    } else if (strcmp(test, "roundtrip") == 0 && argc == 2) {
        headless_init();
        return test_city_roundtrip() ? 0 : 1;
    } else if (strcmp(test, "damaged") == 0 && (argc == 4 || argc == 5)) {
        headless_init();
        return test_damaged_files(atoi(argv[2]), atoi(argv[3]), argc == 5 ? atoi(argv[4]) : -1) ? 0 : 1;
    } else if (strcmp(test, "benchmark") == 0 && (argc == 5 || argc == 6)) {
        headless_init();
        return test_benchmark(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc == 6 ? argv[5] : 0) ? 0 : 1;
    } else if (strcmp(test, "benchmark-saved-game") == 0 && argc == 4) {
        headless_init();
        return test_benchmark_saved_game(argv[2], atoi(argv[3])) ? 0 : 1;
    }
    return usage();
}
