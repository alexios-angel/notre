// Other headers define macros with short names. notre may use none of them.
#ifdef _WIN32
#include <windows.h> // with min and max
#endif

// All that notre includes comes first, for that isn't its own.
#include <algorithm>
#include <array>
#include <charconv>
#include <climits>
#if __has_include(<concepts>)
#include <concepts>
#endif
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

// windows.h
#undef min
#undef max
#undef small
#undef interface
#undef near
#undef far
#undef hyper
#undef pascal
#undef cdecl
#define min(a, b) a macro
#define max(a, b) a macro
#define small a macro
#define interface a macro
#define near a macro
#define far a macro
#define hyper a macro
#define pascal a macro
#define cdecl a macro

// Qt
#define emit a macro
#define signals a macro
#define slots a macro
#define foreach a macro
#define forever a macro

// AssertMacros.h of macOS
#define check(x) a macro
#define verify(x) a macro
#define require(x, y) a macro

// X.h, and what GCC defines by itself with GNU extensions
#define None a macro
#define Bool a macro
#define Status a macro
#define Success a macro
#define Always a macro
#undef unix
#undef linux
#define unix a macro
#define linux a macro
#define major(x) a macro
#define minor(x) a macro

#include <notre-unicode.hpp>
#include <notre.hpp>

#include "check.hpp"

static constexpr ctll::fixed_string pattern = "(?<word>\\w+)|[^\\x{a}]\\p{L}";

CHECK(notre::match<pattern>("word"));
CHECK(!notre::match<pattern>("two words"));
