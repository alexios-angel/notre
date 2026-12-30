// A program can have files that were compiled with different flags. This one is
// in its program twice, once for more sets of instructions. What the two do
// differently may not have the same name, because the linker would keep only
// one of them.

#include <notre.hpp>
#include <string>
#include <typeinfo>
#include <vector>

#ifndef __AVX2__ // where its functions would need this, too
#include <gmock/gmock.h>
#endif

using name_list = std::vector<std::string>;
name_list get_names_with_more();

namespace {

template <auto Function> struct function {};

constexpr ctll::fixed_string pattern = "a";

template <typename... Types> name_list get_names() {
  return {typeid(Types).name()...};
}

name_list get_all() {
  using namespace notre::detail;
  return get_names<decltype(notre::re<pattern>()), byte_test<1, 2, 3, 4>,
                   failures, memory<int, 4>, needle_set<1, 1, test_kind::byte>,
                   registers<const char *>, state<const char *, 1>,
                   subject<const char *, const char *>, function<&copy_few>,
                   function<&is_in_class>, function<&is_in_item>,
                   function<&is_in_set>, function<&names>,
                   function<&ranges_of>>();
}

} // namespace

#ifdef __AVX2__
name_list get_names_with_more() { return get_all(); }
#else
TEST(Flags, ChangeEveryName) {
  EXPECT_THAT(get_all(),
              testing::Pointwise(testing::Ne(), get_names_with_more()));
}
#endif
