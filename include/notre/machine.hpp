#ifndef NOTRE_MACHINE_HPP
#define NOTRE_MACHINE_HPP

#include "clusters.hpp"
#include "failures.hpp"
#include "place.hpp"
#include "registers.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <climits>
#endif

// Matches a pattern by walking through its parts. This is what decides what a
// pattern means.
//
// Nothing here calls itself. When there is more than one way to go on, the
// others are put on a stack, and so are the old values of all registers that
// change. A failure then goes back to the newest other way and finds
// everything as it was.

namespace notre::detail {

/// Stands for callouts that nobody listens to.
struct no_callouts {
  template <typename... Ts> static constexpr bool proceed(const Ts &...) {
    return true;
  }
};

/// Tells the compiler that a match takes too many steps for it. This function
/// isn't constexpr, so the compiler stops and shows its name. In a program that
/// runs it does nothing.
inline void error_by_notre_this_match_takes_too_many_steps() {}

/// Text is the subject, and Callouts knows what to call.
template <typename Text, typename Callouts, int First = slots_at_first>
class machine : place<Text> {
  using typename place<Text>::iterator;
  using place<Text>::code;
  using place<Text>::text;
  using place<Text>::how;
  using place<Text>::here;
  using place<Text>::fits;
  using number = std::ptrdiff_t;
  using reg = slot<iterator>;

  /// Goes back instead of going on.
  static constexpr int failed = INT_MAX;
  static constexpr int matched = failed - 1;

  /// Stands for the rounds of a loop that has tried everything from a place.
  static constexpr number no_way_left = -1;

  const node *nodes;
  registers<iterator, First> &regs;
  failures &dead_ends;
  number steps;

public:
  constexpr machine(const program &all, const Text &in, options asked,
                    registers<iterator, First> &all_slots, failures &known)
      : place<Text>{all, in, asked, in.from}, nodes(all.nodes), regs(all_slots),
        dead_ends(known), steps(0) {}

  /// Tries to match at a place. A failure leaves everything as it was.
  constexpr bool match_at(iterator start) {
    dead_ends.begin();
    here = start;
    regs[regs.groups].at = start;
    int where = code.count.nodes - 1;
    while (where < matched) {
      if (++steps > NOTRE_MAX_CONSTEXPR_STEPS) {
        error_by_notre_this_match_takes_too_many_steps();
      }
      where = where >= 0 ? enter(where) : leave(~where);
      if (where == failed) {
        where = go_back();
      }
    }
    return where == matched;
  }

private:
  /// Remembers that a part has another way to go on from here.
  constexpr void remember(int i, number n) { regs.push({~i, n, here}); }

  /// Goes back to the newest other way that doesn't fail at once.
  constexpr int go_back() {
    int where = failed;
    while (where == failed && regs.has_stack()) {
      const reg last = regs.pop();
      if (last.what >= 0) {
        regs[last.what] = last;
      } else {
        dead_ends.count_try();
        here = last.at;
        where = retry(~last.what, last.n);
      }
    }
    return where;
  }

  // Going through the pattern. These functions give the part to enter next,
  // ~the part whose end is reached, or failed.

  constexpr int enter(int i) {
    const node &me = nodes[i];
    switch (me.kind) {
    case part::text:
      return this->take_text(me) ? me.next : failed;
    case part::loop:
      return is_quick(me) ? run_through(i) : begin_round(i, 0);
    case part::either:
      return enter_branch(me.first);
    case part::branch: // a test has chosen it
      return me.first;
    case part::group:
      regs.note({i, 0, here});
      return me.first;
    case part::atomic:
    case part::look:
      return enter_once(i);
    case part::test:
      return enter_test(me);
    case part::back:
      return go_behind(i);
    case part::call:
      return enter_call(i);
    default:
      return passes(i) ? me.next : failed;
    }
  }

  /// Enters a branch of an either. The next one is the other way.
  constexpr int enter_branch(int i) {
    const node &me = nodes[i];
    if (me.next >= 0) {
      remember(i, 0);
    }
    return me.first;
  }

  constexpr int leave(int i) {
    const node &me = nodes[i];
    switch (me.kind) {
    case part::loop:
      return end_round(i);
    case part::branch:
      return nodes[me.a].next;
    case part::group:
      return leave_group(i);
    case part::atomic:
      regs.forget_ways(regs[i].n);
      return me.next;
    case part::look:
      return leave_look(i);
    default:
      return me.next;
    }
  }

