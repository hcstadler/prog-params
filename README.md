# procparms

Convenient C++23 command line option handling.

Options are declared as `inline static` members (usually of a struct) with the
`OPTION_WITH_DEFAULT` macro. They self-register in a global registry, so
declaring them is all that is needed.

## Example

```cpp
#include "args.h"
#include <print>

namespace {
    struct Args final {
        OPTION_WITH_DEFAULT(message, std::string, "Hello World!", "The message string", Arg::option::default_category);
        OPTION_WITH_DEFAULT(id, int, 0, "Identifier", Arg::option::default_category);
        OPTION_WITH_DEFAULT(fini, bool, false, "Finish", Arg::option::default_category);
    };
}

int main(int argc, char **argv) {
    auto &parser = Arg::global_parser();
    if (auto result = parser.parse(argc, argv); !result) {
        std::println(std::cerr, "error: {}", result.error());
        return 1;
    }
    if (parser.help_requested) {
        parser.print_help(std::cout);
        return 0;
    }
    std::println("message = {}", Args::message());
    std::println("id = {}", Args::id());
    std::println("fini = {}", Args::fini());
}
```

## Command line syntax

| Syntax            | Meaning                                             |
|-------------------|-----------------------------------------------------|
| `--name=value`    | Assign `value` to option `name`                     |
| `--name value`    | Same, with the value in the next argument           |
| `--flag`          | Boolean option: assign `true` (no value needed)     |
| `--`              | Stop option processing; the rest are positional     |
| `--help`, `-h`    | Set `parser::help_requested`                        |

Everything not recognized as an option is collected in `parser::args`.
Parse errors (unknown option, unparsable value, double assignment with equal
priority, missing value) are returned as `std::expected` error messages —
parsing never throws for user input errors.

## Priorities

Each assignment carries a priority; a higher priority wins over a lower one
(see `Arg::option::assign`). Command line assignments use
`Arg::option::default_priority`, which beats the `Arg::option::initial_priority`
of a freshly declared option, so command line values override defaults.

## Building and installing

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build          # run tests
cmake --install build --prefix /path/to/prefix
```

This installs the library, header, and CMake package config files.

### Build targets

| Target    | Description                                      |
|-----------|--------------------------------------------------|
| `args`    | The library                                      |
| `test`    | Run the CTest test suite                         |
| `tidy`    | Run clang-tidy static analysis                   |
| `doc`     | Generate Doxygen documentation → `doc/html/`     |

## Using as an installed package

```cmake
find_package(procparms 1.0 REQUIRED)
target_link_libraries(my_app PRIVATE procparms::args)
```

```sh
cmake -DCMAKE_PREFIX_PATH=/path/to/prefix ...
```

## Using as a CMake subproject

Add this repository as a subdirectory in your project:

```cmake
add_subdirectory(path/to/procparms)
target_link_libraries(my_app PRIVATE procparms::args)
```

Or with FetchContent:

```cmake
include(FetchContent)
FetchContent_Declare(procparms
    GIT_REPOSITORY https://github.com/yourorg/procparms.git
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(procparms)
target_link_libraries(my_app PRIVATE procparms::args)
```

## Requirements

- C++23 compiler (GCC 14+, Clang 18+)
- CMake 3.27+
- Optional: clang-format, clang-tidy, Doxygen

## License

This project is licensed under the GNU General Public License v3.0.
See the [LICENSE](LICENSE) file for details.
