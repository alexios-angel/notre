#include "check.hpp"
#include <ctll/fixed_string.hpp>
#include <ostream>

static constexpr auto Pattern =
    ctll::fixed_string{LR"(^\s*(\d+)\s+:(\S):$(\S+?)$(\S+?)$(\S+))"};

CHECK(Pattern.size() == 38);

// ordinary string is taken as array of bytes
#ifdef NOTRE_STRING_IS_UTF8
CHECK(ctll::fixed_string("ěšč").size() == 3);
CHECK(ctll::fixed_string("😍").size() == 1);
CHECK(ctll::fixed_string("😍")[0] == L'😍');
#else
CHECK(ctll::fixed_string("ěšč").size() == 6); // it's just a bunch of bytes
CHECK(ctll::fixed_string("😍").size() == 4);  // it's just a bunch of bytes
#endif

#if __cpp_char8_t
// u8"" is utf-8 encoded
CHECK(ctll::fixed_string(u8"ěšč").size() == 3);
CHECK(ctll::fixed_string(u8"😍").size() == 1);
CHECK(ctll::fixed_string(u8"😍")[0] == U'😍');
#endif

// u"" is utf-16
CHECK(ctll::fixed_string(u"ěšč").size() == 3);
CHECK(ctll::fixed_string(u"😍").size() == 1);
CHECK(ctll::fixed_string(u"😍").is_same_as(ctll::fixed_string(U"😍")));

// U"" is utf-32
CHECK(ctll::fixed_string(U"ěšč").size() == 3);
CHECK(ctll::fixed_string(U"😍").size() == 1);

// everything is converted into utf-32

// general purpose string API

static constexpr auto hello = ctll::fixed_string{"hello"};
static constexpr auto world = ctll::fixed_string{"world"};

// default construction gives an empty, correct string
CHECK(ctll::fixed_string<8>{}.size() == 0);
CHECK(ctll::fixed_string<8>{}.empty());
CHECK(ctll::fixed_string<8>{}.correct());

// observers
CHECK(!hello.empty());
CHECK(hello.length() == 5);
CHECK(decltype(hello)::max_size() == 5);
CHECK(decltype(hello)::capacity() == 5);
CHECK(hello.front() == U'h');
CHECK(hello.back() == U'o');
CHECK(hello.data() == hello.begin());
CHECK(hello.cend() - hello.cbegin() == 5);
CHECK(hello.view().size() == 5);

// comparison across different capacities and against literals
CHECK(hello == ctll::fixed_string{"hello"});
CHECK(hello != world);
CHECK(hello == "hello");
CHECK("hello" == hello);
CHECK(hello != "hellooo");
CHECK(hello == u"hello"); // decoded content is compared
CHECK(hello == U"hello");
CHECK(hello.compare(hello) == 0);
CHECK(hello < world);
CHECK(hello <= world);
CHECK(world > hello);
CHECK(world >= hello);
CHECK(ctll::fixed_string{"ab"} < ctll::fixed_string{"abc"});

// search
CHECK(hello.find(U'l') == 2);
CHECK(hello.find(U'l', 3) == 3);
CHECK(hello.find(U'z') == decltype(hello)::npos);
CHECK(hello.find(ctll::fixed_string{"llo"}) == 2);
CHECK(hello.find(ctll::fixed_string{"lol"}) == decltype(hello)::npos);
CHECK(hello.contains(U'e'));
CHECK(hello.contains(ctll::fixed_string{"ell"}));
CHECK(!hello.contains(ctll::fixed_string{"world"}));
CHECK(hello.starts_with(U'h'));
CHECK(hello.starts_with(ctll::fixed_string{"he"}));
CHECK(!hello.starts_with(ctll::fixed_string{"eh"}));
CHECK(hello.ends_with(U'o'));
CHECK(hello.ends_with(ctll::fixed_string{"llo"}));
CHECK(!hello.ends_with(ctll::fixed_string{"ol"}));

// concatenation
CHECK(hello + world == "helloworld");
CHECK(hello + ", " + world == "hello, world");
CHECK("<" + hello + ">" == "<hello>");
CHECK((hello + world).size() == 10);

// substring
CHECK(hello.substr<0>() == hello);
CHECK(hello.substr<1>() == "ello");
CHECK(hello.substr<1, 3>() == "ell");
CHECK(hello.substr<2, 100>() == "llo"); // count is clamped
CHECK(hello.substr<5>().empty());

// utf-32 content survives the general purpose operations
CHECK((ctll::fixed_string{u"😍"} + ctll::fixed_string{"!"}).size() == 2);
CHECK(ctll::fixed_string{u"a😍b"}.substr<1, 1>() == ctll::fixed_string{U"😍"});
CHECK(ctll::fixed_string{u"a😍b"}.find(U'😍') == 1);

// iostream interoperability (content is written as utf-8)
inline std::ostream &test_ostream_output(std::ostream &str) {
  return str << hello;
}
