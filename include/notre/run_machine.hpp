#ifndef NOTRE_RUN_MACHINE_HPP
#define NOTRE_RUN_MACHINE_HPP

#include "machine.hpp"

// Gives the machine its memory, and the places in the subject to try.

namespace notre::detail {

/// Lets the machine try all places from the first one on.
struct everywhere {
  template <typename Machine, typename Text>
  static constexpr bool find(Machine &all, const Text &text) {
    auto start = text.from;
    bool found = all.match_at(start);
    while (!found && start != text.end) {
      found = all.match_at(++start);
    }
    return found;
  }
};

/// Searches with the machine at some places, or tries only the first one. Says
/// where the whole match is, and each group.
template <typename Callouts, typename Places = everywhere, typename Text>
constexpr bool run_machine(const program &code, const Text &text, options how,
                           bool searches,
                           group_state<typename Text::iterator> &whole,
                           group_state<typename Text::iterator> *groups) {
  registers<typename Text::iterator> regs(code);
  failures known(code);
  machine<Text, Callouts> all(code, text, how, regs, known);
  const bool found =
      searches ? Places::find(all, text) : all.match_at(text.from);
  if (found) {
    whole = regs.group(0);
    for (int i = 0; i < code.count.groups; ++i) {
      groups[i] = regs.group(i + 1);
    }
  }
  regs.release();
  known.release();
  return found;
}

} // namespace notre::detail

#endif
