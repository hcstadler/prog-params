/// @file args.cpp
/// @brief Implementation of Arg::parser and the parsing helpers declared in args.h.

#include "args.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <ranges>
#include <string_view>

namespace {

    constexpr std::array<std::string_view, 5> rep_true = {"t", "true", "y", "yes", "1"};
    constexpr std::array<std::string_view, 5> rep_false = {"f", "false", "n", "no", "0"};

}

namespace Arg {

    bool option_name_valid (std::string_view name)
    {
        return !name.empty () && std::ranges::all_of (name, [] (char c) {
            return std::isalnum (static_cast<unsigned char> (c)) || c == '_';
        });
    }

    bool parse_bool (std::string_view srep, bool &val)
    {
        if (std::ranges::find (rep_true, srep) != rep_true.end ()) {
            val = true;
            return true;
        }
        if (std::ranges::find (rep_false, srep) != rep_false.end ()) {
            val = false;
            return true;
        }
        return false;
    }

    // NOLINTNEXTLINE(modernize-avoid-c-arrays)
    std::expected<void, std::string> parser::parse (int argc, char *argv[])
    {
        if (argc > 0)
            program_name = argv[0];

        bool options_done = false;
        for (int cur = 1; cur < argc; ++cur) {
            std::string_view arg = argv[cur];

            if (options_done) {
                args.emplace_back (arg);
                continue;
            }
            if (arg == "--") {
                options_done = true;
                continue;
            }
            if (arg == "--help" || arg == "-h") {
                help_requested = true;
                continue;
            }
            if (!arg.starts_with ("--") || arg.size () <= 2) {
                args.emplace_back (arg);
                continue;
            }

            std::string_view body = arg.substr (2);
            auto eq = body.find ('=');
            std::string_view name = body.substr (0, eq);

            auto &reg = detail::registry ();
            auto it = reg.find (name); // heterogeneous lookup, no allocation
            if (it == reg.end ())
                return std::unexpected (std::format ("unknown option: --{}", name));
            option *opt = it->second;

            std::string value;
            if (eq != std::string_view::npos) {
                value = body.substr (eq + 1);
            } else if (opt->is_flag ()) {
                value = "true";
            } else {
                if (cur + 1 >= argc)
                    return std::unexpected (std::format ("option --{} requires a value", name));
                value = argv[++cur];
            }

            try {
                if (!opt->from_string (value, option::default_priority))
                    return std::unexpected (std::format ("unable to parse value '{}' for option --{}", value, name));
            } catch (const std::logic_error &ex) {
                return std::unexpected (ex.what ());
            }
        }
        return {};
    }

    void parser::print_help (std::ostream &os) const
    {
        std::vector<const option *> opts;
        opts.reserve (detail::registry ().size ());
        for (const auto &[name, opt] : detail::registry ())
            opts.push_back (opt);

        std::ranges::sort (opts, [] (const option *a, const option *b) {
            if (a->category != b->category)
                return a->category < b->category;
            if (a->priority != b->priority)
                return a->priority > b->priority; // higher priority first
            return a->name < b->name;
        });

        int current_category = -1;
        for (const option *opt : opts) {
            if (opt->category != current_category) {
                current_category = opt->category;
                os << std::format ("category {}:\n", current_category);
            }
            os << std::format ("  --{:<12} {} (default: {})\n", opt->name, opt->description,
                               opt->default_value_string ());
        }
    }

}
