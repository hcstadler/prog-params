#ifndef ARGS_H
#define ARGS_H

/// @file args.h
/// @brief Convenient C++23 command line option handling.

#include <charconv>
#include <concepts>
#include <expected>
#include <flat_map>
#include <format>
#include <functional>
#include <istream>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

/// @brief Command line option definition and parsing.
namespace Arg {

    // ------------------------------------------------------------------
    // Value parsing
    // ------------------------------------------------------------------

    /// @brief Parses a boolean from its textual representation.
    /// @param srep One of: t, true, y, yes, 1 (true) or f, false, n, no, 0 (false).
    /// @param val Output value.
    /// @return true if @p srep was recognized.
    [[nodiscard]] bool parse_bool (std::string_view srep, bool &val);

    /// @brief Parses the complete string @p srep into @p val.
    /// @return true on success; fails if trailing characters remain.
    /// @note Arithmetic types use std::from_chars (locale-independent,
    ///       allocation-free); std::string accepts any text; bool uses
    ///       parse_bool(); other types fall back to stream extraction.
    template <typename T> bool parse (std::string_view srep, T &val)
    {
        if constexpr (std::same_as<T, bool>) {
            return parse_bool (srep, val);
        } else if constexpr (std::same_as<T, std::string>) {
            val = srep;
            return true;
        } else if constexpr (std::is_arithmetic_v<T>) {
            // Locale-independent, allocation-free (std::from_chars).
            auto res = std::from_chars (srep.data (), srep.data () + srep.size (), val);
            return res.ec == std::errc{} && res.ptr == srep.data () + srep.size ();
        } else {
            std::istringstream is{std::string (srep)};
            is >> val;
            return !is.fail () && is.eof ();
        }
    }

    // ------------------------------------------------------------------
    // Option registry
    // ------------------------------------------------------------------

    struct option;

    /// @brief Checks that an option name is non-empty and contains only
    ///        alphanumeric characters or underscores.
    [[nodiscard]] bool option_name_valid (std::string_view name);

    namespace detail {
        // Meyers singleton: initialized on first use, immune to the
        // static initialization order fiasco when options self-register.
        inline auto &registry ()
        {
            static std::flat_map<std::string, option *, std::less<>> map;
            return map;
        }
    }

    /// @brief Read-only view of all registered options (option name → option),
    ///        for iteration and help output.
    inline const auto &options () { return detail::registry (); }

    /// @brief Type-erased base class for command line options.
    ///
    /// Derived options self-register in Arg::options() on construction and
    /// typically have static storage duration.
    struct option {
        /// @brief Category used when none is given.
        constexpr static int default_category = 0;

        /// @brief Priority of a freshly declared option (lower than any assignment).
        constexpr static int initial_priority = -1;
        /// @brief Priority used for values coming from the command line.
        constexpr static int default_priority = 0;

        /// @brief true while the option still holds its default value.
        bool is_default = true;
        /// @brief Option name as used on the command line (without the leading --).
        std::string name;
        /// @brief Help text.
        std::string description;
        /// @brief Current priority; a higher-priority assignment wins.
        int priority;
        /// @brief Grouping used by parser::print_help().
        int category;

        /// @brief Constructs an option; derived classes register it in Arg::options().
        option (std::string_view name_, std::string_view description_, int priority_ = initial_priority,
                int category_ = default_category)
            : name (name_), description (description_), priority (priority_), category (category_)
        {
        }

        virtual ~option () = default;

        /// @brief true for options that act as flags and take no value (e.g. bool).
        [[nodiscard]] virtual bool is_flag () const noexcept { return false; }
        /// @brief Assigns a value parsed from @p value.
        /// @return true on success; false if the text could not be parsed.
        [[nodiscard]] virtual bool from_string (std::string_view value, int priority = default_priority) = 0;
        /// @brief Current value as text.
        [[nodiscard]] virtual std::string value_string () const = 0;
        /// @brief Default value as text ("none" if the option has no default).
        [[nodiscard]] virtual std::string default_value_string () const = 0;
    };

