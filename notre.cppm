module;
// `import std` brings no macros: not INT_MAX, and not those that say what the
// standard library has.
#include <cfloat>
#include <climits>
#include <version>
#if defined(_M_X64) && !defined(NOTRE_NO_SIMD)
#include <emmintrin.h>
#endif

export module notre;
import std;

#define NOTRE_IN_A_MODULE
#define CTLL_IN_A_MODULE
#define UNICODE_DB_IN_A_MODULE

using std::int16_t;
using std::int32_t;
using std::int64_t;
using std::int8_t;
using std::size_t;
using std::uint16_t;
using std::uint32_t;
using std::uint64_t;
using std::uint8_t;

#include "notre-format.hpp"
#include "unicode-db.hpp"
