#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE // mkdtemp() on macOS

#include "headless.h"

#include "assets/assets.h"
#include "building/monument.h"
#include "building/properties.h"
#include "core/encoding.h"
#include "core/image.h"
#include "core/lang.h"
#include "core/random.h"
#include "core/time.h"
#include "game/campaign.h"
#include "game/resource.h"
#include "game/state.h"
#include "graphics/renderer.h"
#include "graphics/window.h"
#include "platform/prefs.h"
#include "scenario/scenario.h"

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MINIMAP_BUFFER_WIDTH 512
#define MINIMAP_BUFFER_HEIGHT 512

int test_rand(void);
void test_srand(unsigned int seed);
time_t test_time(time_t *t);

static uint32_t random_state;
static color_t minimap_buffer[MINIMAP_BUFFER_WIDTH * MINIMAP_BUFFER_HEIGHT];
static char temp_directory[200];
static pid_t main_process;

int test_rand(void)
{
    random_state = random_state * 1103515245u + 12345u;
    return (int) ((random_state >> 16) & 0x7fff);
}

void test_srand(unsigned int seed)
{
    random_state = seed;
}

time_t test_time(time_t *t)
{
    if (t) {
        *t = 1000;
    }
    return 1000;
}

int image_group(int group)
{
    return 1 + group;
}

int assets_get_group_id(const char *assetlist_name)
{
    return IMAGE_MAIN_ENTRIES;
}

int assets_get_image_id(const char *assetlist_name, const char *image_name)
{
    return IMAGE_MAIN_ENTRIES;
}

static int has_custom_image(custom_image_type type)
{
    return 0;
}

static void create_custom_image(custom_image_type type, int width, int height, int is_yuv)
{
    if (width < 0 || width > MINIMAP_BUFFER_WIDTH || height < 0 || height > MINIMAP_BUFFER_HEIGHT) {
        fprintf(stderr, "Invalid image size requested: %d x %d\n", width, height);
        abort();
    }
}

static color_t *get_custom_image_buffer(custom_image_type type, int *actual_texture_width)
{
    *actual_texture_width = MINIMAP_BUFFER_WIDTH;
    return minimap_buffer;
}

static void ignore_custom_image(custom_image_type type)
{
}

static void get_max_image_size(int *width, int *height)
{
    *width = 4096;
    *height = 4096;
}

static int has_image_atlas(atlas_type type)
{
    return 0;
}

static void free_image_atlas(atlas_type type)
{
}

static void update_scale(int city_scale)
{
}

static const graphics_renderer_interface renderer = {
    .has_custom_image = has_custom_image,
    .create_custom_image = create_custom_image,
    .get_custom_image_buffer = get_custom_image_buffer,
    .release_custom_image_buffer = ignore_custom_image,
    .update_custom_image = ignore_custom_image,
    .get_max_image_size = get_max_image_size,
    .has_image_atlas = has_image_atlas,
    .free_image_atlas = free_image_atlas,
    .update_scale = update_scale
};

// Writes stand-ins for the original game's text files, in which every text is "text"
static void load_placeholder_texts(void)
{
    static const int TEXT_GROUPS = 1000;
    static const int STRINGS_PER_GROUP = 400;
    static const int TEXT_HEADER_SIZE = 28;
    static const int MESSAGE_FILE_SIZE = 33000;
    size_t text_start = TEXT_HEADER_SIZE + TEXT_GROUPS * 8;
    size_t text_size = text_start + STRINGS_PER_GROUP * 5;
    uint8_t *texts = calloc(1, text_size);
    uint8_t *messages = calloc(1, MESSAGE_FILE_SIZE);
    if (!texts || !messages) {
        exit(2);
    }
    // Every group starts at offset 0 of the text data, which is what the zeroed index says
    for (int i = 0; i < STRINGS_PER_GROUP; i++) {
        memcpy(&texts[text_start + i * 5], "text", 5);
    }
    int loaded = test_write_file("c3.eng", texts, text_size) &&
        test_write_file("c3_mm.eng", messages, MESSAGE_FILE_SIZE) && lang_load(0);
    remove("c3.eng");
    remove("c3_mm.eng");
    free(texts);
    free(messages);
    if (!loaded) {
        fprintf(stderr, "Unable to load the placeholder texts\n");
        exit(2);
    }
}

static int remove_temp_item(const char *path, const struct stat *info, int type, struct FTW *ftw)
{
    return remove(path);
}

static void remove_temp_directory(void)
{
    if (getpid() == main_process) {
        nftw(temp_directory, remove_temp_item, 16, FTW_DEPTH | FTW_PHYS);
    }
}

const char *test_temp_path(const char *name)
{
    static char path[300];
    snprintf(path, sizeof(path), "%s/%s", temp_directory, name);
    return path;
}

void headless_reset_random(void)
{
    random_init();
    test_srand(1);
    random_from_stdlib(); // Consume the seeding that happens on first use
    test_srand(1);
    time_set_millis(0);
}

void headless_init(void)
{
    const char *base = getenv("TMPDIR");
    snprintf(temp_directory, sizeof(temp_directory), "%s/augustus-test-XXXXXX", base && *base ? base : "/tmp");
    if (!mkdtemp(temp_directory)) {
        fprintf(stderr, "Unable to create a temporary directory\n");
        exit(2);
    }
    main_process = getpid();
    atexit(remove_temp_directory);
    if (chdir(temp_directory) != 0) {
        fprintf(stderr, "Unable to enter the temporary directory\n");
        exit(2);
    }

    // Keep the settings of an installed copy of the game out of the tests
    setenv("HOME", temp_directory, 1);
    setenv("XDG_DATA_HOME", temp_directory, 1);
    pref_save_user_dir("");

    graphics_renderer_set_interface(&renderer);
    encoding_determine(LANGUAGE_ENGLISH);
    scenario_settings_init();
    game_campaign_clear();
    game_state_unpause();
    headless_reset_random();
    load_placeholder_texts();
    model_reset();
    building_monument_reset_stages();
    building_properties_init();
    game_state_init();
    resource_init();

    // Any window but the city's keeps message popups in a queue instead of opening them
    static const window_type window = { WINDOW_LOGO };
    window_show(&window);
}

uint8_t *test_read_file(const char *filename, size_t *size)
{
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        return 0;
    }
    fseek(fp, 0, SEEK_END);
    long length = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *data = length > 0 ? malloc(length) : 0;
    if (data && fread(data, 1, length, fp) != (size_t) length) {
        free(data);
        data = 0;
    }
    fclose(fp);
    *size = data ? (size_t) length : 0;
    return data;
}

int test_write_file(const char *filename, const uint8_t *data, size_t size)
{
    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        return 0;
    }
    size_t written = fwrite(data, 1, size, fp);
    fclose(fp);
    return written == size;
}
