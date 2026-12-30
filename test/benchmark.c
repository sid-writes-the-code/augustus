#define _XOPEN_SOURCE 700

#include "headless.h"

#include "city/finance.h"
#include "city/labor.h"
#include "city/population.h"
#include "city/sentiment.h"
#include "core/time.h"
#include "game/file.h"
#include "game/file_io.h"
#include "game/tick.h"
#include "game/time.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define TICKS_PER_MONTH (GAME_TIME_TICKS_PER_DAY * GAME_TIME_DAYS_PER_MONTH)

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000.0 + t.tv_nsec / 1000.0;
}

static void describe_city(void)
{
    printf("Population %d, buildings %d, walkers %d\n", city_population(),
        test_city_count_buildings(), test_city_count_figures());
    printf("Sentiment %d, unemployment %d%%, workers needed %d, treasury %d\n", city_sentiment(),
        city_labor_unemployment_percentage(), city_labor_workers_needed(), city_finance_treasury());
}

static int measure(int months)
{
    // Each tick of a day updates another part of the city, so measure those separately
    double total[GAME_TIME_TICKS_PER_DAY] = { 0 };
    double slowest = 0;
    double sum = 0;
    for (int i = 0; i < months * TICKS_PER_MONTH; i++) {
        time_set_millis(time_get_millis() + 20);
        int tick = game_time_tick();
        double start = now_us();
        game_tick_run();
        double elapsed = now_us() - start;
        total[tick] += elapsed;
        sum += elapsed;
        if (elapsed > slowest) {
            slowest = elapsed;
        }
    }
    int days = months * GAME_TIME_DAYS_PER_MONTH;
    if (days <= 0) {
        return 1;
    }
    printf("Population after %d months %d, average tick %.1f us, slowest tick %.1f us, state %08x\n",
        months, city_population(),
        sum / (days * GAME_TIME_TICKS_PER_DAY), slowest, test_city_checksum());
    for (int tick = 0; tick < GAME_TIME_TICKS_PER_DAY; tick++) {
        printf("tick %2d: %8.1f us\n", tick, total[tick] / days);
    }
    return 1;
}

int test_benchmark(int blocks, int months_to_grow, int months, const char *save_as)
{
    test_city_create_large(blocks);
    test_city_run(months_to_grow);
    describe_city();
    if (save_as && !game_file_io_write_saved_game(save_as)) {
        fprintf(stderr, "FAILED: unable to save the city to %s\n", save_as);
        return 0;
    }
    return measure(months);
}

int test_benchmark_saved_game(const char *filename, int months)
{
    if (game_file_load_saved_game(filename) != FILE_LOAD_SUCCESS) {
        fprintf(stderr, "FAILED: unable to load %s\n", filename);
        return 0;
    }
    describe_city();
    return measure(months);
}
