# Tests that run the game engine without a window, sound or the original Caesar 3 files.
# Enable with -DBUILD_TESTS=ON, then run ctest.

option(TEST_SANITIZERS "Build the tests with the address and undefined behaviour sanitizers." ON)

set(ENGINE_FILES "")
foreach(file ${SOURCE_FILES})
    if(IS_ABSOLUTE ${file})
        list(APPEND ENGINE_FILES ${file})
    else()
        list(APPEND ENGINE_FILES ${PROJECT_SOURCE_DIR}/${file})
    endif()
endforeach()

add_executable(augustus_tests
    main.c
    headless.c
    test_city.c
    test_damaged_files.c
    benchmark.c
    ${ENGINE_FILES}
)

# The tests have their own entry point
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/platform/SDL${SDL_VERSION}/augustus.c
    PROPERTIES COMPILE_DEFINITIONS "main=augustus_main")

# Replace the C library's clock and random numbers, so that every run of a test city is identical
set_source_files_properties(
    ${PROJECT_SOURCE_DIR}/src/core/random.c
    ${PROJECT_SOURCE_DIR}/src/building/figure.c
    PROPERTIES COMPILE_DEFINITIONS "rand=test_rand;srand=test_srand;time=test_time")

# The tests have no graphics, but buildings only appear on the map if they have an image
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/core/image.c
    PROPERTIES COMPILE_DEFINITIONS "image_group=engine_image_group")
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/assets/assets.c
    PROPERTIES COMPILE_DEFINITIONS "assets_get_group_id=engine_assets_get_group_id;assets_get_image_id=engine_assets_get_image_id")

# Let the tests damage files while the game reads them. Some systems turn on _FORTIFY_SOURCE by default,
# which replaces fread() before it reaches the tests
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/game/file_io.c
    PROPERTIES COMPILE_DEFINITIONS "fread=test_fread;zlib_helper_decompress=test_zlib_decompress"
    COMPILE_OPTIONS "-U_FORTIFY_SOURCE")

if(TEST_SANITIZERS)
    target_compile_options(augustus_tests PRIVATE -g -fno-omit-frame-pointer -fsanitize=address,undefined
        -fno-sanitize-recover=bounds,null,integer-divide-by-zero)
    set_target_properties(augustus_tests PROPERTIES LINK_FLAGS "-fsanitize=address,undefined")
endif()

if(SDL_VERSION STREQUAL "3")
    target_link_libraries(augustus_tests SDL3::SDL3 SDL3_mixer::SDL3_mixer)
else()
    target_link_libraries(augustus_tests ${SDL2_LIBRARY} ${SDL2_MIXER_LIBRARY})
endif()
target_link_libraries(augustus_tests ${EASYAV1_LIBRARY} m)

add_test(NAME city_simulation COMMAND augustus_tests city ${CMAKE_CURRENT_SOURCE_DIR}/city_checksums.txt)
add_test(NAME city_save_and_load COMMAND augustus_tests roundtrip)
foreach(part 1 2 3 4)
    add_test(NAME damaged_files_${part} COMMAND augustus_tests damaged ${part} 4)
endforeach()
