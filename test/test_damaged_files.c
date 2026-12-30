#include "headless.h"

#include "core/zlib_helper.h"
#include "game/file.h"
#include "game/file_io.h"
#include "game/save_version.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define CITY_FILE "damaged.svx"
#define SCENARIO_FILE "damaged.mapx"
#define SECONDS_PER_CASE 30
#define MAX_HEADER_WORDS 4
#define MAX_SHOWN_LINES 25

typedef enum {
    DAMAGE_NONE,
    DAMAGE_ALL_ZERO,        // Every byte is 0
    DAMAGE_ALL_ONES,        // Every number is -1
    DAMAGE_ALL_LARGE,       // Every number is large and positive
    DAMAGE_RANDOM,          // Every byte is random
    DAMAGE_SOME,            // One in 50 bytes is random
    DAMAGE_TRUNCATED,       // The file ends here
    DAMAGE_HEADER_MINUS_ONE,// One of the first numbers is -1
    DAMAGE_HEADER_ZERO = DAMAGE_HEADER_MINUS_ONE + MAX_HEADER_WORDS,
    DAMAGE_HEADER_LARGE = DAMAGE_HEADER_ZERO + MAX_HEADER_WORDS,
    DAMAGE_TYPES = DAMAGE_HEADER_LARGE + MAX_HEADER_WORDS
} damage_type;

typedef enum {
    ACTION_PLAY_CITY,
    ACTION_PREVIEW_CITY,
    ACTION_LOAD_SCENARIO,
    ACTION_PREVIEW_SCENARIO,
    ACTION_TYPES
} action_type;

static const char *ACTION_NAMES[ACTION_TYPES] = {
    "play city", "preview city", "load scenario", "preview scenario"
};

// Damages are applied as the game reads the file, after decompression, so that they reach the code that uses the data
static struct {
    int active;
    int reads;
    int damaged_read;
    damage_type type;
    uint32_t random;
} damage;

size_t test_fread(void *ptr, size_t size, size_t count, FILE *fp);
int test_zlib_decompress(void *input, int input_length, void *output, int output_length, int *bytes_written);

static uint8_t next_random_byte(void)
{
    damage.random = damage.random * 1103515245u + 12345u;
    return (uint8_t) (damage.random >> 16);
}

static void overwrite_word(uint8_t *data, size_t size, int word, uint32_t value)
{
    for (size_t i = 0; i < 4; i++) {
        if (word * 4 + i < size) {
            data[word * 4 + i] = (uint8_t) (value >> (i * 8));
        }
    }
}

// Returns whether the read still succeeds
static int apply_damage(uint8_t *data, size_t size)
{
    if (!damage.active) {
        return 1;
    }
    int current_read = damage.reads++;
    if (damage.type == DAMAGE_TRUNCATED) {
        return current_read < damage.damaged_read;
    }
    if (current_read != damage.damaged_read) {
        return 1;
    }
    switch (damage.type) {
        case DAMAGE_NONE:
            break;
        case DAMAGE_ALL_ZERO:
            memset(data, 0, size);
            break;
        case DAMAGE_ALL_ONES:
            memset(data, 0xff, size);
            break;
        case DAMAGE_ALL_LARGE:
            memset(data, 0x7f, size);
            break;
        case DAMAGE_RANDOM:
            for (size_t i = 0; i < size; i++) {
                data[i] = next_random_byte();
            }
            break;
        case DAMAGE_SOME:
            for (size_t i = next_random_byte() % 50; i < size; i += 1 + next_random_byte() % 100) {
                data[i] = next_random_byte();
            }
            break;
        default:
            if (damage.type >= DAMAGE_HEADER_LARGE) {
                overwrite_word(data, size, damage.type - DAMAGE_HEADER_LARGE, 0x7ffffff0);
            } else if (damage.type >= DAMAGE_HEADER_ZERO) {
                overwrite_word(data, size, damage.type - DAMAGE_HEADER_ZERO, 0);
            } else {
                overwrite_word(data, size, damage.type - DAMAGE_HEADER_MINUS_ONE, 0xffffffff);
            }
            break;
    }
    return 1;
}

