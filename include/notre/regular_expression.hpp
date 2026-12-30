#ifndef NOTRE_REGULAR_EXPRESSION_HPP
#define NOTRE_REGULAR_EXPRESSION_HPP

#include "matching.hpp"
#include "range.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <string_view>
#include <type_traits>
#include <utility>
#endif

// Patterns as objects. Such an object is empty, for its type says all: RE is
// the pattern, Method what a call does, and Modifier the options.

namespace notre {

NOTRE_EXPORT template <typename RE, typename Method = void,
                       typename Modifier = singleline>
struct regular_expression;

namespace detail {

template <typename T, typename = void>
inline constexpr bool has_begin_and_end = false;
template <typename T>
inline constexpr bool has_begin_and_end<
    T, std::void_t<decltype(std::declval<const T &>().begin()),
                   decltype(std::declval<const T &>().end())>> = true;

#ifdef NOTRE_ENABLE_UTF8_RANGE
/// Whether a range has UTF-8 in one piece of memory, as a std::u8string does.
/// Iterators that give whole characters have read it already.
template <typename Range, typename = void>
inline constexpr bool has_utf8 = false;
template <typename Range>
inline constexpr bool has_utf8<Range,
                               std::void_t<decltype(std::u8string_view(
                                   std::data(std::declval<Range &>()),
                                   std::size(std::declval<Range &>())))>> =
    std::is_same_v<std::decay_t<decltype(*std::begin(std::declval<Range &>()))>,
                   char8_t>;
#endif

/// The iterator of a result: the one that was asked for, or that of the
/// subject.
template <typename Asked, typename It>
using result_iterator = std::conditional_t<std::is_void_v<Asked>, It, Asked>;

/// Calls that look for one match. A search can begin behind the begin of the
/// subject. What lies between is seen by \b and by looks.
template <goal What> struct find_method {
  template <typename Modifier = singleline, typename ResultIterator = void,
            typename RE, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto exec(It orig_begin, It begin,
                                                End end, RE) noexcept {
    return find<What, RE, Modifier, result_iterator<ResultIterator, It>>(
        orig_begin, begin, end);
  }

  template <typename Modifier = singleline, typename ResultIterator = void,
            typename RE, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto exec(It begin, End end,
                                                RE) noexcept {
    return find<What, RE, Modifier, result_iterator<ResultIterator, It>>(
        begin, begin, end);
  }

  /// Looks for the match behind another one.
  template <typename Modifier, typename ResultIterator, typename RE,
            typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto
  next(It orig_begin, It begin, End end, bool is_behind_empty) noexcept {
    return find_next<What, RE, Modifier, ResultIterator>(orig_begin, begin, end,
                                                         is_behind_empty);
  }
};

/// Calls that give a Range, or an iterator, over what calls of Method find.
template <template <typename...> class Range, typename Method>
struct range_over {
  template <typename Modifier = singleline, typename ResultIterator = void,
            typename RE, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto exec(It begin, End end,
                                                RE) noexcept {
    return Range<It, End, regular_expression<RE, Method, Modifier>,
                 result_iterator<ResultIterator, It>>(begin, end);
  }
};

} // namespace detail

/// A match has to be the whole subject.
struct match_method : detail::find_method<detail::goal::match> {};
/// A match can lie anywhere.
struct search_method : detail::find_method<detail::goal::search> {};
/// A match has to begin where the subject begins.
struct starts_with_method : detail::find_method<detail::goal::starts_with> {};

/// All matches.
struct range_method : detail::range_over<regex_range, search_method> {};
/// Matches that follow each other without a gap.
struct tokenize_method : detail::range_over<regex_range, starts_with_method> {};
/// The pieces between the matches.
struct split_method : detail::range_over<regex_split_range, search_method> {};
/// An iterator over all matches. A call without a subject gives its end.
struct iterator_method : detail::range_over<regex_iterator, search_method> {
  using detail::range_over<regex_iterator, search_method>::exec;
  static constexpr auto exec() noexcept { return regex_end_iterator{}; }
};

/// How many matches there are.
struct count_method {
  template <typename Modifier = singleline, typename ResultIterator = void,
            typename RE, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE std::size_t exec(It begin, End end,
                                                       RE re) noexcept {
    std::size_t found = 0;
    for (auto at =
             iterator_method::exec<Modifier, ResultIterator>(begin, end, re);
         at != regex_end_iterator{}; ++at) {
      ++found;
    }
    return found;
  }
};

/// A pattern that can be called with a subject. This can be two iterators, a
/// range of characters, a string_view of any kind, or a C string.
template <typename RE, typename Method, typename Modifier>
struct regular_expression {
  constexpr regular_expression() noexcept {}
  constexpr regular_expression(RE) noexcept {}

  static constexpr auto exec() noexcept { return Method::exec(); }

