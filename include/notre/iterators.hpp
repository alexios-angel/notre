#ifndef NOTRE_ITERATORS_HPP
#define NOTRE_ITERATORS_HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#include <utility>
#endif

// Iterators that go from match to match, or over the pieces between them.

namespace notre {

/// Where all matches and pieces end.
struct regex_end_iterator {
  constexpr regex_end_iterator() noexcept {}
};

namespace detail {

/// What can be done with every iterator here. C++17 doesn't make one operator
/// out of another, so all of them are written out. Self has position(), and
/// says whether it is_same() as another iterator and whether it is_at_end().
template <typename Self, typename End> struct iterator_operators {
  constexpr NOTRE_FORCE_INLINE Self operator++(int) noexcept {
    Self &self = static_cast<Self &>(*this);
    const Self before = self;
    ++self;
    return before;
  }

  friend constexpr bool operator==(const Self &left,
                                   const Self &right) noexcept {
    return left.is_same(right);
  }
  friend constexpr bool operator!=(const Self &left,
                                   const Self &right) noexcept {
    return !left.is_same(right);
  }
  friend constexpr bool operator<(const Self &left,
                                  const Self &right) noexcept {
    return left.position() < right.position();
  }
  friend constexpr bool operator>(const Self &left,
                                  const Self &right) noexcept {
    return left.position() > right.position();
  }
  friend constexpr bool operator<=(const Self &left,
                                   const Self &right) noexcept {
    return left.position() <= right.position();
  }
  friend constexpr bool operator>=(const Self &left,
                                   const Self &right) noexcept {
    return left.position() >= right.position();
  }

  friend constexpr bool operator==(const Self &one, End) noexcept {
    return one.is_at_end();
  }
  friend constexpr bool operator==(End, const Self &one) noexcept {
    return one.is_at_end();
  }
  friend constexpr bool operator!=(const Self &one, End) noexcept {
    return !one.is_at_end();
  }
  friend constexpr bool operator!=(End, const Self &one) noexcept {
    return !one.is_at_end();
  }
};

/// How far a subject has been searched, and what was found last. RE is a
/// regular_expression.
template <typename BeginIterator, typename EndIterator, typename RE,
          typename ResultIterator>
struct search_state {
  using value_type =
      decltype(RE::template exec_with_result_iterator<ResultIterator>(
          std::declval<BeginIterator>(), std::declval<EndIterator>()));
  using iterator_category = std::forward_iterator_tag;
  using pointer = void;
  using reference = const value_type &;
  using difference_type = std::ptrdiff_t;

  BeginIterator orig_begin{};
  BeginIterator current{}; ///< where the search goes on
  EndIterator end{};
  value_type current_match{};

  constexpr search_state() noexcept = default;

  constexpr NOTRE_FORCE_INLINE search_state(BeginIterator begin,
                                            EndIterator last) noexcept
      : orig_begin{begin}, current{begin}, end{last},
        current_match{
            RE::template exec_with_result_iterator<ResultIterator>(begin, last),
        } {}

  constexpr NOTRE_FORCE_INLINE void find_next(bool is_behind_empty) noexcept {
    current_match = RE::template next<ResultIterator>(orig_begin, current, end,
                                                      is_behind_empty);
  }

  constexpr reference operator*() const & noexcept { return current_match; }
  /// In *it++ the iterator is gone before the match is used.
  constexpr value_type operator*() const && noexcept { return current_match; }

  constexpr BeginIterator position() const noexcept { return current; }

  constexpr bool is_at_end() const noexcept { return !current_match; }

  /// An empty match can lie where the one before it ends, and so can the end.
  constexpr bool is_same(const search_state &other) const noexcept {
    return current == other.current && is_at_end() == other.is_at_end() &&
           (is_at_end() ||
            current_match.begin() == other.current_match.begin());
  }
};

} // namespace detail

/// Goes from match to match.
template <typename BeginIterator, typename EndIterator, typename RE,
          typename ResultIterator = BeginIterator>
struct regex_iterator
    : detail::search_state<BeginIterator, EndIterator, RE, ResultIterator>,
      detail::iterator_operators<
          regex_iterator<BeginIterator, EndIterator, RE, ResultIterator>,
          regex_end_iterator> {
private:
  using state =
      detail::search_state<BeginIterator, EndIterator, RE, ResultIterator>;
  using operators =
      detail::iterator_operators<regex_iterator, regex_end_iterator>;

public:
  constexpr regex_iterator() noexcept = default;

  constexpr NOTRE_FORCE_INLINE regex_iterator(BeginIterator begin,
                                              EndIterator last) noexcept
      : state(begin, last) {
    go_behind();
  }

  constexpr NOTRE_FORCE_INLINE regex_iterator &operator++() noexcept {
    this->find_next(this->current_match.begin() == this->current_match.end());
    go_behind();
    return *this;
  }
  using operators::operator++;

private:
  constexpr NOTRE_FORCE_INLINE void go_behind() noexcept {
    if (this->current_match) {
      this->current = this->current_match.end();
    }
  }
};

/// Goes over the pieces of a subject that lie between its matches. The groups
/// of a piece are those of the match behind it.
template <typename BeginIterator, typename EndIterator, typename RE,
          typename ResultIterator = BeginIterator>
struct regex_split_iterator
    : detail::search_state<BeginIterator, EndIterator, RE, ResultIterator>,
      detail::iterator_operators<
          regex_split_iterator<BeginIterator, EndIterator, RE, ResultIterator>,
          regex_end_iterator> {
private:
  using state =
      detail::search_state<BeginIterator, EndIterator, RE, ResultIterator>;
  using operators =
      detail::iterator_operators<regex_split_iterator, regex_end_iterator>;

  bool is_last{false};
  bool is_behind_empty{false};

public:
  constexpr regex_split_iterator() noexcept = default;

  constexpr NOTRE_FORCE_INLINE regex_split_iterator(BeginIterator begin,
                                                    EndIterator last) noexcept
      : state(begin, last) {
    take_piece();
  }

  constexpr NOTRE_FORCE_INLINE regex_split_iterator &operator++() noexcept {
    if (is_last) {
      this->current_match = {};
    } else {
      this->find_next(is_behind_empty);
      take_piece();
    }
    return *this;
  }
  using operators::operator++;

private:
  /// Turns the match into the piece before it. Without a match, the piece is
  /// the rest of the subject.
  constexpr NOTRE_FORCE_INLINE void take_piece() noexcept {
    const BeginIterator from = this->current;
    if (this->current_match) {
      const auto to = this->current_match.begin();
      this->current = this->current_match.end();
      is_behind_empty = to == this->current_match.end();
      this->current_match.assign(from, to);
    } else {
      go_to_end();
      this->current_match.assign(from, this->current);
      is_last = true;
    }
  }

  constexpr NOTRE_FORCE_INLINE void go_to_end() noexcept {
    if constexpr (std::is_same_v<BeginIterator, EndIterator>) {
      this->current = this->end;
    } else {
      while (this->current != this->end) {
        ++this->current;
      }
    }
  }
};

} // namespace notre

#endif
