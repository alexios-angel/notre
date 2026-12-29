#ifndef NOTRE_TESTS_PARTS_HPP
#define NOTRE_TESTS_PARTS_HPP

#include <notre/part_plan.hpp>
#include <notre/pattern.hpp>

// Compares what was read from a pattern, and how it is matched, part by part.

constexpr bool operator==(const notre::detail::node &one,
                          const notre::detail::node &other) {
  return one.kind == other.kind && one.traits == other.traits &&
         one.mode == other.mode && one.a == other.a && one.b == other.b &&
         one.first == other.first && one.next == other.next;
}

constexpr bool operator==(const notre::detail::set_item &one,
                          const notre::detail::set_item &other) {
  return one.kind == other.kind && one.negative == other.negative &&
         one.low == other.low && one.high == other.high && one.has == other.has;
}

constexpr bool operator==(const notre::detail::char_set &one,
                          const notre::detail::char_set &other) {
  return one.first == other.first && one.count == other.count &&
         one.negative == other.negative && one.bare == other.bare;
}

constexpr bool operator==(const notre::detail::part_plan &one,
                          const notre::detail::part_plan &other) {
  return one.how == other.how && one.is_single == other.is_single &&
         one.can_fail == other.can_fail && one.is_sure == other.is_sure &&
         one.size.least == other.size.least && one.size.most == other.size.most;
}

template <typename T>
constexpr bool are_same(const T *one, const T *other, int count) {
  bool all = true;
  for (int i = 0; i < count; ++i) {
    all = all && one[i] == other[i];
  }
  return all;
}

constexpr bool are_same(const notre::detail::program &one,
                        const notre::detail::program &other) {
  return one.count.nodes == other.count.nodes &&
         one.count.units == other.count.units &&
         one.count.items == other.count.items &&
         one.count.sets == other.count.sets &&
         one.count.groups == other.count.groups &&
         are_same(one.nodes, other.nodes, one.count.nodes) &&
         are_same(one.units, other.units, one.count.units) &&
         are_same(one.items, other.items, one.count.items) &&
         are_same(one.sets, other.sets, one.count.sets);
}

#endif
