cmake_minimum_required(VERSION 3.27)
project(procparms VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# --- Library: the main target -------------------------------------------

add_library(args args.cpp)
add_library(procparms::args ALIAS args)
target_compile_features(args PUBLIC cxx_std_23)
target_include_directories(args PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

# --- Installation / find_package(procparms) support ---------------------

install(TARGETS args EXPORT procparmsTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES args.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT procparmsTargets
    NAMESPACE procparms::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/procparms)

configure_package_config_file(procparmsConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/procparmsConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/procparms")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/procparmsConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/procparmsConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/procparmsConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/procparms")

# --- Tests (CTest) --------------------------------------------------------

enable_testing()

add_executable(procparms_tests main.cpp)
target_link_libraries(procparms_tests PRIVATE args)

# Each CLI test runs in its own process so the global option registry
# starts fresh; the remaining arguments are passed to the test driver.
function(procparms_add_cli_test name)
    add_test(NAME ${name} COMMAND procparms_tests ${name} ${ARGN})
endfunction()

add_test(NAME unit COMMAND procparms_tests unit)
procparms_add_cli_test(cli_defaults)
procparms_add_cli_test(cli_assign_eq --message=Hi --id=42 --fini=yes extra1 extra2)
procparms_add_cli_test(cli_space_value --id 7)
procparms_add_cli_test(cli_flag --fini)
procparms_add_cli_test(cli_flag_false --fini=no)
procparms_add_cli_test(cli_unknown --bogus=1)
procparms_add_cli_test(cli_bad_value --id=abc)
procparms_add_cli_test(cli_double_assign --id=1 --id=2)
procparms_add_cli_test(cli_missing_value --id)
procparms_add_cli_test(cli_separator -- --fini)
procparms_add_cli_test(cli_help --help)

# --- Static analysis (clang-tidy) -----------------------------------------

# "make tidy" / "cmake --build . --target tidy": runs clang-tidy with the
# project's .clang-tidy config over the library and test sources.
# Override the binary with -DCLANG_TIDY_EXE=/path/to/clang-tidy.
find_program(CLANG_TIDY_EXE NAMES clang-tidy)
if(CLANG_TIDY_EXE)
    add_custom_target(tidy
        COMMAND ${CLANG_TIDY_EXE}
            ${CMAKE_CURRENT_SOURCE_DIR}/args.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
            -- -std=c++23 -I${CMAKE_CURRENT_SOURCE_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Running clang-tidy (see .clang-tidy)"
        VERBATIM)
else()
    message(STATUS "clang-tidy not found: the 'tidy' target is unavailable")
endif()

# --- Documentation --------------------------------------------------------

# "make doc" / "cmake --build . --target doc": runs Doxygen with the
# project's Doxyfile, generating HTML into doc/html/.
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    doxygen_add_docs(doc
        args.h args.cpp main.cpp docs/mainpage.md Doxyfile
        CONFIG_FILE ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile
        COMMENT "Generating API documentation with Doxygen -> doc/html/index.html")
else()
    message(STATUS "Doxygen not found: the 'doc' target is unavailable")
endif()
