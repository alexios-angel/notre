#ifndef NOTRE_HPP
#define NOTRE_HPP

// Without a flag, Visual Studio and GCC 9 and 10 take C++14. One error says
// more than a thousand, so there is nothing else to read then.
#if __cplusplus < 201703L && !(defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
#error "notre needs a newer C++: add -std=c++20, or /std:c++20 in Visual Studio"
#else

// A global name of the user may be the same as one inside of a function here.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4459)
#endif

#include "notre/debug.hpp"
#include "notre/diagnostics.hpp"
#include "notre/functions.hpp"
#include "notre/literals.hpp"
#include "notre/operators.hpp"

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#endif
#endif
