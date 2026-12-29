#ifndef NOTRE__CALLOUTS__HPP
#define NOTRE__CALLOUTS__HPP

#include "../ctll/callout.hpp"
#include "machine.hpp"
#include "return_type.hpp"
#include "table.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <iterator>
#include <string_view>
#include <type_traits>
#endif

// (?C7) and (?C'name') call a function of the user in the middle of a match.
// The modifier with_callouts says which one. It has entries (C++20), which
// are chosen while the program is compiled:
//
//   notre::match<"a(?C'go')b(?C2)", notre::with_callouts<
//       ctll::callout<"go", [](const auto &c) { return c.position < 4; }>,
//       ctll::callout<2, [](const auto &c) { /* only looks */ }>>>(input);
//
// or one type with a map, in which each callout looks up its name:
//
//   struct handler {
//     static constexpr auto callouts() {
//       return ctll::map{std::pair{"go", ctll::function<
//           notre::callout_result(const notre::callout_data<char> &)>(...)}};
//     }
//   };
//
// A number is looked up as text: (?C7) is "7" and (?C) is "0". A callout that
// nobody knows does nothing, as in PCRE2.

namespace notre {

/// What a callout says: go on, or don't match this way. After fail the match
/// tries its other ways.
NOTRE_EXPORT enum class callout_result { proceed, fail };

/// What a callout gets to see. Positions count characters of the subject.
NOTRE_EXPORT template <typename CharT> struct callout_data {
  size_t number;         ///< the 7 of (?C7), or 0 when it has a name
  std::string_view name; ///< its name, or its number as text
  std::basic_string_view<CharT> subject;
  size_t position;    ///< where the match is now
  size_t match_start; ///< where it began
};

namespace detail {

constexpr int count_digits(int number) {
  int count = 1;
  while (number >= 10) {
    number /= 10;
    ++count;
  }
  return count;
}

/// The text by which callout I of the table T is looked up.
template <const auto &T, int I> struct callout_name {
  static constexpr node me = T.nodes[I];
  static constexpr bool is_number = me.b == none;
  static constexpr int length = is_number ? count_digits(me.a) : me.a;

  struct text {
    char at[length + 1];
  };

  static constexpr text make() {
    text all{};
    int number = me.a;
    for (int i = length - 1; i >= 0; --i) {
      const auto unit = is_number ? static_cast<char32_t>('0' + number % 10)
                                  : T.units[me.b + i];
      all.at[i] = static_cast<char>(unit);
      number /= 10;
    }
    return all;
  }

  static constexpr text content = make();
  static constexpr std::string_view view{content.at,
                                         static_cast<size_t>(length)};
};

/// Whether T is an entry, which is for one callout.
template <typename T> inline constexpr bool is_callout_entry = false;
#ifdef CTLL_CALLOUT_SUPPORTED
template <ctll::callout_key Key, auto Function>
inline constexpr bool is_callout_entry<ctll::callout<Key, Function>> = true;
#endif

template <typename Handler, typename Name> constexpr bool is_handler_of() {
  if constexpr (is_callout_entry<Handler>) {
    return Handler::key.view() == Name::view;
  } else {
    return true;
  }
}

/// Looks a callout up in the map of a type, and calls what is there.
template <typename Handler, typename Data>
constexpr bool ask_map(const Data &data) {
  const auto table = Handler::callouts();
  using function = typename std::remove_cv_t<decltype(table)>::mapped_type;
  static_assert(
      std::is_invocable_r_v<callout_result, const function &, const Data &>,
      "callout handler map values must be callable as "
      "notre::callout_result(const notre::callout_data<CharT> &) with the "
      "subject's character type");
  const auto found = table.find(data.name);
  return found == table.end() || found->second(data) == callout_result::proceed;
}

template <typename Entry, typename Data>
constexpr bool ask_entry(const Data &data) {
  using answer =
      std::remove_cv_t<std::remove_reference_t<decltype(Entry::invoke(data))>>;
  if constexpr (std::is_void_v<answer>) {
    Entry::invoke(data);
    return true;
  } else if constexpr (std::is_same_v<answer, bool>) {
    return Entry::invoke(data);
  } else {
    static_assert(std::is_same_v<answer, callout_result>,
                  "a ctll::callout callable must return "
                  "notre::callout_result, bool or void");
    return Entry::invoke(data) == callout_result::proceed;
  }
}

/// Asks the first handler that knows the callout.
template <typename Name, typename Data>
constexpr bool ask_handlers(const Data &) {
  return true;
}
template <typename Name, typename First, typename... Others, typename Data>
constexpr bool ask_handlers(const Data &data) {
  if constexpr (!is_handler_of<First, Name>()) {
    return ask_handlers<Name, Others...>(data);
  } else if constexpr (is_callout_entry<First>) {
    return ask_entry<First>(data);
  } else {
    return ask_map<First>(data);
  }
}

/// Knows what the callouts of the table T have to call.
template <const auto &T, typename... Handlers> struct callout_caller {
  static_assert((is_callout_entry<Handlers> && ...) || sizeof...(Handlers) == 1,
                "notre::with_callouts takes either one handler type (with a "
                "static callouts() map) or a list of ctll::callout entries");
  static constexpr auto callouts = make_list<T, list_callouts>();

  /// Calls what the callout with number i asks for. Gives false when the match
  /// can't go on this way.
  template <typename It, typename End>
  static constexpr bool proceed(int i, const subject<It, End> &text, It here,
                                It start) {
    static_assert(std::is_same_v<It, End>,
                  "callouts need a subject given as a plain range (not a "
                  "zero-terminated pointer, not a utf-8 range)");
    static_assert(is_random_accessible<
                      typename std::iterator_traits<It>::iterator_category> &&
                      !is_reverse_iterator<It>,
                  "callouts need a contiguous, non-reverse subject range");
    using char_type = typename std::iterator_traits<It>::value_type;
    const auto size = static_cast<size_t>(text.end - text.begin);
    callout_data<char_type> data{0,
                                 {},
                                 {size == 0 ? nullptr : &*text.begin, size},
                                 static_cast<size_t>(here - text.begin),
                                 static_cast<size_t>(start - text.begin)};
    return ask(i, data, std::make_integer_sequence<int, callouts.count>());
  }

private:
  template <typename Data, int... Is>
  static constexpr bool ask(int i, Data &data,
                            std::integer_sequence<int, Is...>) {
    return ((callouts.at[Is] != i || ask_one<callouts.at[Is]>(data)) && ...);
  }

  template <int I, typename Data> static constexpr bool ask_one(Data &data) {
    using name = callout_name<T, I>;
    data.number = name::is_number ? static_cast<size_t>(name::me.a) : 0;
    data.name = name::view;
    return ask_handlers<name, Handlers...>(data);
  }
};

/// Finds the first with_callouts among some modifiers.
template <const auto &T, typename Modifier> struct caller_for {
  using type = no_callouts;
};
template <const auto &T, typename... Handlers>
struct caller_for<T, with_callouts<Handlers...>> {
  using type = callout_caller<T, Handlers...>;
};
template <const auto &T, typename First, typename... Others>
struct caller_for<T, ctll::list<First, Others...>>
    : caller_for<T, ctll::list<Others...>> {};
template <const auto &T, typename... Handlers, typename... Others>
struct caller_for<T, ctll::list<with_callouts<Handlers...>, Others...>>
    : caller_for<T, with_callouts<Handlers...>> {};

template <const auto &T, typename Modifier>
using callout_caller_for =
    typename caller_for<T, std::conditional_t<has_part(T.view(), part::callout),
                                              Modifier, void>>::type;

} // namespace detail
} // namespace notre

#endif
