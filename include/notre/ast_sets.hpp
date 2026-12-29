#ifndef NOTRE__AST_SETS__HPP
#define NOTRE__AST_SETS__HPP

#include "ast_rows.hpp"
#include "atoms_unicode.hpp"
#include "builder.hpp"
#include "id.hpp"
#include "sets.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#include <utility>
#endif

// CTRE has a type for every part of a pattern. This makes the types of
// characters, names and sets from a pattern that was read, and the other way
// round. P is always a pattern, and I is the number of a part, item or set.

namespace notre::detail {

/// Says which type stands for a value. A list of these works both ways.
template <auto Value, typename T> struct says {};
template <auto Value, typename T> T find_type(const says<Value, T> &);
template <typename T, auto Value>
constexpr auto find_value(const says<Value, T> &) {
  return Value;
}
template <typename T> constexpr int find_value(...) { return none; }
template <typename List, auto Value>
using type_for = decltype(find_type<Value>(List()));

// Characters, sets and names

/// CTRE keeps a character in the smallest type that can hold it.
template <char32_t C> constexpr auto small_unit() {
  if constexpr (C <=
                static_cast<char32_t>((std::numeric_limits<char>::max)())) {
    return static_cast<char>(C);
  } else {
    return C;
  }
}

/// The type of a text. When Step is -1 it is read from its last character on.
template <const auto &P, int First, int Step, int... Is>
auto text_type(std::integer_sequence<int, Is...>)
    -> string<small_unit<P.units[First + Step * Is]>()...>;
template <const auto &P, int First, int Step>
auto text_type(std::integer_sequence<int>) -> empty;
template <const auto &P, int First, int Step>
auto text_type(std::integer_sequence<int, 0>)
    -> character<small_unit<P.units[First]>()>;

constexpr int length_of(const char32_t *name) {
  int length = 0;
  while (name[length] != U'\0') {
    ++length;
  }
  return length;
}

template <const auto &P, int First, int... Is>
auto name_type(std::integer_sequence<int, Is...>)
    -> id<small_unit<P.units[First + Is]>()...>;
template <const auto &P, int First>
using name_of = decltype(name_type<P, First>(
    std::make_integer_sequence<int, length_of(P.units + First)>()));

/// The types of the classes of characters.
struct class_types : says<char_class::digit, digit_chars>,
                     says<char_class::word, word_chars>,
                     says<char_class::space, space_chars>,
                     says<char_class::horizontal, horizontal_space_chars>,
                     says<char_class::vertical, vertical_space_chars>,
                     says<char_class::alnum, alphanum_chars>,
                     says<char_class::alpha, alpha_chars>,
                     says<char_class::ascii, ascii_chars>,
                     says<char_class::blank, enumeration<' ', '\t'>>,
                     says<char_class::cntrl,
                          set<char_range<'\x00', '\x1F'>, character<'\x7F'>>>,
                     says<char_class::graph, char_range<'\x21', '\x7E'>>,
                     says<char_class::lower, char_range<'a', 'z'>>,
                     says<char_class::print, char_range<'\x20', '\x7E'>>,
                     says<char_class::punct, punct_chars>,
                     says<char_class::upper, char_range<'A', 'Z'>>,
                     says<char_class::xdigit, xdigit_chars> {};

/// Where the value of a property begins, as in \p{sc=Greek}, or its length.
constexpr int find_equal_sign(const char32_t *name) {
  int at = 0;
  while (name[at] != U'\0' && name[at] != U'=') {
    ++at;
  }
  return at;
}

template <const auto &P, int First, int... Is>
constexpr auto binary_property_type(std::integer_sequence<int, Is...>) {
  constexpr char name[sizeof...(Is)]{static_cast<char>(P.units[First + Is])...};
  constexpr auto found =
      uni::detail::binary_prop_from_string(get_string_view(name));
  if constexpr (uni::detail::is_unknown(found)) {
    return ctll::reject{};
  } else {
    return make_binary_property<found>{};
  }
}

template <const auto &P, int First, int... Is, int... Js>
constexpr auto property_type(std::integer_sequence<int, Is...>,
                             std::integer_sequence<int, Js...>) {
  if constexpr (sizeof...(Js) == 0) {
    return binary_property_type<P, First>(std::integer_sequence<int, Is...>());
  } else {
    constexpr int value = First + static_cast<int>(sizeof...(Is)) + 1;
    return property_builder<small_unit<P.units[First + Is]>()...>::template get<
        small_unit<P.units[value + Js]>()...>();
  }
}

/// The type of a property, or reject when there is none with this name.
template <const auto &P, int First> constexpr auto make_property_type() {
  constexpr int length = length_of(P.units + First);
  constexpr int split = find_equal_sign(P.units + First);
  constexpr int rest = split < length ? length - split - 1 : 0;
  return property_type<P, First>(std::make_integer_sequence<int, split>(),
                                 std::make_integer_sequence<int, rest>());
}

/// The type of the class that an item names.
template <const auto &P, int I>
using item_class =
    type_for<class_types, static_cast<char_class>(P.items[I].low)>;

template <const auto &P, int I> constexpr auto item_type() {
  constexpr set_item item = P.items[I];
  if constexpr (item.kind == item_kind::escape) {
    using known = item_class<P, I>;
    return std::conditional_t<item.negative, negative_set<known>, set<known>>{};
  } else if constexpr (item.kind == item_kind::posix) {
    using known = item_class<P, I>;
    return std::conditional_t<item.negative, negate<known>, known>{};
  } else if constexpr (item.kind == item_kind::property) {
    using known = decltype(make_property_type<P, static_cast<int>(item.low)>());
    return std::conditional_t<item.negative, negate<known>, known>{};
  } else if constexpr (item.negative) {
    return negative_set<character<small_unit<item.low>()>>{};
  } else if constexpr (item.low == item.high) {
    return character<small_unit<item.low>()>{};
  } else {
    return char_range<small_unit<item.low>(), small_unit<item.high>()>{};
  }
}

/// Adds an item to a set that doesn't have it yet.
template <typename... Known, typename New>
constexpr auto operator+(set<Known...> known, made_as<New>) {
  if constexpr ((std::is_same_v<Known, New> || ...)) {
    return known;
  } else {
    return set<Known..., New>{};
  }
}

template <typename... Content>
negative_set<Content...> negative_of(set<Content...>);

template <const auto &P, int First, int... Is>
constexpr auto items_type(std::integer_sequence<int, Is...>) {
  return (set<>{} + ... + made_as<decltype(item_type<P, First + Is>())>{});
}

template <const auto &P, int I> constexpr auto set_type() {
  constexpr char_set which = P.sets[I];
  constexpr set_item first = P.items[which.first];
  if constexpr (which.bare && first.kind == item_kind::escape) {
    using known = item_class<P, which.first>;
    return std::conditional_t<which.negative, negative_set<known>,
                              set<known>>{};
  } else if constexpr (which.bare && first.kind == item_kind::property) {
    using known = decltype(item_type<P, which.first>());
    return std::conditional_t<which.negative, negate<known>, known>{};
  } else {
    using known = decltype(items_type<P, which.first>(
        std::make_integer_sequence<int, which.count>()));
    if constexpr (which.negative) {
      return decltype(negative_of(known{})){};
    } else {
      return known{};
    }
  }
}

// The other way: from types to the parts of a pattern

template <auto C> constexpr void add_type(builder &out, character<C>) {
  out.add_text(code_of(C));
}

template <auto... Cs> constexpr void add_type(builder &out, string<Cs...>) {
  constexpr int count = sizeof...(Cs);
  constexpr char32_t text[]{code_of(Cs)..., U'\0'};
  for (int i = 0; i < count; ++i) {
    out.add_text(text[out.backwards ? count - 1 - i : i]);
  }
}

/// Adds a name and gives its first unit.
template <auto... Cs> constexpr int add_name(builder &out, id<Cs...>) {
  const int first = out.count.units;
  (out.add_unit(code_of(Cs)), ...);
  out.add_unit(U'\0');
  return first;
}

/// Asks a type that has match_char whether it has a character.
template <typename T> constexpr bool type_has(char32_t c, bool any_case) {
  flags how;
  how.case_insensitive = any_case;
  return T::match_char(c, how);
}

template <typename T> constexpr void add_items(builder &out, T) {
  static_assert(MatchesCharacter<T>::template value<char32_t>,
                "notre: this type is no part of a pattern");
  out.add_item({item_kind::type, false, 0, 0, type_has<T>});
}
template <auto C> constexpr void add_items(builder &out, character<C>) {
  out.add_item({item_kind::range, false, code_of(C), code_of(C)});
}
template <auto A, auto B>
constexpr void add_items(builder &out, char_range<A, B>) {
  out.add_item({item_kind::range, false, code_of(A), code_of(B)});
}
template <typename... Content>
constexpr void add_items(builder &out, set<Content...>) {
  (add_items(out, Content{}), ...);
}
template <auto... Cs>
constexpr void add_items(builder &out, enumeration<Cs...>) {
  (add_items(out, character<Cs>{}), ...);
}

/// Makes a set of what some types have, and gives its number.
template <typename... Content>
constexpr int make_set(builder &out, bool is_negative, Content... content) {
  const int first = out.count.items;
  (add_items(out, content), ...);
  return out.add_set(first, is_negative, false);
}

template <typename... Content>
constexpr void add_type(builder &out, negative_set<Content...>) {
  out.add(part::one_of, make_set(out, true, Content{}...));
}
template <typename... Content>
constexpr void add_type(builder &out, negate<Content...>) {
  out.add(part::one_of, make_set(out, true, Content{}...));
}

} // namespace notre::detail

#endif
