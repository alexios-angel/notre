#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <string>
#include <string_view>

#include <notre.hpp>

#include "check.hpp"

// The numbers of results. While compiling notre reads them itself, and when the
// test runs std::from_chars does. Each statement here is true for both.

static constexpr auto anything = ctll::fixed_string(".*");

template <typename R, typename... Args>
constexpr R number_in(std::string_view text, Args... args) {
  return notre::match<anything>(text).template to_number<R>(args...);
}

CHECK(number_in<int>("0") == 0);
CHECK(number_in<int>("8080") == 8080);
CHECK(number_in<int>("-17") == -17);
CHECK(number_in<int>("007") == 7);
CHECK(number_in<int>("12ab") == 12);
CHECK(number_in<int>("") == 0);
CHECK(number_in<int>("-") == 0);
CHECK(number_in<int>("+5") == 0);
CHECK(number_in<int>(" 5") == 0);
CHECK(number_in<int>("--5") == 0);

// What doesn't fit is 0.
CHECK(number_in<int>("2147483647") == 2147483647);
CHECK(number_in<int>("2147483648") == 0);
CHECK(number_in<int>("-2147483648") == std::numeric_limits<int>::min());
CHECK(number_in<int>("-2147483649") == 0);
CHECK(number_in<int>("99999999999999999999999") == 0);
CHECK(number_in<unsigned>("4294967295") == 4294967295U);
CHECK(number_in<unsigned>("-1") == 0);
CHECK(number_in<signed char>("-128") == -128);
CHECK(number_in<signed char>("128") == 0);
CHECK(number_in<unsigned char>("255") == 255);
CHECK(number_in<unsigned char>("256") == 0);
CHECK(number_in<std::int64_t>("-9223372036854775808") ==
      std::numeric_limits<std::int64_t>::min());
CHECK(number_in<std::uint64_t>("18446744073709551615") ==
      std::numeric_limits<std::uint64_t>::max());
CHECK(number_in<std::uint64_t>("18446744073709551616") == 0);

// Other bases
CHECK(number_in<int>("fF", 16) == 255);
CHECK(number_in<int>("fg", 16) == 15);
CHECK(number_in<int>("-zZ", 36) == -1295);
CHECK(number_in<int>("1012", 2) == 5);
CHECK(number_in<int>("@", 36) == 0);

static constexpr auto either = ctll::fixed_string("(\\d+)|(\\w+)");

constexpr bool has_one_number(std::string_view text) {
  const auto match = notre::match<either>(text);
  return match.get<1>().to_optional_number() == 12 &&
         match.get<1>().to_optional_number<long>(8) == 10L &&
         !match.get<2>().to_optional_number();
}

CHECK(has_one_number("12"));

#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
#define HAS_FRACTIONS 1

CHECK(number_in<double>("0.1") == 0.1);
CHECK(number_in<double>("-12.5e3") == -12500.0);
CHECK(number_in<double>("3.14159265358979") == 3.14159265358979);
CHECK(number_in<double>(".5") == 0.5);
CHECK(number_in<double>("1.") == 1.0);
CHECK(number_in<double>("1.5.5") == 1.5);
CHECK(number_in<double>("1e22") == 1e22);
CHECK(number_in<double>("1E+2") == 100.0);
CHECK(number_in<double>("9007199254740991e-22") == 9007199254740991e-22);
CHECK(number_in<double>("5e") == 5.0);
CHECK(number_in<double>("5e+") == 5.0);
CHECK(number_in<double>("0e99999999999") == 0.0);
CHECK(number_in<double>("0x10") == 0.0);
CHECK(number_in<double>("") == 0.0);
CHECK(number_in<double>("-.") == 0.0);
CHECK(number_in<double>("e5") == 0.0);
CHECK(number_in<float>("0.1") == 0.1F);
CHECK(number_in<float>("3.14159265") == 3.14159265F);
CHECK(number_in<float>("16777217.0000001") == 16777218.0F);
CHECK(number_in<float>("16777216.9999999") == 16777216.0F);
CHECK(number_in<long double>("2.5") == 2.5L);
#endif

// What one step of arithmetic can't give exactly is an error while compiling.
template <typename R> constexpr bool can_read(std::string_view text) {
  R result{};
  return notre::detail::read_fraction(text, result);
}

CHECK(can_read<double>("9007199254740991e22"));
CHECK(!can_read<double>("9007199254740993"));
CHECK(!can_read<double>("1e23"));
CHECK(!can_read<double>("1e-23"));
CHECK(!can_read<double>("0.33333333333333333333"));
CHECK(!can_read<double>("inf"));
CHECK(!can_read<double>("-NaN"));
CHECK(can_read<float>("16777218"));
CHECK(!can_read<float>("16777217")); // in the middle between two floats
CHECK(can_read<float>("16777217.0000001"));

#ifdef HAS_FRACTIONS

static std::string make_number(std::mt19937 &random) {
  static constexpr std::string_view signs[]{"", "", "-", "+"};
  static constexpr std::string_view ends[]{"", "e", "e-", "e+", "x"};
  std::string text(signs[random() % 4]);
  for (auto i = random() % 12; i > 0; --i) {
    text += random() % 9 == 0 ? '.' : static_cast<char>('0' + random() % 10);
  }
  text += ends[random() % 5];
  return text + std::to_string(random() % 30);
}

template <typename R> static bool is_same_number(const std::string &text) {
  R mine{0};
  if constexpr (std::is_floating_point_v<R>) {
    if (!notre::detail::read_fraction(text, mine)) {
      return true;
    }
  } else {
    mine = notre::detail::read_whole<R>(text);
  }
  const bool is_same = mine == notre::detail::read_number<R>(text);
  if (!is_same) {
    std::printf("another number for %s\n", text.c_str());
  }
  return is_same;
}

static bool agrees_with_the_library() {
  std::mt19937 random(1);
  bool agrees = true;
  for (int i = 0; i < 300000; ++i) {
    const std::string text = make_number(random);
    agrees = is_same_number<int>(text) && is_same_number<short>(text) &&
             is_same_number<unsigned>(text) && is_same_number<float>(text) &&
             is_same_number<double>(text) && agrees;
  }
  return agrees;
}

CHECK_RUNNING(agrees_with_the_library());
#endif
