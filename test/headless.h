#ifndef TEST_HEADLESS_H
#define TEST_HEADLESS_H

#include <stddef.h>
#include <stdint.h>

/**
 * Starts the engine without a window, sound or the original Caesar 3 files
 */
void headless_init(void);

/**
 * Resets the test clock and random numbers, so that a city can be replayed exactly
 */
void headless_reset_random(void);

/**
 * Creates a small working city, with housing, food, water, industry and services
 */
void test_city_create(void);

/**
 * Advances the city by a number of months
 */
void test_city_run(int months);

int test_city_checksums(const char *expected_file, int update);
int test_city_roundtrip(void);
int test_damaged_files(int part, int total_parts, int only_case);

/**
 * Reads a whole file. The caller must free the result
 */
uint8_t *test_read_file(const char *filename, size_t *size);
int test_write_file(const char *filename, const uint8_t *data, size_t size);

/**
 * Gets a path in the temporary directory of this process
 */
const char *test_temp_path(const char *name);

#endif // TEST_HEADLESS_H
