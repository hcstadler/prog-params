/// @file main.cpp
/// @brief Test driver for the args library, run via CTest.
///
/// Usage: procparms_tests <test-name> [command line args...]
///
/// "unit" runs internal unit tests. Every cli_* test runs in its own
/// process (registered as a separate CTest test with its own command
/// line arguments), so the global option registry starts fresh each time.

#include "args.h"
#include <iostream>
#include <print>
#include <stdexcept>
#include <string>

namespace {
    struct Args final {
        OPTION_WITH_DEFAULT (message, std::string, "Hello World!", "The message string", Arg::option::default_category);
        OPTION_WITH_DEFAULT (id, int, 0, "Identifier", Arg::option::default_category);
        OPTION_WITH_DEFAULT (fini, bool, false, "Finish", Arg::option::default_category);
    };

    int failures = 0;

    void check (bool cond, const char *expr, int line)
    {
        if (!cond) {
            std::println (std::cerr, "  FAIL (line {}): {}", line, expr);
            ++failures;
        }
    }
}

/// @brief Records a failure (with file line) if @p cond is false.
#define CHECK(cond) check ((cond), #cond, __LINE__)

namespace {

    int test_unit ()
    {
        int i = 0;
        CHECK (Arg::parse<int> ("42", i) && i == 42);
        CHECK (Arg::parse<int> ("-5", i) && i == -5);
        CHECK (!Arg::parse<int> ("42x", i)); // trailing characters
        CHECK (!Arg::parse<int> ("", i));
        CHECK (!Arg::parse<int> ("abc", i));

        double d = 0;
        CHECK (Arg::parse<double> ("2.5", d) && d == 2.5);

        std::string s;
        CHECK (Arg::parse<std::string> ("anything", s) && s == "anything");
        CHECK (Arg::parse<std::string> ("", s) && s.empty ());

        bool b = false;
        CHECK (Arg::parse<bool> ("yes", b) && b);
        CHECK (Arg::parse<bool> ("0", b) && !b);
        CHECK (!Arg::parse<bool> ("maybe", b));

        CHECK (Arg::option_name_valid ("abc_1"));
        CHECK (!Arg::option_name_valid ("a-b"));
        CHECK (!Arg::option_name_valid (""));

        // Priority semantics on a dedicated option.
        Arg::option_with_default<int> prio{"unit_prio", 1, "priority test"};
        CHECK (prio.is_default);
        prio.assign (2, 5);
        CHECK (prio () == 2 && prio.priority == 5 && !prio.is_default);
        prio.assign (9, 3); // lower priority: value unchanged
        CHECK (prio () == 2);
        bool threw = false;
        try {
            prio.assign (9, 5);
        } catch (const std::logic_error &) {
            threw = true;
        }
        CHECK (threw); // double assignment with equal priority

        return failures == 0 ? 0 : 1;
    }

    int run_cli (const std::string &test, Arg::parser &p, const std::expected<void, std::string> &res)
    {
        if (test == "cli_defaults") {
            CHECK (res.has_value ());
            CHECK (Args::message () == "Hello World!");
            CHECK (Args::id () == 0);
            CHECK (Args::fini () == false);
            CHECK (Args::message.is_default && Args::id.is_default && Args::fini.is_default);
            CHECK (p.args.empty ());
        } else if (test == "cli_assign_eq") {
            CHECK (res.has_value ());
            CHECK (Args::message () == "Hi");
            CHECK (Args::id () == 42);
            CHECK (Args::fini () == true);
            CHECK (p.args.size () == 2 && p.args[0] == "extra1" && p.args[1] == "extra2");
        } else if (test == "cli_space_value") {
            CHECK (res.has_value ());
            CHECK (Args::id () == 7);
        } else if (test == "cli_flag") {
            CHECK (res.has_value ());
            CHECK (Args::fini () == true);
            CHECK (!Args::fini.is_default);
        } else if (test == "cli_flag_false") {
            CHECK (res.has_value ());
            CHECK (Args::fini () == false);
            CHECK (!Args::fini.is_default);
        } else if (test == "cli_unknown") {
            CHECK (!res.has_value ());
            CHECK (res.error ().contains ("unknown option"));
        } else if (test == "cli_bad_value") {
            CHECK (!res.has_value ());
            CHECK (res.error ().contains ("unable to parse"));
        } else if (test == "cli_double_assign") {
            CHECK (!res.has_value ());
            CHECK (res.error ().contains ("double assignment"));
        } else if (test == "cli_missing_value") {
            CHECK (!res.has_value ());
            CHECK (res.error ().contains ("requires a value"));
        } else if (test == "cli_separator") {
            CHECK (res.has_value ());
            CHECK (p.args.size () == 1 && p.args[0] == "--fini");
            CHECK (Args::fini.is_default);
        } else if (test == "cli_help") {
            CHECK (res.has_value ());
            CHECK (p.help_requested);
        } else {
            std::println (std::cerr, "unknown test: {}", test);
            return 2;
        }
        return failures == 0 ? 0 : 1;
    }

}

/// @brief Test entry point: dispatches to the named test.
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
// NOLINTNEXTLINE(bugprone-exception-escape) // test driver: exceptions are caught below
int main (int argc, char *argv[])
{
    try {
        if (argc < 2) {
            std::println (std::cerr, "usage: {} <test-name> [args...]", argv[0]);
            return 2;
        }
        std::string test = argv[1];
        if (test == "unit")
            return test_unit ();

        Arg::parser p;
        // Shift by one so the test name acts as the "program name".
        auto res = p.parse (argc - 1, argv + 1);
        return run_cli (test, p, res);
    } catch (const std::exception &ex) {
        std::println (std::cerr, "unexpected exception: {}", ex.what ());
        return 1;
    }
}
