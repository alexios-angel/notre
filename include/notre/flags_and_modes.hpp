#ifndef NOTRE_FLAGS_AND_MODES_HPP
#define NOTRE_FLAGS_AND_MODES_HPP

#include "../ctll/list.hpp"
#include "utility.hpp"

// The options of a match, which are types. They stand behind the pattern:
// match<"[a-z]+", case_insensitive>(text).

namespace notre {

/// ^ and $ match only where the subject begins and ends, and . matches line
/// ends, too. This holds for all functions that aren't called multiline_.
NOTRE_EXPORT struct singleline {};

/// ^ and $ match where a line begins and ends, and . matches no line end.
NOTRE_EXPORT struct multiline {};

/// Every letter matches only itself, which is how a match begins.
NOTRE_EXPORT struct case_sensitive {};

/// Every letter from a to z matches its other case, too.
NOTRE_EXPORT struct case_insensitive {};

using ci = case_insensitive;
using cs = case_sensitive;

/// Has the functions that the callouts of a pattern call, such as (?C1). See
/// callouts.hpp.
NOTRE_EXPORT template <typename... Handler> struct with_callouts {};

/// The options as values. Of two that contradict each other the last one holds.
struct flags {
  bool multiline = false;
  bool case_insensitive = false;

  constexpr flags() = default;

  template <typename Option> constexpr explicit flags(Option option) noexcept {
    set_flag(option);
  }
  template <typename... Options>
  constexpr explicit flags(ctll::list<Options...>) noexcept {
    (set_flag(Options()), ...);
  }

  constexpr void set_flag(notre::singleline) noexcept { multiline = false; }
  constexpr void set_flag(notre::multiline) noexcept { multiline = true; }
  constexpr void set_flag(notre::case_sensitive) noexcept {
    case_insensitive = false;
  }
  constexpr void set_flag(notre::case_insensitive) noexcept {
    case_insensitive = true;
  }
  template <typename... Handler>
  constexpr void set_flag(with_callouts<Handler...>) noexcept {}
};

constexpr bool is_case_insensitive(flags how) { return how.case_insensitive; }

} // namespace notre

#endif
