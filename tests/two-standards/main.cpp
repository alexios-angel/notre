// A program may have files of C++17 and of C++20. The linker keeps one copy of
// each function, so types that differ need different names.
#include "part.hpp"

#include <string>

#include "../check.hpp"

static const std::string text =
    std::string(200, '(') + "x" + std::string(200, ')');

CHECK_RUNNING(size_of_match<17>(text) == text.size());
CHECK_RUNNING(size_of_match<20>(text) == text.size());

static bool differs_in_name_too() {
  const layout one = layout_of_registers<17>();
  const layout other = layout_of_registers<20>();
  return one.size == other.size || one.name != other.name;
}

CHECK_RUNNING(differs_in_name_too());
