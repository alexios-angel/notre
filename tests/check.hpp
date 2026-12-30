#ifndef NOTRE_TESTS_CHECK_HPP
#define NOTRE_TESTS_CHECK_HPP

#include <string_view>

/// What a CHECK(...) states has to be true twice: while the test compiles, and
/// again when it runs, because notre goes other ways then.
namespace check {

/// Hands a statement to GoogleTest, as a test that is named after its file and
/// line. What only runs is better written as a TEST. This header doesn't
/// include GoogleTest, which takes longer to read than most tests to compile.
struct statement {
  statement(const char *file, int line, const char *text, bool (*holds)());
};

/// As ==, which MSVC 14.29 works out wrongly for bytes from 0x80 on while it
/// compiles.
constexpr bool is_same_text(std::string_view one, std::string_view other) {
  while (!one.empty() && !other.empty() && one[0] == other[0]) {
    one.remove_prefix(1);
    other.remove_prefix(1);
  }
  return one.empty() && other.empty();
}

} // namespace check

#define CHECK_JOIN(a, b) a##b
#define CHECK_NAME(line) CHECK_JOIN(statement_, line)

/// Only when the test runs, for a file that can't include GoogleTest.
#define CHECK_RUNNING(...)                                                     \
  static const check::statement CHECK_NAME(__LINE__) {                         \
    __FILE__, __LINE__, #__VA_ARGS__,                                          \
        [] { return static_cast<bool>(__VA_ARGS__); }                          \
  }

/// While compiling and when the test runs.
#define CHECK(...)                                                             \
  static_assert(__VA_ARGS__);                                                  \
  CHECK_RUNNING(__VA_ARGS__)

/// Whether a pattern matches a subject, written so that C++17 takes it too.
#define PATTERN_NAME(line) CHECK_JOIN(pattern_, line)
#define MATCHES(pattern, subject)                                              \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(notre::re<PATTERN_NAME(__LINE__)>().match(subject))
#define DIFFERS(pattern, subject)                                              \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(!notre::re<PATTERN_NAME(__LINE__)>().match(subject))

/// A text of these units. In u8"\xC4" they would be characters for MSVC.
#if __cpp_char8_t
template <int... Units>
inline constexpr char8_t utf8_units[sizeof...(Units) + 1]{
    static_cast<char8_t>(Units)...};
#endif

#endif
