#include "headless.h"

#include "building/building.h"
#include "building/construction.h"
#include "building/count.h"
#include "city/finance.h"
#include "city/population.h"
#include "core/string.h"
#include "core/time.h"
#include "figure/figure.h"
#include "game/file.h"
#include "game/file_editor.h"
#include "game/file_io.h"
#include "game/tick.h"
#include "game/time.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/routing_terrain.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/editor_map.h"
#include "scenario/property.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_SIZE_60 1
#define ENTRY_Y 30
#define ROAD_LEFT 12
#define ROAD_RIGHT 34
#define ROAD_TOP 22
#define ROAD_BOTTOM 30
#define CHECKED_MONTHS 24
#define TICKS_PER_MONTH (GAME_TIME_TICKS_PER_DAY * GAME_TIME_DAYS_PER_MONTH)
#define MAX_LINE 200

static void fail(const char *message)
{
    fprintf(stderr, "FAILED: %s\n", message);
    exit(1);
}

// Builds the same way as a player who drags the mouse from the start tile to the end tile
static void build(building_type type, int x_start, int y_start, int x_end, int y_end)
{
    int treasury = city_finance_treasury();
    building_construction_set_type(type, 0);
    building_construction_start(x_start, y_start, map_grid_offset(x_start, y_start));
    building_construction_update(x_end, y_end, map_grid_offset(x_end, y_end));
    building_construction_place();
    building_construction_clear_type();
    if (treasury == city_finance_treasury()) {
        fprintf(stderr, "FAILED: unable to place building type %d at %d,%d\n", type, x_start, y_start);
        exit(1);
    }
}

static void place(building_type type, int x, int y)
{
    build(type, x, y, x, y);
}

static void place_road(int x_start, int y_start, int x_end, int y_end)
{
    build(BUILDING_ROAD, x_start, y_start, x_end, y_end);
}

static void set_terrain(int x_start, int y_start, int size, int terrain)
{
    for (int y = y_start; y < y_start + size; y++) {
        for (int x = x_start; x < x_start + size; x++) {
            map_terrain_set(map_grid_offset(x, y), terrain);
        }
    }
}

static void start_empty_map(void)
{
    game_file_editor_create_scenario(MAP_SIZE_60);
    scenario_editor_set_entry_point(0, ENTRY_Y);
    scenario_editor_set_exit_point(59, ENTRY_Y);
    set_terrain(18, 31, 9, TERRAIN_MEADOW);
    set_terrain(40, 50, 6, TERRAIN_WATER);
    set_terrain(2, 2, 6, TERRAIN_TREE);
    set_terrain(10, 2, 4, TERRAIN_ROCK);

    if (!game_file_io_write_scenario("test.mapx")) {
        fail("unable to write the test map");
    }
    int started = game_file_start_scenario_by_name(string_from_ascii("test"));
    remove("test.mapx");
    if (!started) {
        fail("unable to start the test map");
    }
}

void test_city_create(void)
{
    headless_reset_random();
    start_empty_map();
    city_finance_process_cheat();
    city_finance_process_cheat();

    // One loop of road, so that walkers can't stray from the city
    place_road(ROAD_LEFT, ROAD_TOP, ROAD_RIGHT, ROAD_TOP);
    place_road(ROAD_LEFT, ROAD_BOTTOM, ROAD_RIGHT, ROAD_BOTTOM);
    place_road(ROAD_LEFT, ROAD_TOP, ROAD_LEFT, ROAD_BOTTOM);
    place_road(ROAD_RIGHT, ROAD_TOP, ROAD_RIGHT, ROAD_BOTTOM);

    for (int x = ROAD_LEFT + 1; x < ROAD_RIGHT - 1; x += 5) {
        place(BUILDING_WELL, x, ROAD_TOP - 1);
        place(BUILDING_WELL, x, ROAD_BOTTOM - 1);
        build(BUILDING_HOUSE_VACANT_LOT, x + 1, ROAD_TOP - 2, x + 4, ROAD_TOP - 1);
        build(BUILDING_HOUSE_VACANT_LOT, x + 1, ROAD_BOTTOM - 2, x + 4, ROAD_BOTTOM - 1);
    }

    place(BUILDING_PREFECTURE, 11, 24);
    place(BUILDING_ENGINEERS_POST, 11, 26);
    place(BUILDING_PREFECTURE, 35, 24);
    place(BUILDING_ENGINEERS_POST, 35, 26);
    place(BUILDING_PREFECTURE, 33, 23);
    place(BUILDING_SENATE, 13, 23);
    place(BUILDING_SMALL_TEMPLE_CERES, 18, 23);
    place(BUILDING_SMALL_TEMPLE_MARS, 20, 23);
    place(BUILDING_THEATER, 22, 23);
    place(BUILDING_ACTOR_COLONY, 24, 23);
    place(BUILDING_SCHOOL, 27, 23);
    place(BUILDING_DOCTOR, 29, 23);
    place(BUILDING_BARBER, 30, 23);

    place(BUILDING_WAREHOUSE, 12, 31);
    place(BUILDING_GRANARY, 15, 31);
    place(BUILDING_WHEAT_FARM, 18, 31);
    place(BUILDING_WHEAT_FARM, 21, 31);
    place(BUILDING_VEGETABLE_FARM, 24, 31);
    place(BUILDING_POTTERY_WORKSHOP, 27, 31);
    place(BUILDING_MARKET, 29, 31);
    place(BUILDING_FORUM, 31, 31);

    map_tiles_update_all_roads();
    map_routing_update_all();
}

