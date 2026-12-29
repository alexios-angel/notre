#ifndef NOTRE_FAILURES_HPP
#define NOTRE_FAILURES_HPP

#include "memory.hpp"
#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <cstdint>
#endif

// Remembers from which places a loop can't come to a match. Without that,
// (a+)*b would need twice as long to fail for every a more, because there are
// so many ways to share the letters out between the loops.

namespace notre::detail {

class NOTRE_PER_PROCESSOR failures {
  /// How often a search may go back before remembering is worth the time. Each
  /// place where it begins allows for a few more.
  static constexpr int patience = 1000;
  static constexpr int allowance = 16;

  const program &code;
  memory<std::uint64_t, 64> bits;
  std::int64_t tries{0};

public:
  int loops{0}; ///< how many the pattern has, or 0 if nothing is remembered

  constexpr explicit failures(const program &all) : code(all) {}
  constexpr void release() { bits.release(); }

  /// The search begins at another place. What is known stays right there.
  constexpr void begin() { tries = tries > allowance ? tries - allowance : 0; }

  /// The match goes back.
  constexpr void count_try() {
    if (++tries == patience && loops == 0) {
      loops = count_loops();
    }
  }

  /// Whether to remember where a loop fails. That it does has to depend on the
  /// place alone. But a loop around it with a limit has some rounds left, and a
  /// look at what comes before has to end where it began.
  constexpr bool are_kept(int loop) const {
    bool all = loops > 0;
    for (int i = loop; all && i != code.count.nodes - 1;) {
      i = part_around(code.nodes, i);
      const node &me = code.nodes[i];
      const bool has_limit = me.kind == part::loop && me.b != none && me.b != 1;
      const bool goes_back = me.kind == part::look && (me.traits & behind) != 0;
      all = !has_limit && !goes_back;
    }
    return all;
  }

  constexpr bool has(int loop, std::ptrdiff_t place) const {
    const std::ptrdiff_t i = find(loop, place);
    return i / 64 < bits.size && (bits[i / 64] >> (i % 64) & 1U) != 0;
  }

  constexpr void add(int loop, std::ptrdiff_t place) {
    const std::ptrdiff_t i = find(loop, place);
    if (i / 64 >= bits.size) {
      if (!bits.can_have((i / 64) + 1)) {
        return;
      }
      bits.reserve((i / 64) + 1);
    }
    bits[i / 64] |= std::uint64_t{1} << (i % 64);
  }

private:
  /// The bit for a loop at a place.
  constexpr std::ptrdiff_t find(int loop, std::ptrdiff_t place) const {
    int before = 0;
    for (int i = 0; i < loop; ++i) {
      before += code.nodes[i].kind == part::loop ? 1 : 0;
    }
    return (place * loops) + before;
  }

  /// Counts the loops. When a part asks what has come before, no failure is
  /// sure to happen again, and nothing counts.
  constexpr int count_loops() const {
    int count = 0;
    for (int i = 0; i < code.count.nodes; ++i) {
      const part kind = code.nodes[i].kind;
      if (kind == part::again || kind == part::test || kind == part::call ||
          kind == part::callout) {
        return 0;
      }
      count += kind == part::loop ? 1 : 0;
    }
    return count;
  }
};

} // namespace notre::detail

#endif
