#ifndef NOTRE__MACHINE__HPP
#define NOTRE__MACHINE__HPP

#include "failures.hpp"
#include "sets.hpp"
#include "state.hpp"
#include "subject.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <limits>
#endif

// Matches a pattern by walking through its parts. This is what decides what a
// pattern means.
//
// Nothing here calls itself. When there is more than one way to go on, the
// others are put on a stack, and so are the old values of all registers that
// change. A failure then goes back to the newest other way and finds
// everything as it was.

namespace notre::detail {

/// What is asked of a match.
struct options {
  unsigned char mode; ///< the mode of parts that don't say it themselves
  bool to_end;        ///< the match has to end where the subject ends
  bool not_empty;     ///< there is no empty match where the search begins
};

/// Stands for callouts that nobody listens to.
struct no_callouts {
  template <typename... Ts> static constexpr bool proceed(const Ts &...) {
    return true;
  }
};

/// Tells the compiler that a match takes too many steps for it. This function
/// isn't constexpr, so the compiler stops and shows its name.
inline void error_by_notre_this_match_takes_too_many_steps() {}

/// Text is the subject, and Callouts knows what to call.
template <typename Text, typename Callouts> class machine {
  using iterator = typename Text::iterator;
  using number = std::ptrdiff_t;
  using reg = slot<iterator>;

  /// Goes back instead of going on.
  static constexpr int failed = (std::numeric_limits<int>::max)();
  static constexpr int matched = failed - 1;

  /// Stands for the rounds of a loop that has tried everything from a place.
  static constexpr number no_way_left = -1;

  const program &code;
  const Text &text;
  options how;
  memory<reg, slots_at_first> &slots;
  failures &dead_ends;
  int groups;  ///< the register of the begin of group 0; its end comes next
  int frame;   ///< where the newest call began, and where the stack was
  int caller;  ///< the part that called
  number base; ///< where the stack begins
  number steps;
  iterator here;

public:
  constexpr machine(const program &all, const Text &in, options asked,
                    memory<reg, slots_at_first> &room, failures &known)
      : code(all), text(in), how(asked), slots(room), dead_ends(known),
        groups(all.count.nodes), frame(groups + 2 * all.count.groups + 2),
        caller(frame + 1), base(caller + 1), steps(0), here(in.from) {
    slots.reserve(base);
  }

  /// Tries to match at a place. A failure leaves everything as it was.
  constexpr bool match_at(iterator start) {
    dead_ends.begin();
    here = start;
    slots[groups].at = start;
    int where = code.count.nodes - 1;
    while (where != matched && where != failed) {
      count_step();
      where = where >= 0 ? enter(where) : leave(~where);
      if (where == failed) {
        where = go_back();
      }
    }
    return where == matched;
  }

  /// What a group has matched. The whole match has the number 0.
  constexpr group_state<iterator> find_group(int which) const {
    const reg &end = slots[groups + 2 * which + 1];
    return {slots[groups + 2 * which].at, end.at, end.n};
  }

private:
  constexpr void count_step() {
    if (is_constant_evaluated() && ++steps > NOTRE_MAX_CONSTEXPR_STEPS) {
      error_by_notre_this_match_takes_too_many_steps();
    }
  }

  // The stack

  /// Gives a register a new value and keeps the old one for the way back.
  constexpr void note(int which, iterator at, number n) {
    if (slots.size == base || slots[slots.size - 1].what != which) {
      save(which);
    }
    slots[which] = {which, n, at};
  }

  constexpr void save(int which) {
    slots.push({which, slots[which].n, slots[which].at});
  }

  /// Remembers that a part has another way to go on from here.
  constexpr void remember(int me, number n = 0) { slots.push({~me, n, here}); }

  /// Goes back to the newest other way that doesn't fail at once.
  constexpr int go_back() {
    int where = failed;
    while (where == failed && slots.size > base) {
      const reg last = slots.pop();
      if (last.what >= 0) {
        slots[last.what] = last;
      } else {
        dead_ends.count_try();
        here = last.at;
        where = retry(~last.what, last.n);
      }
    }
    return where;
  }

  /// Forgets the other ways above a height, but not the old values.
  constexpr void forget_ways(number height) {
    number kept = height;
    for (number i = height; i < slots.size; ++i) {
      if (slots[i].what >= 0) {
        slots[kept++] = slots[i];
      }
    }
    slots.size = kept;
  }

  /// Gives all registers the values that they had at a height.
  constexpr void undo(number height) {
    while (slots.size > height) {
      const reg last = slots.pop();
      if (last.what >= 0) {
        slots[last.what] = last;
      }
    }
  }

  // Going through the pattern. These functions give the part to enter next,
  // ~the part whose end is reached, or failed.

  constexpr int enter(int i) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::loop:
      return is_quick(me) ? run_through(i) : begin_round(i, 0);
    case part::either:
      return me.first;
    case part::branch:
      if (me.next >= 0 && code.nodes[me.a].kind == part::either) {
        remember(i);
      }
      return me.first;
    case part::group:
      note(i, here, 0);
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

  constexpr int leave(int i) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::loop:
      return end_round(i);
    case part::branch:
      return code.nodes[me.a].next;
    case part::group:
      return leave_group(i);
    case part::atomic:
      forget_ways(slots[i].n);
      return me.next;
    case part::look:
      return leave_look(i);
    default:
      return me.next;
    }
  }

  /// Takes the other way that a part has remembered.
  constexpr int retry(int i, number n) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::loop:
      return retry_loop(i, n);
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
    const node &me = code.nodes[i];
    if (rounds >= me.a) {
      if (rounds == me.b) {
        return me.next;
      }
      if (me.b == none && !may_go_on(i)) {
        return failed;
      }
      remember(i, rounds);
      if ((me.traits & lazy) != 0) {
        return me.next;
      }
    }
    note(i, here, rounds);
    return me.first;
  }

  /// An empty round ends a loop without a limit, or it would never end.
  constexpr int end_round(int i) {
    const node &me = code.nodes[i];
    const number rounds = slots[i].n + 1;
    if (here == slots[i].at) {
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
  /// After a step back, a quick loop only asks what comes behind it. If there
  /// turns out to be no match, that will be remembered.
  constexpr bool may_go_on([[maybe_unused]] int i) {
    if constexpr (Text::has_places) {
      const bool is_kept = dead_ends.are_kept(i);
      if (is_kept && dead_ends.has(i, text.place_of(here))) {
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
    for (int k = part_around(code.nodes, i); k != code.count.nodes - 1;
         k = part_around(code.nodes, k)) {
      const node &me = code.nodes[k];
      were_all =
          were_all && (me.kind != part::loop ||
                       (!(slots[k].at == here) && slots[k].n + 1 >= me.a));
    }
    if constexpr (Text::has_places) {
      if (were_all) {
        dead_ends.add(i, text.place_of(here));
      }
    }
    return failed;
  }

  /// Whether a loop can go through all of its characters at once. If it may
  /// have to give some back, that takes steps back.
  static constexpr bool is_quick(const node &me) {
    return (me.traits & simple) != 0 &&
           (Text::can_step_back || (me.traits & (lazy | possessive)) != 0);
  }

  /// Goes through the characters of a quick loop.
  constexpr int run_through(int i) {
    const node &me = code.nodes[i];
    const bool is_lazy = (me.traits & lazy) != 0;
    const number most = is_lazy ? me.a : me.b;
    number count = 0;
    while (count != most && here != text.end && fits(me.first)) {
      ++here;
      ++count;
    }
    if (count < me.a) {
      return failed;
    }
    if (is_lazy ? count != me.b
                : count > me.a && (me.traits & possessive) == 0) {
      remember(i, count);
    }
    return me.next;
  }

  constexpr int retry_loop(int i, number n) {
    const node &me = code.nodes[i];
    const bool is_lazy = (me.traits & lazy) != 0;
    if (n == no_way_left) {
      return give_up(i);
    }
    if (!is_quick(me)) {
      if (is_lazy) {
        note(i, here, n);
      }
      return is_lazy ? me.first : me.next;
    }
    if (is_lazy) {
      if (here == text.end || !fits(me.first)) {
        return failed;
      }
      ++here;
      if (n + 1 != me.b) {
        remember(i, n + 1);
      }
    } else {
      text.step_back(here);
      if (n - 1 > me.a) {
        remember(i, n - 1);
      }
    }
    return may_go_on(i) ? me.next : failed;
  }

  // Groups, looks and conditions

  constexpr int leave_group(int i) {
    const node &me = code.nodes[i];
    if (slots[frame].n != 0 && target(slots[caller].n) == i) {
      return end_call(i);
    }
    if (me.a == 0) {
      return finish();
    }
    note(groups + 2 * me.a, slots[i].at, 1);
    note(groups + 2 * me.a + 1, here, 1);
    return me.next;
  }

  constexpr int finish() {
    if (how.to_end && here != text.end) {
      return failed;
    }
    if (how.not_empty && here == slots[groups].at && here == text.from) {
      return failed;
    }
    slots[groups + 1] = {groups + 1, 1, here};
    return matched;
  }

  /// Enters a part that keeps only the first way through it.
  constexpr int enter_once(int i) {
    const node &me = code.nodes[i];
    note(i, here, 0);
    slots[i].n = slots.size;
    if (me.kind == part::look &&
        (me.a != none || (me.traits & negative) != 0)) {
      remember(i);
    }
    return me.first;
  }

  constexpr int leave_look(int i) {
    const node &me = code.nodes[i];
    const reg began = slots[i];
    if ((me.traits & behind) != 0 && here != began.at) {
      return failed;
    }
    here = began.at;
    if ((me.traits & negative) == 0) {
      forget_ways(began.n);
      return me.next;
    }
    if (me.a == none) {
      undo(began.n);
      return failed;
    }
    // As in PCRE2, the second branch of a test sees the groups of the look.
    forget_ways(began.n);
    return refuse(me);
  }

  /// A look has decided against its test, so the second branch is next.
  constexpr int refuse(const node &look) const {
    return look.a == none ? failed : code.nodes[look.next].next;
  }

  constexpr int enter_test(const node &me) const {
    return me.a == none || is_set(me.a) ? me.first : code.nodes[me.first].next;
  }

  constexpr bool is_set(int group) const {
    return slots[groups + 2 * group + 1].n != 0;
  }

  /// Goes back as far as the content of a look at what comes before is long.
  constexpr int go_behind(int i) {
    const node &me = code.nodes[i];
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

  // Calls. What the group changes is saved, and comes back at its end.

  /// The group that a call enters.
  constexpr int target(number call) const { return code.nodes[call].b; }

  constexpr int enter_call(int i) {
    const int to = target(i);
    if (is_endless(to)) {
      return failed;
    }
    const number height = slots.size;
    save(frame);
    save(caller);
    for (int k = first_inside(code.nodes, to); k <= to; ++k) {
      save(k);
    }
    for (int k = groups + 2; k < frame; ++k) {
      save(k);
    }
    slots[frame] = {frame, height + 1, here};
    slots[caller] = {caller, i, here};
    return to;
  }

  constexpr int end_call(int to) {
    const auto call = slots[caller].n;
    const number first = slots[frame].n - 1;
    const number count =
        2 + (to - first_inside(code.nodes, to) + 1) + 2 * code.count.groups;
    for (number k = first; k < first + count; ++k) {
      const reg old = slots[k];
      note(old.what, old.at, old.n);
    }
    return code.nodes[call].next;
  }

  /// Whether the newest call of a group began here too. Then it would only
  /// call itself again and again.
  constexpr bool is_endless(int to) const {
    reg newest = slots[frame];
    number call = slots[caller].n;
    while (newest.n != 0) {
      if (target(call) == to) {
        return newest.at == here;
      }
      call = slots[newest.n].n;
      newest = slots[newest.n - 1];
    }
    return false;
  }

  // Parts without anything inside

  constexpr bool has_mode(const node &me, int on, int off) const {
    return ((me.mode & (on | off)) != 0 ? me.mode & on : how.mode & on) != 0;
  }

  /// Whether a part that is one character is the next one.
  constexpr bool fits(int i) const {
    const node &me = code.nodes[i];
    const char32_t c = code_of(*here);
    switch (me.kind) {
    case part::dot:
      return c != U'\n' || !has_mode(me, dot_line, dot_all);
    case part::one_of:
      return is_in_set(code, me.a, c, has_mode(me, folds, keeps_case));
    default:
      return is_same(c, code.units[me.a], has_mode(me, folds, keeps_case));
    }
  }

  /// Whether a part matches here. Goes behind what it has matched.
  constexpr bool passes(int i) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::dot:
    case part::one_of:
      if (here == text.end || !fits(i)) {
        return false;
      }
      ++here;
      return true;
    case part::text:
      return passes_text(me);
    case part::again:
      return is_set(me.a) && passes_again(me);
    case part::word_edge:
      return is_word_edge(me);
    case part::subject_begin:
      return here == text.begin;
    case part::subject_end:
      return here == text.end;
    case part::last_line_end:
      return here == text.end || (is_line_end() && is_last(here));
    case part::line_begin:
      return here == text.begin || (has_mode(me, lines, no_lines) &&
                                    here != text.end && is_behind_line_end());
    case part::line_end:
      return here == text.end ||
             (has_mode(me, lines, no_lines) && is_line_end());
    case part::reset:
      note(groups, here, 0);
      return true;
    case part::callout:
      return Callouts::proceed(i, text, here, slots[groups].at);
    default:
      return true;
    }
  }

  constexpr bool passes_text(const node &me) {
    const bool any_case = has_mode(me, folds, keeps_case);
    for (int i = me.a; i < me.a + me.b; ++i) {
      if (here == text.end ||
          !is_same(code_of(*here), code.units[i], any_case)) {
        return false;
      }
      ++here;
    }
    return true;
  }

  constexpr bool passes_again(const node &me) {
    const bool any_case = has_mode(me, folds, keeps_case);
    const iterator last = slots[groups + 2 * me.a + 1].at;
    for (iterator i = slots[groups + 2 * me.a].at; i != last; ++i) {
      if (here == text.end || !is_same(code_of(*here), code_of(*i), any_case)) {
        return false;
      }
      ++here;
    }
    return true;
  }

  constexpr bool is_line_end() const { return code_of(*here) == U'\n'; }

  constexpr bool is_last(iterator at) const { return ++at == text.end; }

  constexpr bool is_behind_line_end() const {
    iterator before = here;
    text.step_back(before);
    return code_of(*before) == U'\n';
  }

  constexpr bool is_word_edge(const node &me) const {
    bool is_before = false;
    if (here != text.begin) {
      iterator before = here;
      text.step_back(before);
      is_before = is_in_word(me, before);
    }
    const bool is_after = here != text.end && is_in_word(me, here);
    return (is_before != is_after) != ((me.traits & negative) != 0);
  }

  constexpr bool is_in_word(const node &me, iterator at) const {
    return me.a == none ? is_word(code_of(*at))
                        : is_in_set(code, me.a, code_of(*at),
                                    has_mode(me, folds, keeps_case));
  }
};

/// Searches with the machine, or tries only the first place. Says where the
/// whole match is, and each group.
template <typename Callouts, typename Text>
constexpr bool run_machine(const program &code, const Text &text, options how,
                           bool searches,
                           group_state<typename Text::iterator> &whole,
                           group_state<typename Text::iterator> *groups) {
  memory<slot<typename Text::iterator>, slots_at_first> room;
  failures known(code);
  machine<Text, Callouts> all(code, text, how, room, known);
  auto start = text.from;
  bool found = all.match_at(start);
  while (!found && searches && start != text.end) {
    found = all.match_at(++start);
  }
  if (found) {
    whole = all.find_group(0);
    for (int i = 0; i < code.count.groups; ++i) {
      groups[i] = all.find_group(i + 1);
    }
  }
  room.release();
  known.release();
  return found;
}

} // namespace notre::detail

#endif