void test_city_run(int months)
{
    for (int i = 0; i < months * TICKS_PER_MONTH; i++) {
        time_set_millis(time_get_millis() + 20);
        game_tick_run();
    }
}

static uint8_t *save_city(size_t *size)
{
    const char *filename = test_temp_path("city.svx");
    if (!game_file_io_write_saved_game(filename)) {
        fail("unable to save the city");
    }
    uint8_t *data = test_read_file(filename, size);
    remove(filename);
    if (!data) {
        fail("unable to read the saved city");
    }
    return data;
}

static uint32_t checksum(const uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ data[i]) * 16777619u;
    }
    return hash;
}

static int count_figures(void)
{
    int total = 0;
    for (unsigned int i = 1; i < figure_count(); i++) {
        if (figure_get(i)->state == FIGURE_STATE_ALIVE) {
            total++;
        }
    }
    return total;
}

static int count_buildings(void)
{
    int total = 0;
    for (int i = 1; i < building_count(); i++) {
        if (building_get(i)->state == BUILDING_STATE_IN_USE) {
            total++;
        }
    }
    return total;
}

static void describe_city(int month, char *line)
{
    size_t size;
    uint8_t *data = save_city(&size);
    snprintf(line, MAX_LINE, "month %d population %d treasury %d buildings %d walkers %d state %08x\n", month,
        city_population(), city_finance_treasury(), count_buildings(), count_figures(), checksum(data, size));
    free(data);
}

int test_city_checksums(const char *expected_file, int update)
{
    FILE *fp = fopen(expected_file, update ? "w" : "r");
    if (!fp) {
        fprintf(stderr, "FAILED: unable to open %s\n", expected_file);
        return 0;
    }
    test_city_create();
    for (int month = 1; month <= CHECKED_MONTHS; month++) {
        test_city_run(1);
        char line[MAX_LINE];
        describe_city(month, line);
        if (update) {
            fputs(line, fp);
            continue;
        }
        char expected[MAX_LINE] = { 0 };
        if (!fgets(expected, MAX_LINE, fp) || strcmp(line, expected) != 0) {
            fprintf(stderr, "FAILED: the test city no longer plays out as recorded\n  expected: %s  actual:   %s"
                "If the change in gameplay is intended, record it with: augustus_tests city-update <checksum file>\n",
                expected, line);
            fclose(fp);
            return 0;
        }
    }
    fclose(fp);
    return 1;
}

int test_city_roundtrip(void)
{
    test_city_create();
    test_city_run(18);
    size_t size_before;
    uint8_t *before = save_city(&size_before);
    int population = city_population();
    int treasury = city_finance_treasury();
    int buildings = count_buildings();
    int figures = count_figures();
    if (population == 0 || figures == 0) {
        fail("nobody lives in the test city, so the test is meaningless");
    }

    const char *filename = test_temp_path("city.svx");
    if (!test_write_file(filename, before, size_before)) {
        fail("unable to write the saved city");
    }
    free(before);
    int loaded = game_file_load_saved_game(filename);
    remove(filename);
    if (loaded != FILE_LOAD_SUCCESS) {
        fail("unable to load the saved city");
    }
    if (population != city_population() || treasury != city_finance_treasury() ||
        buildings != count_buildings() || figures != count_figures()) {
        fprintf(stderr, "FAILED: city changed after loading: population %d to %d, treasury %d to %d, "
            "buildings %d to %d, walkers %d to %d\n", population, city_population(), treasury,
            city_finance_treasury(), buildings, count_buildings(), figures, count_figures());
        return 0;
    }
    test_city_run(12);
    if (city_population() == 0) {
        fail("everybody left the city after loading it");
    }
    return 1;
}
