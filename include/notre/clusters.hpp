#ifndef NOTRE_CLUSTERS_HPP
#define NOTRE_CLUSTERS_HPP

#include "pattern.hpp"
#include "sets.hpp"
#include "subject.hpp"

// Grapheme clusters, for \X: a letter with its accents, a flag, or a family of
// four is one character for people, and several for Unicode. Which characters
// belong together is in unicode-db.hpp.

namespace notre::detail {

/// A flag is two of these letters.
constexpr bool is_half_flag(char32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; }

/// Goes one character back. Gives false if that isn't half a flag, or if there
/// is none.
template <typename Text>
constexpr bool goes_back_over_half(const Text &text,
                                   typename Text::iterator &here) {
  if (here == text.begin) {
    return false;
  }
  text.step_back(here);
  return is_half_flag(code_of(*here));
}

/// Whether this place is in the middle of a flag. Only a count of all halves
/// before it can tell, back to where their row begins.
template <typename Text>
constexpr bool is_in_flag(const Text &text, typename Text::iterator here) {
  if (here == text.end || !is_half_flag(code_of(*here))) {
    return false;
  }
  bool is_odd = false;
  if constexpr (goes_back<typename Text::iterator>) {
    while (goes_back_over_half(text, here)) {
      is_odd = !is_odd;
    }
  } else {
    for (auto i = text.begin; i != here; ++i) {
      is_odd = is_half_flag(code_of(*i)) && !is_odd;
    }
  }
  return is_odd;
}

/// Goes behind the cluster that begins here, if this isn't the end.
template <typename Text>
constexpr bool take_cluster(const Text &text, typename Text::iterator &here,
                            cluster_rule *joins) {
  const auto begin = here;
  uni::detail::cluster now{};
  now.is_in_flag = is_in_flag(text, here);
  while (here != text.end && joins(now, code_of(*here))) {
    ++here;
  }
  return here != begin;
}

} // namespace notre::detail

#endif
