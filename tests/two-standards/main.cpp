// A program may have files of C++17 and of C++20. The linker keeps one copy of
// each function, so types that differ need different names.
#include "part.hpp"

#include <gtest/gtest.h>
#include <string>

static const std::string text =
    std::string(200, '(') + "x" + std::string(200, ')');

TEST(TwoStandards, Matches) {
  EXPECT_EQ(size_of_match<17>(text), text.size());
  EXPECT_EQ(size_of_match<20>(text), text.size());
}

TEST(TwoStandards, DiffersInName) {
  const layout one = layout_of_registers<17>();
  const layout other = layout_of_registers<20>();
  if (one.size != other.size) {
    EXPECT_NE(one.name, other.name);
  }
}
