#ifndef NOTRE_PART_PLAN_HPP
#define NOTRE_PART_PLAN_HPP

#include "lengths.hpp"
#include "next_set.hpp"

// What the plan of a pattern says about each of its parts.

namespace notre::detail {

/// How a part is matched.
enum class way : unsigned char {
  only,    ///< there is one way through it, or the first one is right
  first,   ///< inside there are several ways, but only the first one that
           ///< gets to its end counts
  several, ///< when something fails behind it, another way may be right
  unknown, ///< only the machine can match it
};

/// What is known about a part.
struct part_plan {
  next_set begins; ///< the characters that it can begin with
  next_set inside; ///< all characters that it can take
  next_set behind; ///< what can come behind it
  length size;
  bool is_single; ///< it always takes one character, one of begins
  bool can_fail;
  bool is_sure; ///< nothing behind it can fail
  way how;

  constexpr bool can_be_empty() const { return size.least == 0; }
  constexpr bool is(way which) const { return how == which; }
};

inline constexpr part_plan nothing_yet{
    {}, {}, {}, no_length, false, false, false, way::only,
};

/// Whether the mode of a part has a bit. The mode of the call decides when
/// the part says nothing.
constexpr bool has_mode(const node &me, unsigned char given, int on, int off) {
  return ((me.mode & (on | off)) != 0 ? me.mode & on : given & on) != 0;
}

/// Whether only the first way to the end of a part counts, whatever comes
/// behind it.
constexpr bool keeps_first_way(const node &me) {
  return me.kind == part::atomic || me.kind == part::look ||
         (me.kind == part::loop && (me.traits & possessive) != 0);
}

/// Whether all that a loop repeats is one character.
constexpr bool is_over_single(const node &me, const node *nodes,
                              const part_plan *plans) {
  return me.kind == part::loop && me.first >= 0 && nodes[me.first].next < 0 &&
         plans[me.first].is_single;
}

/// The set of one character, and of its other case when that is the same.
constexpr next_set set_of(char32_t c, bool any_case) {
  next_set one{};
  one.add(code_range{c, c});
  if (any_case) {
    one.fold();
  }
  return one;
}

} // namespace notre::detail

#endif