  /// Takes the other way that a part has remembered.
  constexpr int retry(int i, number n) {
    const node &me = nodes[i];
    switch (me.kind) {
    case part::loop:
      return retry_loop(i, n);
    case part::branch:
      return enter_branch(me.next);
    case part::look:
      return (me.traits & negative) != 0 ? me.next : refuse(me);
    case part::back:
      ++here;
      if (n - 1 > me.a) {
        remember(i, n - 1);
      }
      return me.next;
    default:
      return me.next;
    }
  }

  // Loops

  /// Begins another round, or goes on behind the loop.
  constexpr int begin_round(int i, number rounds) {
    const node &me = nodes[i];
    if (rounds >= me.a) {
      if (rounds == me.b) {
        return me.next;
      }
      if (me.b == none && dead_ends.loops != 0 && !may_go_on(i)) {
        return failed;
      }
      remember(i, rounds);
      if ((me.traits & lazy) != 0) {
        return me.next;
      }
    }
    regs.note({i, rounds, here});
    return me.first;
  }

  /// An empty round ends a loop without a limit, or it would never end.
  constexpr int end_round(int i) {
    const node &me = nodes[i];
    const number rounds = regs[i].n + 1;
    if (here == regs[i].at) {
      if ((me.traits & filled) != 0) {
        return failed;
      }
      if (me.b == none && rounds >= me.a) {
        return me.next;
      }
    }
    return begin_round(i, rounds);
  }

  /// Whether a loop may come to a match from here, with more rounds or without.
  /// If there turns out to be no match, that will be remembered. A quick loop
  /// with a limit only asks what comes behind it, for from another place it may
  /// have more rounds.
  constexpr bool may_go_on([[maybe_unused]] int i) {
    if constexpr (Text::has_places) {
      const bool is_kept = dead_ends.are_kept(i);
      if (is_kept && is_dead_end(i)) {
        return false;
      }
      if (is_kept) {
        remember(i, no_way_left);
      }
    }
    return true;
  }

  /// Everything has been tried from here. Another time there can be more ways
  /// to go on when a loop around this one has taken nothing yet in its round,
  /// or needs more rounds.
  constexpr int give_up(int i) {
    bool were_all = true;
    for (int k = part_around(nodes, i); k != code.count.nodes - 1;
         k = part_around(nodes, k)) {
      const node &me = nodes[k];
      were_all = were_all && (me.kind != part::loop ||
                              (!(regs[k].at == here) && regs[k].n + 1 >= me.a));
    }
    if constexpr (Text::has_places) {
      if (were_all) {
        dead_ends.add(i, text.place_of(here));
      }
    }
    return failed;
  }

  /// Whether a loop can go through all of its characters at once. If it may
  /// have to give some back, that takes steps back. A lazy loop goes round by
  /// round when it has to remember from where it fails.
  constexpr bool is_quick(const node &me) const {
    const bool is_lazy = (me.traits & lazy) != 0;
    return (me.traits & simple) != 0 &&
           (is_lazy ? dead_ends.loops == 0 || me.b != none
                    : Text::can_step_back || (me.traits & possessive) != 0);
  }

  /// Whether a loop has failed from here before, with any number of rounds.
  constexpr bool is_dead_end([[maybe_unused]] int i) const {
    if constexpr (Text::has_places) {
      return dead_ends.has(i, text.place_of(here));
    } else {
      return false;
    }
  }

  /// Goes through the characters of a quick loop, up to a place from which
  /// everything has failed before.
  constexpr int run_through(int i) {
    const node &me = nodes[i];
    const bool is_lazy = (me.traits & lazy) != 0;
    const bool gives_back = (me.traits & (lazy | possessive)) == 0;
    const bool asks = gives_back && me.b == none && dead_ends.loops != 0 &&
                      dead_ends.are_kept(i);
    const number most = is_lazy ? me.a : me.b;
    number count = 0;
    while (count != most && here != text.end && fits(nodes[me.first]) &&
           !(asks && is_dead_end(i))) {
      ++here;
      ++count;
    }
    if (count < me.a) {
      return failed;
    }
    if (is_lazy ? count != me.b : gives_back && count > me.a) {
      remember(i, count);
    }
    return asks && !may_go_on(i) ? failed : me.next;
  }