size_t test_fread(void *ptr, size_t size, size_t count, FILE *fp)
{
    size_t items_read = fread(ptr, size, count, fp);
    return apply_damage(ptr, items_read * size) ? items_read : 0;
}

int test_zlib_decompress(void *input, int input_length, void *output, int output_length, int *bytes_written)
{
    return zlib_helper_decompress(input, input_length, output, output_length, bytes_written) &&
        apply_damage(output, *bytes_written);
}

static int run_action(action_type action)
{
    static saved_game_info info;
    switch (action) {
        case ACTION_PLAY_CITY:
            if (game_file_load_saved_game(CITY_FILE) != FILE_LOAD_SUCCESS) {
                return 0;
            }
            damage.active = 0;
            test_city_run(1);
            return 1;
        case ACTION_PREVIEW_CITY:
            return game_file_io_read_saved_game_info(CITY_FILE, 0, &info) == SAVEGAME_STATUS_OK;
        case ACTION_LOAD_SCENARIO:
            return game_file_io_read_scenario(SCENARIO_FILE);
        case ACTION_PREVIEW_SCENARIO:
            return game_file_io_read_scenario_info(SCENARIO_FILE, &info) == SAVEGAME_STATUS_OK;
        default:
            return 0;
    }
}

static void show_output(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        return;
    }
    char line[400];
    int shown = 0;
    while (shown < MAX_SHOWN_LINES && fgets(line, sizeof(line), fp)) {
        if (shown || strstr(line, "ERROR: AddressSanitizer") || strstr(line, "runtime error")) {
            fprintf(stderr, "    %s", line);
            shown++;
        }
    }
    fclose(fp);
}

// Loads in a separate process, so that a crash only ends that process
static int run_case(action_type action, int damaged_read, damage_type type, int case_id)
{
    const char *output = "output.txt";
    pid_t child = fork();
    if (child == 0) {
        if (!freopen(output, "w", stderr) || !freopen("/dev/null", "w", stdout)) {
            _exit(3);
        }
        struct rlimit no_core = { 0, 0 };
        setrlimit(RLIMIT_CORE, &no_core);
        alarm(SECONDS_PER_CASE);
        damage.active = 1;
        damage.reads = 0;
        damage.damaged_read = damaged_read;
        damage.type = type;
        damage.random = case_id;
        run_action(action);
        _exit(0);
    }
    int status = 0;
    if (child < 0 || waitpid(child, &status, 0) != child) {
        fprintf(stderr, "FAILED: unable to start a process\n");
        exit(1);
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return 1;
    }
    fprintf(stderr, "FAILED: %s with damage type %d in read %d %s (case %d)\n", ACTION_NAMES[action], type,
        damaged_read, WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM ? "never ended" : "crashed", case_id);
    show_output(output);
    return 0;
}

static int count_reads(action_type action)
{
    damage.active = 1;
    damage.reads = 0;
    damage.type = DAMAGE_NONE;
    int success = run_action(action);
    damage.active = 0;
    if (!success) {
        fprintf(stderr, "FAILED: unable to %s from an intact file\n", ACTION_NAMES[action]);
        exit(1);
    }
    return damage.reads;
}

int test_damaged_files(int part, int total_parts, int only_case)
{
    test_city_create();
    test_city_run(6);
    if (!game_file_io_write_saved_game(CITY_FILE) || !game_file_io_write_scenario(SCENARIO_FILE)) {
        fprintf(stderr, "FAILED: unable to write the files to damage\n");
        return 0;
    }
    int failures = 0;
    int total = 0;
    int case_id = 0;
    for (action_type action = 0; action < ACTION_TYPES; action++) {
        int reads = count_reads(action);
        for (int read = 0; read < reads; read++) {
            for (damage_type type = DAMAGE_NONE + 1; type < DAMAGE_TYPES; type++, case_id++) {
                if (only_case >= 0 ? case_id != only_case : case_id % total_parts != part - 1) {
                    continue;
                }
                total++;
                failures += !run_case(action, read, type, case_id);
            }
        }
    }
    fprintf(stderr, "%d of %d damaged files made the game crash\n", failures, total);
    return failures == 0 && total > 0;
}
