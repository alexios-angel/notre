#ifndef NOTRE__AST__HPP
#define NOTRE__AST__HPP

#include "atoms.hpp"
#include "atoms_unicode.hpp"
#include "id.hpp"
#include "pattern.hpp"
#include "rotate.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#include <utility>
#endif

// Makes the types that CTRE has for the parts of a pattern. P is always a
// pattern that was read, and I is the number of a part.

namespace notre::detail {

template <typename T> struct made_as {
  using type = T;
};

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

template <const auto &P, int First, int... Is>
auto text_type(std::integer_sequence<int, Is...>)
    -> string<small_unit<P.units[First + Is]>()...>;
template <const auto &P, int First>
auto text_type(std::integer_sequence<int>) -> empty;
template <const auto &P, int First>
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

template <char_class> struct class_type;
template <> struct class_type<char_class::digit> : made_as<digit_chars> {};
template <> struct class_type<char_class::word> : made_as<word_chars> {};
template <> struct class_type<char_class::space> : made_as<space_chars> {};
template <>
struct class_type<char_class::horizontal> : made_as<horizontal_space_chars> {};
template <>
struct class_type<char_class::vertical> : made_as<vertical_space_chars> {};
template <> struct class_type<char_class::alnum> : made_as<alphanum_chars> {};
template <> struct class_type<char_class::alpha> : made_as<alpha_chars> {};
template <> struct class_type<char_class::ascii> : made_as<ascii_chars> {};
template <>
struct class_type<char_class::blank> : made_as<enumeration<' ', '\t'>> {};
template <>
struct class_type<char_class::cntrl>
    : made_as<set<char_range<'\x00', '\x1F'>, character<'\x7F'>>> {};
template <>
struct class_type<char_class::graph> : made_as<char_range<'\x21', '\x7E'>> {};
template <>
struct class_type<char_class::lower> : made_as<char_range<'a', 'z'>> {};
template <>
struct class_type<char_class::print> : made_as<char_range<'\x20', '\x7E'>> {};
template <> struct class_type<char_class::punct> : made_as<punct_chars> {};
template <>
struct class_type<char_class::upper> : made_as<char_range<'A', 'Z'>> {};
template <> struct class_type<char_class::xdigit> : made_as<xdigit_chars> {};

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
    typename class_type<static_cast<char_class>(P.items[I].low)>::type;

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

// Rows of parts

/// CTRE makes one part of two texts, and of two equal loops.
void fuse(...);
template <auto A, auto B> string<A, B> fuse(character<A>, character<B>);
template <auto A, auto... B> string<A, B...> fuse(character<A>, string<B...>);
template <auto... A, auto B> string<A..., B> fuse(string<A...>, character<B>);
template <auto... A, auto... B>
string<A..., B...> fuse(string<A...>, string<B...>);

constexpr size_t add_limits(size_t one, size_t other) {
  return one == 0 || other == 0 ? 0 : one + other;
}

template <size_t A, size_t B, size_t C, size_t D, typename... Content>
repeat<A + C, add_limits(B, D), Content...> fuse(repeat<A, B, Content...>,
                                                 repeat<C, D, Content...>);
template <size_t A, size_t B, size_t C, size_t D, typename... Content>
lazy_repeat<A + C, add_limits(B, D), Content...>
    fuse(lazy_repeat<A, B, Content...>, lazy_repeat<C, D, Content...>);
/// The first loop gives nothing back, so the second one gets what is left.
template <size_t A, size_t B, size_t C, size_t D, typename... Content>
std::conditional_t<
    B == 0 && (C > 0), sequence<reject, Content...>,
    possessive_repeat<(C > 0 ? B + C : A), add_limits(B, D), Content...>>
    fuse(possessive_repeat<A, B, Content...>,
         possessive_repeat<C, D, Content...>);

template <typename First, typename Second>
constexpr auto put_before(First, Second) {
  using both = decltype(fuse(First{}, Second{}));
  if constexpr (std::is_void_v<both>) {
    return sequence<First, Second>{};
  } else {
    return both{};
  }
}

template <typename First, typename Second, typename... Rest>
constexpr auto put_before(First, sequence<Second, Rest...>) {
  using both = decltype(fuse(First{}, Second{}));
  if constexpr (std::is_void_v<both>) {
    return sequence<First, Second, Rest...>{};
  } else {
    return sequence<both, Rest...>{};
  }
}

/// Puts a part before the rest of its row.
template <typename First, typename Rest>
constexpr auto operator+(made_as<First>, made_as<Rest>) {
  if constexpr (std::is_same_v<Rest, empty>) {
    return made_as<First>{};
  } else if constexpr (std::is_same_v<First, empty>) {
    return made_as<Rest>{};
  } else {
    return made_as<decltype(put_before(First{}, Rest{}))>{};
  }
}

template <int Count> struct part_numbers {
  int at[Count + 1];
};

constexpr int count_inside(const node *nodes, int around) {
  int count = 0;
  for (int i = nodes[around].first; i >= 0; i = nodes[i].next) {
    ++count;
  }
  return count;
}

template <int Count>
constexpr part_numbers<Count> list_inside(const node *nodes, int around) {
  part_numbers<Count> found{};
  int count = 0;
  for (int i = nodes[around].first; i >= 0; i = nodes[i].next) {
    found.at[count++] = i;
  }
  return found;
}

template <const auto &P, int I, part Kind = P.nodes[I].kind> struct made;
template <const auto &P, int I> using made_type = typename made<P, I>::type;

/// What a part has inside, as types.
template <const auto &P, int I> struct inside {
  static constexpr int count = count_inside(P.nodes, I);
  static constexpr part_numbers<count> parts = list_inside<count>(P.nodes, I);
  using indices = std::make_integer_sequence<int, count>;

  template <int... Is>
  static auto as_row(std::integer_sequence<int, Is...>)
      -> decltype((made<P, parts.at[Is]>{} + ... + made_as<empty>{}));
  template <int... Is>
  static auto as_branches(std::integer_sequence<int, Is...>)
      -> select<made_type<P, parts.at[Is]>...>;

  using row = typename decltype(as_row(indices()))::type;
  using branches = decltype(as_branches(indices()));
};
template <const auto &P, int I> using row_inside = typename inside<P, I>::row;

/// Gives the parts of a row to a template.
template <template <typename...> class Of, typename... Content>
Of<Content...> spread(sequence<Content...>);
template <template <typename...> class Of, typename One> Of<One> spread(One);

// Each kind of part

template <const auto &P, int I>
struct made<P, I, part::text>
    : made_as<decltype(text_type<P, P.nodes[I].a>(
          std::make_integer_sequence<int, P.nodes[I].b>()))> {};
template <const auto &P, int I> struct made<P, I, part::dot> : made_as<any> {};
template <const auto &P, int I>
struct made<P, I, part::one_of>
    : made_as<decltype(set_type<P, P.nodes[I].a>())> {};
template <const auto &P, int I>
struct made<P, I, part::either> : made_as<typename inside<P, I>::branches> {};
template <const auto &P, int I>
struct made<P, I, part::branch> : made_as<row_inside<P, I>> {};
template <const auto &P, int I>
struct made<P, I, part::atomic>
    : made_as<decltype(spread<atomic_group>(row_inside<P, I>()))> {};
template <const auto &P, int I>
struct made<P, I, part::define> : made_as<define_group<row_inside<P, I>>> {};
template <const auto &P, int I>
struct made<P, I, part::subject_begin> : made_as<assert_subject_begin> {};
template <const auto &P, int I>
struct made<P, I, part::subject_end> : made_as<assert_subject_end> {};
template <const auto &P, int I>
struct made<P, I, part::last_line_end> : made_as<assert_subject_end_line> {};
template <const auto &P, int I>
struct made<P, I, part::line_begin> : made_as<assert_line_begin> {};
template <const auto &P, int I>
struct made<P, I, part::line_end> : made_as<assert_line_end> {};
template <const auto &P, int I>
struct made<P, I, part::reset> : made_as<match_point_reset> {};
template <const auto &P, int I>
struct made<P, I, part::back> : made_as<empty> {};
template <const auto &P, int I>
struct made<P, I, part::word_edge>
    : made_as<
          std::conditional_t<P.nodes[I].traits == negative,
                             not_boundary<word_chars>, boundary<word_chars>>> {
};

// Loops

template <template <size_t, size_t, typename...> class Of, size_t Low,
          size_t High, typename... Content>
Of<Low, High, Content...> loop_type(sequence<Content...>);
template <template <size_t, size_t, typename...> class Of, size_t Low,
          size_t High, typename One>
Of<Low, High, One> loop_type(One);

/// What an optional part has inside. CTRE makes one of (?:x?)?.
template <typename T> T without_optional(T);
template <typename T> T without_optional(optional<T>);
template <typename T> T without_optional(lazy_optional<T>);

template <typename T> std::false_type is_lazy_optional(T);
template <typename T> std::true_type is_lazy_optional(lazy_optional<T>);

template <const auto &P, int I> constexpr auto make_loop() {
  constexpr node me = P.nodes[I];
  constexpr auto low = static_cast<size_t>(me.a);
  constexpr auto high = static_cast<size_t>(me.b == none ? 0 : me.b);
  using whole = row_inside<P, I>;
  constexpr bool is_optional = me.a == 0 && me.b == 1;
  using content =
      std::conditional_t<is_optional, decltype(without_optional(whole())),
                         whole>;
  if constexpr (me.traits == lazy ||
                (is_optional && decltype(is_lazy_optional(whole()))::value)) {
    return decltype(loop_type<lazy_repeat, low, high>(content())){};
  } else if constexpr (me.traits == possessive) {
    return decltype(loop_type<possessive_repeat, low, high>(content())){};
  } else {
    return decltype(loop_type<repeat, low, high>(content())){};
  }
}

template <const auto &P, int I>
struct made<P, I, part::loop> : made_as<decltype(make_loop<P, I>())> {};

// Groups and what names them

template <size_t Number, typename... Content>
capture<Number, Content...> group_type(sequence<Content...>);
template <size_t Number, typename One> capture<Number, One> group_type(One);
template <size_t Number, typename Name, typename... Content>
capture_with_name<Number, Name, Content...>
    named_group_type(sequence<Content...>);
template <size_t Number, typename Name, typename One>
capture_with_name<Number, Name, One> named_group_type(One);

template <const auto &P, int I> constexpr auto make_group() {
  constexpr node me = P.nodes[I];
  constexpr auto number = static_cast<size_t>(me.a);
  using content = row_inside<P, I>;
  if constexpr (me.b == none) {
    return decltype(group_type<number>(content())){};
  } else {
    return decltype(named_group_type<number, name_of<P, me.b>>(content())){};
  }
}

template <const auto &P, int I>
struct made<P, I, part::group> : made_as<decltype(make_group<P, I>())> {};

template <const auto &P, int I> constexpr auto make_again() {
  constexpr node me = P.nodes[I];
  if constexpr (me.b == none) {
    return back_reference<static_cast<size_t>(me.a)>{};
  } else {
    return back_reference_with_name<name_of<P, me.b>>{};
  }
}

template <const auto &P, int I>
struct made<P, I, part::again> : made_as<decltype(make_again<P, I>())> {};

template <const auto &P, int I> constexpr auto make_call() {
  constexpr node me = P.nodes[I];
  if constexpr (me.b == none) {
    return subroutine_call<static_cast<size_t>(me.a)>{};
  } else {
    return subroutine_call_with_name<name_of<P, me.b>>{};
  }
}

template <const auto &P, int I>
struct made<P, I, part::call> : made_as<decltype(make_call<P, I>())> {};

template <const auto &P, int I> constexpr auto make_callout() {
  constexpr node me = P.nodes[I];
  if constexpr (me.b == none) {
    return callout_numbered<static_cast<size_t>(me.a)>{};
  } else {
    return callout_named<name_of<P, me.b>>{};
  }
}

template <const auto &P, int I>
struct made<P, I, part::callout> : made_as<decltype(make_callout<P, I>())> {};

// Looks and conditions

/// CTRE keeps what a look goes through backwards in reverse.
template <typename... Content>
auto reversed(sequence<Content...>)
    -> decltype(convert_to_basic_list<sequence>(ctll::rotate(
        ctll::list<decltype(rotate_for_lookbehind::rotate(Content{}))...>{})));
template <typename One>
auto reversed(One) -> decltype(rotate_for_lookbehind::rotate(One{}));

template <int Traits, typename Content> constexpr auto make_look() {
  if constexpr (Traits == behind) {
    using back_to_front = decltype(reversed(Content()));
    return decltype(spread<lookbehind_positive>(back_to_front())){};
  } else if constexpr (Traits == (behind | negative)) {
    using back_to_front = decltype(reversed(Content()));
    return decltype(spread<lookbehind_negative>(back_to_front())){};
  } else if constexpr (Traits == negative) {
    return decltype(spread<lookahead_negative>(Content())){};
  } else {
    return decltype(spread<lookahead_positive>(Content())){};
  }
}

template <const auto &P, int I>
struct made<P, I, part::look>
    : made_as<decltype(make_look<P.nodes[I].traits, row_inside<P, I>>())> {};

/// The type of a branch, or empty when it isn't there.
template <const auto &P, int I> constexpr auto branch_type() {
  if constexpr (I < 0) {
    return empty{};
  } else {
    return made_type<P, I>{};
  }
}

/// CTRE writes a look that decides as two branches: one begins with the look,
/// the other one with its opposite.
template <const auto &P, int I> constexpr auto make_test() {
  constexpr node me = P.nodes[I];
  constexpr node decides = P.nodes[me.first];
  constexpr bool looks = decides.kind == part::look;
  constexpr int first = looks ? decides.next : me.first;
  using yes = made_type<P, first>;
  using no = decltype(branch_type<P, P.nodes[first].next>());
  if constexpr (looks) {
    using content = row_inside<P, me.first>;
    using here = decltype(make_look<decides.traits, content>());
    using other = decltype(make_look<decides.traits ^ negative, content>());
    if constexpr (P.nodes[first].next < 0) {
      return select<sequence<here, yes>, other>{};
    } else {
      return select<sequence<here, yes>, sequence<other, no>>{};
    }
  } else if constexpr (me.b == none) {
    return condition_capture<static_cast<size_t>(me.a), yes, no>{};
  } else {
    return condition_capture_with_name<name_of<P, me.b>, yes, no>{};
  }
}

template <const auto &P, int I>
struct made<P, I, part::test> : made_as<decltype(make_test<P, I>())> {};

// Modes

template <char32_t Letter> struct mode_type;
template <> struct mode_type<U'i'> : made_as<pcre::mode_case_insensitive> {};
template <> struct mode_type<U'c'> : made_as<pcre::mode_case_sensitive> {};
template <> struct mode_type<U's'> : made_as<pcre::mode_singleline> {};
template <> struct mode_type<U'm'> : made_as<pcre::mode_multiline> {};

template <const auto &P, int I>
struct made<P, I, part::mode>
    : made_as<mode_switch<
          typename mode_type<static_cast<char32_t>(P.nodes[I].a)>::type>> {};

/// CTRE's type for a whole pattern.
template <const auto &P> using ast = row_inside<P, P.groups[0]>;

} // namespace notre::detail

#endif