  constexpr int retry_loop(int i, number n) {
    const node &me = nodes[i];
    const bool is_lazy = (me.traits & lazy) != 0;
    if (n == no_way_left) {
      return give_up(i);
    }
    if (!is_quick(me)) {
      if (is_lazy) {
        regs.note({i, n, here});
      }
      return is_lazy ? me.first : me.next;
    }
    if (!is_lazy) {
      text.step_back(here);
      --n;
    } else if (here != text.end && fits(nodes[me.first])) {
      ++here;
      ++n;
    } else {
      return failed;
    }
    if (n != (is_lazy ? me.b : me.a)) {
      remember(i, n);
    }
    return dead_ends.loops == 0 || may_go_on(i) ? me.next : failed;
  }

  // Groups, looks and conditions

  constexpr int leave_group(int i) {
    const node &me = nodes[i];
    if (regs.ends_call(i)) {
      return nodes[regs.end_call(i)].next;
    }
    if (me.a == 0) {
      return finish();
    }
    regs.note({regs.groups + me.a, 1, regs[i].at, here});
    return me.next;
  }

  constexpr int finish() {
    if (how.to_end && here != text.end) {
      return failed;
    }
    reg &whole = regs[regs.groups];
    if (how.not_empty && here == whole.at && here == text.from) {
      return failed;
    }
    if (!text.is_in_order(whole.at, here)) {
      return failed; // A look has called a \K, and the match ends before that.
    }
    whole.end = here;
    whole.n = 1;
    return matched;
  }

  /// Enters a part that keeps only the first way through it.
  constexpr int enter_once(int i) {
    const node &me = nodes[i];
    regs.note({i, 0, here});
    regs[i].n = regs.size;
    if (me.kind == part::look &&
        (me.a != none || (me.traits & negative) != 0)) {
      remember(i, 0);
    }
    return me.first;
  }

  constexpr int leave_look(int i) {
    const node &me = nodes[i];
    const reg began = regs[i];
    if ((me.traits & behind) != 0 && here != began.at) {
      return failed;
    }
    here = began.at;
    if ((me.traits & negative) == 0) {
      regs.forget_ways(began.n);
      return me.next;
    }
    if (me.a == none) {
      regs.undo(began.n);
      return failed;
    }
    // As in PCRE2, the second branch of a test sees the groups of the look.
    regs.forget_ways(began.n);
    return refuse(me);
  }

  /// A look has decided against its test, so the second branch is next.
  constexpr int refuse(const node &look) const {
    return look.a == none ? failed : nodes[look.next].next;
  }

  constexpr int enter_test(const node &me) const {
    const bool holds = (me.traits & in_call) != 0
                           ? regs.is_called(me.a)
                           : me.a == none || regs.group(me.a).is_set != 0;
    return holds ? me.first : nodes[me.first].next;
  }

  /// Goes back as far as the content of a look at what comes before is long.
  constexpr int go_behind(int i) {
    const node &me = nodes[i];
    number count = 0;
    while (count != me.b && here != text.begin) {
      text.step_back(here);
      ++count;
    }
    if (count < me.a) {
      return failed;
    }
    if (count > me.a) {
      remember(i, count);
    }
    return me.next;
  }

  constexpr int enter_call(int i) {
    const int group = nodes[i].b;
    if (regs.is_endless(group, here)) {
      return failed;
    }
    regs.begin_call(i, here);
    return group;
  }

  // Parts without anything inside

  /// Whether a part matches here. Goes behind what it has matched.
  constexpr bool passes(int i) {
    const node &me = nodes[i];
    switch (me.kind) {
    case part::dot:
    case part::one_of:
      if (here == text.end || !fits(me)) {
        return false;
      }
      ++here;
      return true;
    case part::cluster:
      return take_cluster(text, here, code.joins);
    case part::again:
      return this->take_again(me, regs.group(me.a));
    case part::word_edge:
      return this->is_word_edge(me);
    case part::subject_begin:
      return here == text.begin;
    case part::subject_end:
      return here == text.end;
    case part::search_begin:
      return here == text.from;
    case part::last_line_end:
      return this->is_last_line_end();
    case part::line_begin:
      return this->is_line_begin(me);
    case part::line_end:
      return this->is_line_end(me);
    case part::reset:
      regs.note({regs.groups, 0, here});
      return true;
    case part::callout:
      return Callouts::proceed(i, text, here, regs.group(0).begin);
    default:
      return true;
    }
  }
};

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
