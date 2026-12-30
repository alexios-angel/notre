#ifndef NOTRE_AST_HPP
#define NOTRE_AST_HPP

#include "ast_sets.hpp"
#include "pcre.hpp"
#include "reader.hpp"

// Makes CTRE's types for a pattern that was read, and reads patterns that are
// written as types. P is always a pattern, and I is the number of a part.
//
// CTRE goes through a look at what comes before from its end to its begin, so
// the types of what is inside are in reverse. Back says that this is so.

namespace notre::detail {

/// The types of parts about which there is nothing more to say.
struct plain_types : says<part::dot, any>,
                     says<part::cluster, grapheme_cluster>,
                     says<part::subject_begin, assert_subject_begin>,
                     says<part::subject_end, assert_subject_end>,
                     says<part::search_begin, assert_search_begin>,
                     says<part::last_line_end, assert_subject_end_line>,
                     says<part::line_begin, assert_line_begin>,
                     says<part::line_end, assert_line_end>,
                     says<part::reset, match_point_reset> {};

/// The type of the part with number I.
template <const auto &P, int I, bool Back, part Kind = P.nodes[I].kind>
struct made : made_as<type_for<plain_types, Kind>> {};
template <const auto &P, int I, bool Back>
using made_type = typename made<P, I, Back>::type;

/// What a part has inside, as types.
template <const auto &P, int I, bool Back> struct inside {
  static constexpr int count = count_inside(P.nodes, I);
  static constexpr part_numbers<count> in_row =
      list_inside<count>(P.nodes, I, Back);
  static constexpr part_numbers<count> in_order =
      list_inside<count>(P.nodes, I, false);
  using indices = std::make_integer_sequence<int, count>;

  template <int... Is>
  static constexpr auto as_row(std::integer_sequence<int, Is...>) {
    return (made<P, in_row.at[Is], Back>{} + ... + made_as<empty>{});
  }
  template <int... Is>
  static constexpr auto as_branches(std::integer_sequence<int, Is...>) {
    return select<made_type<P, in_order.at[Is], Back>...>{};
  }

  using row = typename decltype(as_row(indices()))::type;
  using branches = decltype(as_branches(indices()));
};
template <const auto &P, int I, bool Back>
using row_inside = typename inside<P, I, Back>::row;

// Each kind of part

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::text>
    : made_as<
          decltype(make_text<P, P.nodes[I].a + (Back ? P.nodes[I].b - 1 : 0),
                             (Back ? -1 : 1)>(
              std::make_integer_sequence<int, P.nodes[I].b>()))> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::one_of>
    : made_as<decltype(set_type<P, P.nodes[I].a>())> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::either>
    : made_as<typename inside<P, I, Back>::branches> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::branch> : made_as<row_inside<P, I, Back>> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::define>
    : made_as<define_group<row_inside<P, I, Back>>> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::back> : made_as<empty> {};
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::word_edge>
    : made_as<
          std::conditional_t<P.nodes[I].traits == negative,
                             not_boundary<word_chars>, boundary<word_chars>>> {
};

/// CTRE says of a loop itself that it gives nothing back.
template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::atomic>
    : made_as<std::conditional_t<
          P.nodes[I].traits == possessive, row_inside<P, I, Back>,
          decltype(spread<atomic_group>(row_inside<P, I, Back>()))>> {};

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

template <const auto &P, int I, bool Back> constexpr auto make_loop() {
  constexpr node me = P.nodes[I];
  constexpr auto low = static_cast<size_t>(me.a);
  constexpr auto high = static_cast<size_t>(me.b == none ? 0 : me.b);
  using whole = row_inside<P, I, Back>;
  constexpr bool is_optional = me.a == 0 && me.b == 1;
  using content =
      std::conditional_t<is_optional, decltype(without_optional(whole())),
                         whole>;
  if constexpr ((me.traits & lazy) != 0 ||
                (is_optional && decltype(is_lazy_optional(whole()))::value)) {
    return decltype(loop_type<lazy_repeat, low, high>(content())){};
  } else if constexpr ((me.traits & possessive) != 0) {
    return decltype(loop_type<possessive_repeat, low, high>(content())){};
  } else {
    return decltype(loop_type<repeat, low, high>(content())){};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::loop>
    : made_as<decltype(make_loop<P, I, Back>())> {};

// Groups and what names them

/// The name of the group with number I in the list of parts.
template <const auto &P, int I> using group_name = name_of<P, P.nodes[I].b>;

template <size_t Number, typename... Content>
capture<Number, Content...> group_type(sequence<Content...>);
template <size_t Number, typename One> capture<Number, One> group_type(One);
template <size_t Number, typename Name, typename... Content>
capture_with_name<Number, Name, Content...>
    named_group_type(sequence<Content...>);
template <size_t Number, typename Name, typename One>
capture_with_name<Number, Name, One> named_group_type(One);

template <const auto &P, int I, bool Back> constexpr auto make_group() {
  constexpr node me = P.nodes[I];
  constexpr auto number = static_cast<size_t>(me.a);
  using content = row_inside<P, I, Back>;
  if constexpr (me.b == none) {
    return decltype(group_type<number>(content())){};
  } else {
    return decltype(named_group_type<number, group_name<P, I>>(content())){};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::group>
    : made_as<decltype(make_group<P, I, Back>())> {};

template <const auto &P, int I> constexpr auto make_again() {
  constexpr node me = P.nodes[I];
  if constexpr ((me.traits & by_name) != 0) {
    return back_reference_with_name<group_name<P, me.b>>{};
  } else {
    return back_reference<static_cast<size_t>(me.a)>{};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::again> : made_as<decltype(make_again<P, I>())> {};

template <const auto &P, int I> constexpr auto make_call() {
  constexpr node me = P.nodes[I];
  if constexpr ((me.traits & by_name) != 0) {
    return subroutine_call_with_name<group_name<P, me.b>>{};
  } else {
    return subroutine_call<static_cast<size_t>(me.a)>{};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::call> : made_as<decltype(make_call<P, I>())> {};

template <const auto &P, int I> constexpr auto make_callout() {
  constexpr node me = P.nodes[I];
  if constexpr (me.b == none) {
    return callout_numbered<static_cast<size_t>(me.a)>{};
  } else {
    return callout_named<name_of<P, me.b>>{};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::callout>
    : made_as<decltype(make_callout<P, I>())> {};

// Looks and conditions

template <const auto &P, int I, int Traits> constexpr auto make_look() {
  using content = row_inside<P, I, (Traits & behind) != 0>;
  if constexpr (Traits == behind) {
    return decltype(spread<lookbehind_positive>(content())){};
  } else if constexpr (Traits == (behind | negative)) {
    return decltype(spread<lookbehind_negative>(content())){};
  } else if constexpr (Traits == negative) {
    return decltype(spread<lookahead_negative>(content())){};
  } else {
    return decltype(spread<lookahead_positive>(content())){};
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::look>
    : made_as<decltype(make_look<P, I, P.nodes[I].traits>())> {};

/// The type of a branch, or empty when it isn't there.
template <const auto &P, int I, bool Back> constexpr auto branch_type() {
  if constexpr (I < 0) {
    return empty{};
  } else {
    return made_type<P, I, Back>{};
  }
}

/// CTRE writes a look that decides as two branches: one begins with the look,
/// the other one with its opposite.
template <const auto &P, int Look, bool Back>
constexpr auto make_deciding_look() {
  constexpr int first = P.nodes[Look].next;
  constexpr int second = P.nodes[first].next;
  constexpr int traits = P.nodes[Look].traits;
  using here = decltype(make_look<P, Look, traits>());
  using other = decltype(make_look<P, Look, traits ^ negative>());
  using yes = made_type<P, first, Back>;
  if constexpr (second < 0) {
    return select<sequence<here, yes>, other>{};
  } else {
    return select<sequence<here, yes>,
                  sequence<other, made_type<P, second, Back>>>{};
  }
}

template <const auto &P, int I, bool Back> constexpr auto make_test() {
  constexpr node me = P.nodes[I];
  if constexpr (me.a == none) {
    return make_deciding_look<P, me.first, Back>();
  } else {
    using yes = made_type<P, me.first, Back>;
    using no = decltype(branch_type<P, P.nodes[me.first].next, Back>());
    if constexpr ((me.traits & in_call) != 0) {
      return condition_call<static_cast<size_t>(me.a), yes, no>{};
    } else if constexpr ((me.traits & by_name) != 0) {
      return condition_capture_with_name<group_name<P, me.b>, yes, no>{};
    } else {
      return condition_capture<static_cast<size_t>(me.a), yes, no>{};
    }
  }
}

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::test>
    : made_as<decltype(make_test<P, I, Back>())> {};

// Modes

/// The types of options, by their letters.
struct mode_types : says<+'i', pcre::mode_case_insensitive>,
                    says<-'i', pcre::mode_case_sensitive>,
                    says<+'s', pcre::mode_singleline>,
                    says<-'s', pcre::mode_not_singleline>,
                    says<+'m', pcre::mode_multiline>,
                    says<-'m', pcre::mode_not_multiline> {};

template <const auto &P, int I, bool Back>
struct made<P, I, Back, part::mode>
    : made_as<mode_switch<type_for<mode_types, P.nodes[I].a>>> {};

/// CTRE's type for a whole pattern.
template <const auto &P> using ast = row_inside<P, P.count.nodes - 1, false>;

// The other way: from types to the parts of a pattern

/// Stands for a pattern that was read.
template <const auto &P> struct NOTRE_PER_PROCESSOR parsed {};
template <typename T> constexpr void add_one(builder &out) {
  add_type(out, T{});
}

/// Adds parts in a row, from the left to the right.
template <typename... Content> constexpr void add_row(builder &out) {
  constexpr int count = sizeof...(Content);
  constexpr void (*all[])(builder &){add_one<Content>..., nullptr};
  for (int i = 0; i < count; ++i) {
    all[out.backwards ? count - 1 - i : i](out);
  }
}

/// Adds the branches of a group that has begun, and ends it.
template <typename First, typename... Others>
constexpr void add_branches(builder &out, First first, Others... others) {
  add_type(out, first);
  ((out.next_branch(), add_type(out, others)), ...);
  out.end();
}

constexpr void add_type(builder &, empty) {}
template <const auto &P> constexpr void add_type(builder &out, parsed<P>) {
  const bool before = out.fills;
  out.fills = false;
  add_type(out, ast<P>());
  out.fills = before;
}
/// A set without characters never matches.
constexpr void add_type(builder &out, reject) {
  out.add(part::one_of, out.add_set(out.count.items, false, false));
}
template <typename... Content>
constexpr void add_type(builder &out, sequence<Content...>) {
  add_row<Content...>(out);
}
constexpr void add_type(builder &out, select<>) { add_type(out, reject()); }
template <typename First, typename... Others>
constexpr void add_type(builder &out, select<First, Others...>) {
  out.begin(part::branch);
  add_branches(out, First(), Others()...);
}

template <typename... Content>
constexpr void add_group(builder &out, part kind, int a = none, int b = none,
                         int traits = 0) {
  out.begin(kind, a, b, traits);
  add_row<Content...>(out);
  out.end();
}

template <typename... Content>
constexpr void add_loop(builder &out, size_t low, size_t high, int traits) {
  if (high != 0 && low > high) {
    add_type(out, reject());
    return;
  }
  add_group<Content...>(out, part::branch);
  out.repeat(static_cast<int>(low), high == 0 ? none : static_cast<int>(high),
             traits);
}
template <size_t Low, size_t High, typename... Content>
constexpr void add_type(builder &out, repeat<Low, High, Content...>) {
  add_loop<Content...>(out, Low, High, 0);
}
template <size_t Low, size_t High, typename... Content>
constexpr void add_type(builder &out, lazy_repeat<Low, High, Content...>) {
  add_loop<Content...>(out, Low, High, lazy);
}
template <size_t Low, size_t High, typename... Content>
constexpr void add_type(builder &out,
                        possessive_repeat<Low, High, Content...>) {
  add_loop<Content...>(out, Low, High, possessive);
}

template <size_t Number, typename... Content>
constexpr void add_type(builder &out, capture<Number, Content...>) {
  add_group<Content...>(out, part::group, static_cast<int>(Number));
}
template <size_t Number, typename Name, typename... Content>
constexpr void add_type(builder &out,
                        capture_with_name<Number, Name, Content...>) {
  add_group<Content...>(out, part::group, static_cast<int>(Number),
                        add_name(out, Name()));
}
template <typename... Content>
constexpr void add_type(builder &out, atomic_group<Content...>) {
  add_group<Content...>(out, part::atomic);
}
template <typename... Content>
constexpr void add_type(builder &out, define_group<Content...>) {
  add_group<Content...>(out, part::define);
}

template <size_t Number>
constexpr void add_type(builder &out, back_reference<Number>) {
  out.refer(part::again, static_cast<int>(Number), none, 0);
}
template <typename Name>
constexpr void add_type(builder &out, back_reference_with_name<Name>) {
  out.refer(part::again, none, add_name(out, Name()), 0);
}
template <size_t Number>
constexpr void add_type(builder &out, subroutine_call<Number>) {
  out.refer(part::call, static_cast<int>(Number), none, 0);
}
template <typename Name>
constexpr void add_type(builder &out, subroutine_call_with_name<Name>) {
  out.refer(part::call, none, add_name(out, Name()), 0);
}
template <size_t Number>
constexpr void add_type(builder &out, callout_numbered<Number>) {
  out.add(part::callout, static_cast<int>(Number));
}
template <auto... Cs>
constexpr void add_type(builder &out, callout_named<id<Cs...>>) {
  out.add(part::callout, sizeof...(Cs), add_name(out, id<Cs...>()));
}

template <size_t Number, typename Yes, typename No>
constexpr void add_type(builder &out, condition_capture<Number, Yes, No>) {
  out.begin(part::test, static_cast<int>(Number));
  add_branches(out, Yes(), No());
}
template <size_t Number, typename Yes, typename No>
constexpr void add_type(builder &out, condition_call<Number, Yes, No>) {
  out.begin(part::test, static_cast<int>(Number), none, in_call);
  add_branches(out, Yes(), No());
}
template <typename Name, typename Yes, typename No>
constexpr void add_type(builder &out,
                        condition_capture_with_name<Name, Yes, No>) {
  out.begin(part::test, none, add_name(out, Name()));
  add_branches(out, Yes(), No());
}

/// What a look goes through backwards is in reverse, but not the looks in it.
/// Each of its branches goes back as far as that branch is long.
template <typename... Content>
constexpr void add_branches_of(builder &out, sequence<Content...>) {
  add_row<Content...>(out);
  out.end();
}
template <typename First, typename... Others>
constexpr void add_branches_of(builder &out,
                               sequence<select<First, Others...>>) {
  add_branches(out, First(), Others()...);
}
template <typename... Content>
constexpr void add_look(builder &out, int traits) {
  const bool before = out.backwards;
  out.backwards = (traits & behind) != 0;
  out.begin(part::look, none, none, traits);
  add_branches_of(out, sequence<Content...>());
  out.backwards = before;
}
template <typename... Content>
constexpr void add_type(builder &out, lookahead_positive<Content...>) {
  add_look<Content...>(out, 0);
}
template <typename... Content>
constexpr void add_type(builder &out, lookahead_negative<Content...>) {
  add_look<Content...>(out, negative);
}
template <typename... Content>
constexpr void add_type(builder &out, lookbehind_positive<Content...>) {
  add_look<Content...>(out, behind);
}
template <typename... Content>
constexpr void add_type(builder &out, lookbehind_negative<Content...>) {
  add_look<Content...>(out, behind | negative);
}

template <typename... Content>
constexpr void add_type(builder &out, boundary<Content...>) {
  out.add(part::word_edge, make_set(out, false, Content()...));
}
template <typename... Content>
constexpr void add_type(builder &out, not_boundary<Content...>) {
  out.add(part::word_edge, make_set(out, false, Content()...), none, negative);
}
template <typename Mode>
constexpr void add_type(builder &out, mode_switch<Mode>) {
  constexpr int letter = find_value<Mode>(mode_types());
  constexpr bool on = letter > 0;
  out.switch_mode(static_cast<char32_t>(on ? letter : -letter), on);
}

/// What is left are the plain types, and those that match one character.
template <typename T> constexpr void add_type(builder &out, T) {
  using value = decltype(find_value<T>(plain_types()));
  if constexpr (std::is_same_v<value, part>) {
    out.add(find_value<T>(plain_types()));
  } else {
    out.add(part::one_of, make_set(out, false, T()));
  }
}

} // namespace notre::detail

#endif
