#ifndef NOTRE_TESTS_CHECK_HPP
#define NOTRE_TESTS_CHECK_HPP

/// What a test states has to be true twice: while the test compiles, and again
/// when it runs, because notre goes other ways then. A test is a file full of
/// CHECK(...); main.cpp runs what they state.
namespace check {

struct statement {
  const char *file;
  int line;
  const char *text;
  bool (*holds)();
  statement *next;

  statement(const char *in_file, int in_line, const char *as_text,
            bool (*test)());
};

} // namespace check

#define CHECK_JOIN(a, b) a##b
#define CHECK_NAME(line) CHECK_JOIN(statement_, line)

/// Only when the test runs: for what the compiler can't work out.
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
