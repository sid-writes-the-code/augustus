# Building Julius

To build Julius, you need:

- a compiler
- `cmake`
- `SDL2`
- `SDL2_mixer`
- `libpng` (optional, a bundled copy will be used if not found)

After downloading or cloning the sources, run the following commands:

	$ mkdir build && cd build
	$ cmake ..
	$ make

This results in a `julius` executable for your platform.

See [Running Julius (wiki)](https://github.com/bvschaik/julius/wiki/Running-Julius) for instructions on how to configure Julius.

See [Building Julius (Wiki)](https://github.com/bvschaik/julius/wiki/Building-Julius) for detailed build instructions and additional CMake flags.

## Running the tests

The tests run parts of the game without opening a window and don't need the Caesar 3 files. They work on Linux and macOS:

	$ mkdir build && cd build
	$ cmake -DBUILD_TESTS=ON ..
	$ make augustus_tests
	$ ctest --output-on-failure

* `city_simulation` builds a small city, plays 24 months and compares the state of each month with `test/city_checksums.txt`.
  If a change is meant to alter how a city plays out, record the new results with
  `./test/augustus_tests city-update ../test/city_checksums.txt` and commit the file.
* `city_save_and_load` checks that a city that is saved and loaded continues in the same way.
* `damaged_files` loads saved games and scenarios with damaged data and checks that the game doesn't crash.