  template <typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto exec(It begin, End end) noexcept {
    return Method::template exec<Modifier>(begin, end, RE{});
  }
  static constexpr NOTRE_FORCE_INLINE auto exec(const char *text) noexcept {
    return exec(text, zero_terminated_string_end_iterator());
  }
  static constexpr NOTRE_FORCE_INLINE auto exec(const wchar_t *text) noexcept {
    return exec(text, zero_terminated_string_end_iterator());
  }
  static constexpr NOTRE_FORCE_INLINE auto
  exec(std::string_view text) noexcept {
    return exec(text.begin(), text.end());
  }
  static constexpr NOTRE_FORCE_INLINE auto
  exec(std::wstring_view text) noexcept {
    return exec(text.begin(), text.end());
  }
#ifdef NOTRE_ENABLE_UTF8_RANGE
  static constexpr NOTRE_FORCE_INLINE auto
  exec(std::u8string_view text) noexcept {
    const utf8_range all(text);
    return exec_with_result_iterator<const char8_t *>(all.begin(), all.end());
  }
#endif
  static constexpr NOTRE_FORCE_INLINE auto
  exec(std::u16string_view text) noexcept {
    return exec(text.begin(), text.end());
  }
  static constexpr NOTRE_FORCE_INLINE auto
  exec(std::u32string_view text) noexcept {
    return exec(text.begin(), text.end());
  }
  template <typename Range,
            typename = std::enable_if_t<
                detail::has_begin_and_end<std::remove_reference_t<Range>>>>
  static constexpr NOTRE_FORCE_INLINE auto exec(Range &&range) noexcept {
#ifdef NOTRE_ENABLE_UTF8_RANGE
    if constexpr (detail::has_utf8<Range>) {
      return exec(std::u8string_view(std::data(range), std::size(range)));
    } else {
      return exec(std::begin(range), std::end(range));
    }
#else
    return exec(std::begin(range), std::end(range));
#endif
  }

  /// The same as exec().
  template <typename... Args>
  constexpr NOTRE_FORCE_INLINE auto operator()(Args &&...args) const noexcept {
    return exec(std::forward<Args>(args)...);
  }
  /// The same as exec(), with the name that pattern matching wants.
  template <typename... Args>
  constexpr NOTRE_FORCE_INLINE auto try_extract(Args &&...args) const noexcept {
    return exec(std::forward<Args>(args)...);
  }

  /// Gives a result with other iterators than those of the subject.
  template <typename ResultIterator, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto
  exec_with_result_iterator(It orig_begin, It begin, End end) noexcept {
    return Method::template exec<Modifier, ResultIterator>(orig_begin, begin,
                                                           end, RE{});
  }
  template <typename ResultIterator, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto
  exec_with_result_iterator(It begin, End end) noexcept {
    return Method::template exec<Modifier, ResultIterator>(begin, end, RE{});
  }

  /// Looks for the match behind another one.
  template <typename ResultIterator, typename It, typename End>
  static constexpr NOTRE_FORCE_INLINE auto
  next(It orig_begin, It begin, End end, bool is_behind_empty) noexcept {
    return Method::template next<Modifier, ResultIterator, RE>(
        orig_begin, begin, end, is_behind_empty);
  }

  /// Calls this with each subject of a range.
  template <typename Range>
  static constexpr NOTRE_FORCE_INLINE auto multi_exec(Range &&range) noexcept {
    return multi_subject_range<Range, regular_expression>{
        std::forward<Range>(range),
    };
  }

  // Every pattern can do what the functions with these names do, whatever its
  // own method is.

private:
  template <typename Other, typename Lines = singleline>
  using with = regular_expression<RE, Other, Lines>;

public:
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto match(Args &&...args) noexcept {
    return with<match_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto search(Args &&...args) noexcept {
    return with<search_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  starts_with(Args &&...args) noexcept {
    return with<starts_with_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto range(Args &&...args) noexcept {
    return with<range_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto count(Args &&...args) noexcept {
    return with<count_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto split(Args &&...args) noexcept {
    return with<split_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto tokenize(Args &&...args) noexcept {
    return with<tokenize_method>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto iterator(Args &&...args) noexcept {
    return with<iterator_method>::exec(std::forward<Args>(args)...);
  }

  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_match(Args &&...args) noexcept {
    return with<match_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_search(Args &&...args) noexcept {
    return with<search_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_starts_with(Args &&...args) noexcept {
    return with<starts_with_method, multiline>::exec(
        std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_range(Args &&...args) noexcept {
    return with<range_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_count(Args &&...args) noexcept {
    return with<count_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_split(Args &&...args) noexcept {
    return with<split_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_tokenize(Args &&...args) noexcept {
    return with<tokenize_method, multiline>::exec(std::forward<Args>(args)...);
  }
  template <typename... Args>
  static constexpr NOTRE_FORCE_INLINE auto
  multiline_iterator(Args &&...args) noexcept {
    return with<iterator_method, multiline>::exec(std::forward<Args>(args)...);
  }
};

template <typename RE> regular_expression(RE) -> regular_expression<RE>;

/// Pipes a subject into a pattern that gives a range, as text | split<",">, or
/// that counts.
template <typename Range, typename RE, typename Modifier>
constexpr auto
operator|(Range &&range,
          regular_expression<RE, range_method, Modifier> re) noexcept {
  return re.exec(std::forward<Range>(range));
}
template <typename Range, typename RE, typename Modifier>
constexpr auto
operator|(Range &&range,
          regular_expression<RE, tokenize_method, Modifier> re) noexcept {
  return re.exec(std::forward<Range>(range));
}
template <typename Range, typename RE, typename Modifier>
constexpr auto
operator|(Range &&range,
          regular_expression<RE, split_method, Modifier> re) noexcept {
  return re.exec(std::forward<Range>(range));
}
template <typename Range, typename RE, typename Modifier>
constexpr auto
operator|(Range &&range,
          regular_expression<RE, count_method, Modifier> re) noexcept {
  return re.exec(std::forward<Range>(range));
}
template <typename Range, typename RE, typename Modifier>
constexpr auto operator|(
    Range &&range,
    regular_expression<RE, iterator_method, Modifier> re) noexcept = delete;

/// Pipes a range of subjects into a pattern that gives one match.
template <typename Range, typename RE, typename Method, typename Modifier>
constexpr auto operator|(Range &&range,
                         regular_expression<RE, Method, Modifier> re) noexcept {
  return re.multi_exec(std::forward<Range>(range));
}

} // namespace notre

#endif