    /// @brief An option holding a value of type @p T.
    ///
    /// Registers itself in Arg::options() on construction.
    /// @tparam T Value type; must be parseable by Arg::parse().
    template <typename T> struct basic_option : public option {
        /// @brief The value type.
        using type = T;
        /// @brief Current value.
        type value{};

        /// @brief Constructs and registers the option.
        /// @throws std::invalid_argument if the name is not option_name_valid().
        basic_option (std::string_view name_, std::string_view description_, int priority_ = initial_priority,
                      int category_ = default_category)
            : option (name_, description_, priority_, category_)
        {
            if (!option_name_valid (name))
                throw std::invalid_argument (
                    std::format ("option name may only contain alphanumeric and _ characters: '{}'", name));
            detail::registry ()[this->name] = this;
        }

        /// @brief Assigns @p value_ if @p priority_ beats the current priority.
        /// @throws std::logic_error on a double assignment with equal priority.
        type &assign (const type &value_, int priority_ = default_priority)
        {
            if (priority_ == priority)
                throw std::logic_error (
                    std::format ("double assignment with priority {} for option {}", priority_, name));
            if (priority_ > priority) {
                value = value_;
                priority = priority_;
                is_default = false; // only when the value was actually assigned
            }
            return value;
        }

        [[nodiscard]] bool is_flag () const noexcept override { return std::same_as<T, bool>; }

        [[nodiscard]] bool from_string (std::string_view value_string, int priority_ = default_priority) override
        {
            type value_;
            if (parse (value_string, value_)) {
                assign (value_, priority_);
                return true;
            }
            return false;
        }

        [[nodiscard]] std::string value_string () const override
        {
            if constexpr (std::same_as<T, bool>)
                return value ? "true" : "false";
            else if constexpr (requires { std::format ("{}", value); })
                return std::format ("{}", value);
            else {
                std::ostringstream oss;
                oss << value;
                return oss.str ();
            }
        }

        [[nodiscard]] std::string default_value_string () const override { return "none"; }

        /// @brief Access to the current value.
        const type &operator() () const noexcept { return value; }
        /// @brief Mutable access to the current value.
        type &operator() () noexcept { return value; }

        /// @brief Implicit conversion to a const reference to the current value.
        operator const type &() const noexcept { return value; }
        /// @brief Implicit conversion to a reference to the current value.
        operator type &() noexcept { return value; }

        basic_option (const basic_option &) = delete;
        basic_option &operator= (const basic_option &) = delete;
    };

    /// @brief A basic_option with a default value, kept until the first
    ///        successful assignment.
    template <typename T> struct option_with_default : public basic_option<T> {
        /// @brief The default value.
        const T default_value;

        /// @brief Constructs the option and sets @p def_value as value and default.
        option_with_default (std::string_view name, const T &def_value, std::string_view description,
                             int priority = option::initial_priority, int category = option::default_category)
            : basic_option<T> (name, description, priority, category), default_value (def_value)
        {
            basic_option<T>::value = def_value;
        }

        [[nodiscard]] std::string default_value_string () const override
        {
            if constexpr (std::same_as<T, bool>)
                return default_value ? "true" : "false";
            else if constexpr (requires { std::format ("{}", default_value); })
                return std::format ("{}", default_value);
            else {
                std::ostringstream oss;
                oss << default_value;
                return oss.str ();
            }
        }
    };

    // ------------------------------------------------------------------
    // Command line parser
    // ------------------------------------------------------------------

    /// @brief Parses a command line and holds the results.
    ///
    /// Supported syntax: "--name=value", "--name value", boolean flags
    /// ("--flag"), "--help" / "-h" and "--" to stop option processing.
    class parser {
      public:
        /// @brief Program name, taken from argv[0].
        std::string program_name = "program";
        /// @brief Positional arguments (everything not recognized as an option).
        std::vector<std::string> args;
        /// @brief Set when "--help" or "-h" was given.
        bool help_requested = false;

        /// @brief Parses @p argc / @p argv.
        /// @return Nothing on success, otherwise an error message.
        /// @note Does not throw for user input errors; a double assignment
        ///       with equal priority is reported through the error message.
        // NOLINTNEXTLINE(modernize-avoid-c-arrays)
        std::expected<void, std::string> parse (int argc, char *argv[]);

        /// @brief Prints all registered options to @p os, grouped by category
        ///        and sorted by descending priority within each category.
        void print_help (std::ostream &os) const;
    };

    /// @brief The default global parser instance (function-local static),
    ///        so options can self-register at static initialization time.
    inline parser &global_parser ()
    {
        static parser p;
        return p;
    }

    /// @brief Convenience wrapper: parses into Arg::global_parser().
    /// @see parser::parse
    // NOLINTNEXTLINE(modernize-avoid-c-arrays)
    inline std::expected<void, std::string> parse (int argc, char *argv[])
    {
        return global_parser ().parse (argc, argv);
    }

}

/// @brief std::format support for typed options: formats the current value.
template <typename T>
    requires std::formattable<T, char>
struct std::formatter<Arg::basic_option<T>, char> {
    /// @brief No format specifiers are supported; parses an empty spec.
    constexpr auto parse (std::format_parse_context &ctx) { return ctx.begin (); }
    /// @brief Formats @p opt as its current value.
    auto format (const Arg::basic_option<T> &opt, std::format_context &ctx) const
    {
        return std::format_to (ctx.out (), "{}", opt.value);
    }
};

/// @brief Declares an inline static option with a default value, typically
///        as a member of a struct.
/// @param name Variable name; also used as the option name (stringified with the # operator).
/// @param type Value type, e.g. std::string, int, bool.
/// @param default Default value.
/// @param description Help text shown by parser::print_help().
/// @param category Help category used for grouping.
#define OPTION_WITH_DEFAULT(name, type, default, description, category)                                                \
    inline static Arg::option_with_default<type> name                                                                  \
    {                                                                                                                  \
        #name, default, description, Arg::option::initial_priority, category                                           \
    }

#endif // ARGS_H
