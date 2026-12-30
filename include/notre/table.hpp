#ifndef NOTRE_TABLE_HPP
#define NOTRE_TABLE_HPP

#include "ast.hpp"

// The tables that patterns are matched with. Each is as large as it has to be,
// because it becomes a part of the program.

namespace notre::detail {

template <int Nodes, int Units, int Items, int Sets> struct table {
  node nodes[Nodes];
  char32_t units[Units + 1]; // because no array may be empty
  set_item items[Items + 1];
  char_set sets[Sets + 1];
  part_counts count;
  cluster_rule *joins;

  constexpr program view() const {
    return {nodes, units, items, sets, count, joins};
  }
};

template <typename T> constexpr void copy(const T *from, T *to, int count) {
  for (int i = 0; i < count; ++i) {
    to[i] = from[i];
  }
}

/// Finds the function that knows the characters of item I, if it needs one.
template <const auto &P, int I> constexpr auto find_has() {
  constexpr set_item item = P.items[I];
  if constexpr (item.kind == item_kind::property) {
    using known = decltype(make_property_type<P, static_cast<int>(item.low)>());
    return type_has<known>;
  } else {
    return item.has;
  }
}

template <const auto &P, int... Is>
constexpr void set_has(set_item *items, std::integer_sequence<int, Is...>) {
  ((items[Is].has = find_has<P, Is>()), ...);
}

/// Finds the function that knows the clusters, if the pattern needs it.
template <const auto &P> constexpr cluster_rule *find_joins() {
  if constexpr (P.count.has(part::cluster)) {
    if constexpr (has_tables<P>()) {
      return uni::detail::joins;
    }
  }
  return nullptr;
}

template <typename From, typename To>
constexpr void copy_parts(const From &from, To &to) {
  to.count = from.count;
  copy(from.nodes, to.nodes, from.count.nodes);
  copy(from.units, to.units, from.count.units);
  copy(from.items, to.items, from.count.items);
  copy(from.sets, to.sets, from.count.sets);
}

template <const auto &P> constexpr auto cut_to_size() {
  constexpr part_counts count = P.count;
  table<count.nodes, count.units, count.items, count.sets> result{};
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 10
  // Each time that GCC 9 reads a part of a constant it copies all of it. With
  // a variable it doesn't.
  const auto all = P;
  copy_parts(all, result);
#else
  copy_parts(P, result);
#endif
  result.joins = find_joins<P>();
  if constexpr (count.properties > 0) {
    set_has<P>(result.items, std::make_integer_sequence<int, count.items>());
  }
  return result;
}

// Patterns that are written as types

/// No part of a type needs more parts, characters or items than this.
template <typename T> struct room_for {
  static constexpr int value = 4;
};
template <template <typename...> class Of, typename... Ts>
struct room_for<Of<Ts...>> {
  static constexpr int value = (4 + ... + room_for<Ts>::value);
};
template <auto... Cs> struct room_for<string<Cs...>> {
  static constexpr int value = 4 + static_cast<int>(sizeof...(Cs));
};
template <auto... Cs> struct room_for<id<Cs...>> : room_for<string<Cs...>> {};
template <auto... Cs>
struct room_for<enumeration<Cs...>> : room_for<string<Cs...>> {};
template <template <size_t, typename...> class Of, size_t N, typename... Ts>
struct room_for<Of<N, Ts...>> {
  static constexpr int value =
      ((4 + static_cast<int>(N)) + ... + room_for<Ts>::value);
};
template <template <size_t, size_t, typename...> class Of, size_t A, size_t B,
          typename... Ts>
struct room_for<Of<A, B, Ts...>> {
  static constexpr int value = (4 + ... + room_for<Ts>::value);
};

template <const auto &P> struct room_for<parsed<P>> : room_for<ast<P>> {};

/// Reads a pattern that is written as a type. CTRE's rule for its loops is
/// that no round may be empty.
template <typename RE> constexpr auto read_type() {
  workshop<room_for<RE>::value> here{};
  builder out = here.begin(true);
  out.begin(part::group, 0);
  add_type(out, RE());
  out.end();
  here.result.problem = out.resolve();
  here.end(out);
  return here.result;
}

/// The table of a pattern that is written as a type.
template <typename RE> struct pattern_of {
  static constexpr auto read = read_type<RE>();
  static_assert(read.problem == none,
                "notre: a part of this type names a group that isn't there");
  static constexpr auto table = cut_to_size<read>();
};

/// The table of a pattern that was read.
template <const auto &P> struct pattern_of<parsed<P>> {
  static constexpr auto table = cut_to_size<P>();
};

// Lists of parts

/// The part that comes behind a part, or behind one that it ends.
constexpr int find_next(const node *nodes, int i) {
  while (nodes[i].next < 0 && nodes[i].next != marked(i)) {
    i = marked(nodes[i].next);
  }
  return nodes[i].next;
}

/// Lists all groups in the order in which they begin. In (?|...) some have the
/// same number, and then only the first one counts.
constexpr int list_groups(const program &code, int *found) {
  const node *nodes = code.nodes;
  int count = 0;
  int i = nodes[code.count.nodes - 1].first;
  while (i >= 0) {
    bool is_new = nodes[i].kind == part::group;
    for (int k = 0; k < count && is_new; ++k) {
      is_new = nodes[found[k]].a != nodes[i].a;
    }
    if (is_new) {
      found[count++] = i;
    }
    i = nodes[i].first >= 0 ? nodes[i].first : find_next(nodes, i);
  }
  return count;
}

constexpr int list_callouts(const program &code, int *found) {
  int count = 0;
  for (int i = 0; i < code.count.nodes; ++i) {
    if (code.nodes[i].kind == part::callout) {
      found[count++] = i;
    }
  }
  return count;
}

/// The numbers of some parts.
template <int Room> struct part_list {
  int count;
  int at[Room];
};

/// Has a function list parts of the table T.
template <const auto &T, int (*List)(const program &, int *)>
constexpr auto make_list() {
  part_list<T.count.nodes> found{};
  const auto table = T;
  found.count = List(table.view(), found.at);
  return found;
}

} // namespace notre::detail

#endif
