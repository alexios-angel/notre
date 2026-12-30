#include "check.hpp"
#include "places.hpp"
#include <notre.hpp>

#if NOTRE_CNTTP_COMPILER_CHECK

#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <string>
#include <string_view>
#include <utility>

// When the test runs, code that is made for the pattern looks for it. There is
// other code for each way through a pattern. The answers are those of PCRE2.

template <ctll::fixed_string Pattern, typename Text>
constexpr places find_in(const Text &in) {
  const auto found = notre::search<Pattern>(in);
  const auto count = [&](auto end) { return std::distance(in.begin(), end); };
  const auto add = [&](places &all, const auto &group) {
    const bool is_set = static_cast<bool>(group);
    all.add(is_set, is_set ? count(group.begin()) : 0,
            is_set ? count(group.end()) : 0);
  };
  places all{};
  if (found) {
    [&]<size_t... Is>(std::index_sequence<Is...>) {
      (add(all, found.template get<Is>()), ...);
    }(std::make_index_sequence<found.count()>());
  }
  return all;
}

template <ctll::fixed_string Pattern>
constexpr places find(std::string_view in) {
  return find_in<Pattern>(in);
}

// one way through: the next character decides, or nothing behind can fail
CHECK(find<"abc">("xxabc") == "2,5");
CHECK(find<"[a-z]+[0-9]">("ab1") == "0,3");
CHECK(find<"[a-z]+[0-9]">("abc") == "");
CHECK(find<"[a-z]*[0-9]{2}">("abc12") == "0,5");
CHECK(find<"(\\w+) (\\w+)">("hello world") == "0,11 0,5 6,11");
CHECK(find<"([a-z]+)|([0-9]+)">("--12") == "2,4 - 2,4");
CHECK(find<"a|ab|abc">("abc") == "0,1");
CHECK(find<"(?:ab|cd)+">("abcdabx") == "0,6");
CHECK(find<"(?:cd|c)d?">("cd") == "0,2");
CHECK(find<"x(?:a|b|)c">("xc") == "0,2");
CHECK(find<"x(?:a||b)c">("xbc") == "0,3");
CHECK(find<"(?:|a)c">("ac") == "0,2");
CHECK(find<"(?:|a)c">("c") == "0,1");
CHECK(find<"(?>|a)b">("ab") == "1,2");
CHECK(find<"(ab|)ab">("ab") == "0,2 0,0");
CHECK(find<"(a|b){3}">("aabb") == "0,3 2,3");
CHECK(find<"(?:(a)|(b)){2,3}">("abba") == "0,3 0,1 2,3");
CHECK(find<"(?:a|ab){2,}">("aba") == "0,3");
CHECK(find<"(?:a|ab){2,}?">("ababa") == "0,3");
CHECK(find<"a{2,4}?">("aaaa") == "0,2");
CHECK(find<"(?:ab){1,3}?">("abab") == "0,2");
CHECK(find<"(?:ab){2,}">("abxabab") == "3,7");
CHECK(find<"(a|b){3}">("abxaab") == "3,6 5,6");

// several ways, and the first one counts
CHECK(find<"(?:a|ab)(?:c|bcd)">("abcd") == "0,4");
CHECK(find<"(a|ab)(c|bcd)(d*)$">("abcd") == "0,4 0,1 1,4 4,4");
CHECK(find<"(?>a|ab)c">("abc") == "");
CHECK(find<"(?>(a|ab)c)d">("abcd") == "0,4 0,2");
CHECK(find<"(?:a|ab|b)+-">("aabb-") == "0,5");
CHECK(find<"((a|aa)a?)-\\2b">("aa-aab") == "0,6 0,2 0,2");
CHECK(find<"(?:(?>(\\1c|b)d))+">("bdbcd") == "0,5 2,4");

// a few characters decide, or don't
CHECK(find<"(?:25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)\\.">("249.5") == "0,4");
CHECK(find<"(GET|POST|PUT|PATCH) x">("PUT x") == "0,5 0,3");
CHECK(find<"(?:/\\w+)+/?x$">("/ab/cd/x") == "0,8");
CHECK(find<"(?:ab|abc)d">("abcd") == "0,4");
CHECK(find<"(?:ab\\z|a)b\\z">("ab") == "0,2");
CHECK(find<"(?:abc|a)b">("abcd") == "0,2");
CHECK(find<"(?:ab|a|b){2}x">("abx") == "0,3");
CHECK(find<"(b)(?:abc|a\\1)c">("babc") == "0,4 0,1");
CHECK(find<"(?=(?:abd|a)b)abd">("abd") == "0,3");
CHECK(find<"(?:(?:ab|a)|c)b">("ab") == "0,2");
CHECK(find<"(?:abc|ax?b)c">("abc") == "0,3");
CHECK(find<"(?:abc|a(?:x|)b)c">("abc") == "0,3");
CHECK(find<"(?i)(?:AB|a)b">("ab") == "0,2");
CHECK(find<"(?:(?:ab|a|b){1,2}|c(?:ab|a))b">("ab") == "0,2");
CHECK(find<"(?:x|a*?a)b">("aab") == "0,3");
CHECK(find<"(?:ab|a|x*?x)b">("xxb") == "0,3");

// characters go back one by one
CHECK(find<"[a-z]+ing">("singing") == "0,7");
CHECK(find<"[a-z]+ing">("king") == "0,4");
CHECK(find<"[a-z]{2,4}e">("abcdefe") == "0,5");
CHECK(find<"[a-z]{2,4}e">("ae") == "");
CHECK(find<".*(\\d\\d)">("a1b22c3") == "0,5 3,5");
CHECK(find<"(.*)(.+)">("abc") == "0,3 0,2 2,3");
CHECK(find<"(\\w+)(\\w{2})">("abcde") == "0,5 0,3 3,5");
CHECK(find<"\\w+\\d*x">("ab12") == "");
CHECK(find<"a+b?a">("aaa") == "0,3");

// rounds go back one by one
CHECK(find<"(?:ab)*abc">("ababababababababababababc") == "0,25");
CHECK(find<"(?:ab)*abc">("ababababababababababababd") == "");
CHECK(find<"(?:ab)*(?:ab){10}c">("ababababababababababababc") == "0,25");
CHECK(find<"(?:[ab]a?){2}x">("aax") == "0,3");
CHECK(find<"(?:a\\d?)+a1">("a1aa1a") == "0,5");
CHECK(find<"(a|b)*bab">("abababb") == "0,6 2,3");
CHECK(find<"(?:(a)|b)*ab">("abbab") == "0,5 0,1");
CHECK(find<"(?:ab){1,3}ab">("abababab") == "0,8");
CHECK(find<"(?:ab){2,3}ab">("abab") == "");
CHECK(find<"(?:(\\w)-)+\\w-x">("a-b-c-x") == "0,7 2,3");

// what a loop gives back, the loop around it would only take again
CHECK(find<"\"(?:[^\"\\\\]+|\\\\.)*\"">("x\"ab\\\"c\"d") == "1,8");
CHECK(find<"\"(?:[^\"\\\\]+|\\\\.)*\"">("\"ab\\\"c") == "");
CHECK(find<"(a+)+b">("aaac aab") == "5,8 5,7");
CHECK(find<"(?:(\\w)+,?)+;">("ab,c;") == "0,5 3,4");
CHECK(find<"(?:(?:ab)+|c)*d">("ababcabd") == "0,8");
CHECK(find<"(?:a+(?=a)|b)+c">("aabc") == "2,4");
CHECK(find<"(?:[A-Z][a-z]+ ?){2,}">("a New York x") == "2,11");
CHECK(find<"(?:[A-Z][a-z]+ ?){2,}">("a New york X") == "");
CHECK(find<"(?>(?:[A-Z][a-z]+ ?){2,})x">("Ab Cdx") == "");

// but not when something else wants it, when rounds are counted, or when it
// matters what a group has
CHECK(find<"(?:ax|a+)+;">("aax;") == "0,4");
CHECK(find<"(?:ba+|ac)+;">("baac;") == "0,5");
CHECK(find<"(?:(?:bx|cx|dx|ex|fx|gx|hx|ix|jx|kx|lx|mx|ax)a+)+;">("bxaaxa;") ==
      "0,7");
CHECK(find<"(?:a{2,}|b){2,}+">("aaaa") == "0,4");
CHECK(find<"(?:([a-z]+)|-)+;\\1">("abb;b") == "0,5 2,3");

// lazy loops take one round more each time
CHECK(find<"a+?b">("xaaab") == "1,5");
CHECK(find<"(\\w+?)(\\d*)x">("ab12x") == "0,5 0,2 2,4");
CHECK(find<"(?:ab)*?abc">("ababc") == "0,5");
CHECK(find<"(){0,1}?a">("a") == "0,1 -");
CHECK(find<"(a{2,4}?)(a*)b">("aaaaaab") == "0,7 0,2 2,6");
CHECK(find<"(a|b)*?bb">("ababb") == "0,5 2,3");
CHECK(find<"(a|b){2,}?a">("abba") == "0,4 2,3");

// one round or none
CHECK(find<"a?ab">("ab") == "0,2");
CHECK(find<"a?ab">("aab") == "0,3");
CHECK(find<"(ab)?abc">("abc") == "0,3 -");
CHECK(find<"(ab)??abc">("ababc") == "0,5 0,2");
CHECK(find<"(a{0,1}?)(a?)b">("ab") == "0,2 0,0 0,1");
CHECK(find<"(a?)(ab)?b">("ab") == "0,2 0,1 -");
CHECK(find<"(?:(a)?b)?c">("ac") == "1,2 -");

// what the first loop gives back, the second one would only take again
CHECK(find<"[0-9]+\\.?[0-9]*(x?)">("x12.34x") == "1,7 6,7");
CHECK(find<"[0-9]+\\.?[0-9]*$">("12.x34") == "4,6");
CHECK(find<"[0-9]+\\.?[0-9]*x">("12.3412x") == "0,8");
CHECK(find<"[0-9]{1,2}(?:a|b)*[0-9]{0,2}$">("12345ab678") == "7,10");
CHECK(find<"[0-9]+[a-z0-9]*-">("12ab-") == "0,5");
CHECK(find<"\\s*,?\\s*(,?)">("  , ,") == "0,5 4,5");

// and here it would not
CHECK(find<"^[0-9]+?x?[0-9]*(x?)$">("12x") == "0,3 2,3");
CHECK(find<"[0-9]+\\.?[0-9]+x">("12x") == "0,3");
CHECK(find<"[0-9]+(?:1x)?[0-9]*$">("21x3") == "0,4");
CHECK(find<"[0-9]+\\.?[0-9]*5x">("125x") == "0,4");
CHECK(find<"[0-9]+(1x)?[0-9]*$">("21x3") == "0,4 1,3");
CHECK(find<"[0-9]+\\.?([0-9]*)x\\1">("12x2") == "0,3 2,2");
CHECK(find<"[0-9]{1,2}[0-9a-z]{0,2}+[ab]">("12abx") == "0,4");
CHECK(find<"[0-9]+(?:,[0-9])*+[0-9]*,3-">("12,3-") == "0,5");

// atomic groups and possessive loops keep what they took
CHECK(find<"(?>a+)ab">("aaab") == "");
CHECK(find<"a++b">("aaab") == "0,4");
CHECK(find<"[ab]*+b">("abab") == "");
CHECK(find<"(?:a|ab)?+b">("ab") == "0,2");
CHECK(find<"(?>(a+)|b)*c">("aabac") == "0,5 3,4");

// looks
CHECK(find<"(?=ab)\\w+">("aabb") == "1,4");
CHECK(find<"(?!ab)\\w+">("abab") == "1,4");
CHECK(find<"(?=(a+))a*b\\1">("aabaa") == "0,5 0,2");
CHECK(find<"(?=(a|ab)c)\\w+">("abc") == "0,3 0,2");
CHECK(find<"(?!(a|ab)c)\\w+">("abc") == "1,3 -");
CHECK(find<"(?<=a)b">("cbab") == "3,4");
CHECK(find<"(?<!a)b">("abcb") == "3,4");
CHECK(find<"(?<=ab|c)d">("adabd") == "4,5");
CHECK(find<"(?<=(\\w))\\d">("a1") == "1,2 0,1");
CHECK(find<"(?<!\\w)b\\w*">("ab bc") == "3,5");
CHECK(find<"(?<=(ab)|(c))">("xab") == "3,3 1,3 -");
CHECK(find<"(?<=a|bc)">("xbc") == "3,3");
CHECK(find<".*+(?<=cd|ab)">("xcd") == "0,3");
CHECK(find<"(?<!ab|cd)$">("cab") == "");
CHECK(find<"(?<!ab|cd)$">("cabx") == "4,4");
CHECK(find<"(?<=x(?:ab|a[bc])c)">("xacc") == "4,4");
CHECK(find<"x(?=\\d$)">("x12x3") == "3,4");

// places
CHECK(find<"^ab">("abab") == "0,2");
CHECK(find<"b$">("bab") == "2,3");
CHECK(find<"\\Aab|b\\z">("bab") == "2,3");
CHECK(find<"b\\Z">("ab\n") == "1,2");
CHECK(find<"[a\\n]*?\\Z">("a\n") == "0,1"); // before the last line end
CHECK(find<"\\bab\\b">("cab ab") == "4,6");
CHECK(find<"\\Bab">("ab cab") == "4,6");
CHECK(find<"\\b">("ab") == "0,0");
CHECK(find<"$">("ab") == "2,2");
CHECK(find<"^">("ab") == "0,0");

// the text of a group again
CHECK(find<"(a+)-\\1">("aa-aaa") == "0,5 0,2");
CHECK(find<"(\\w)\\1">("abccd") == "2,4 2,3");
CHECK(find<"(?i)(ab)-\\1">("aB-Ab") == "0,5 0,2");
CHECK(find<"(a)?\\1b">("b") == "");
CHECK(find<"(?:(a)|b)\\1">("aba") == "");
CHECK(find<"(?:(a)b|a(c))">("ac") == "0,2 - 1,2");
CHECK(find<"(?:(a)b)*ac">("abac") == "0,4 0,1");
CHECK(find<"(?:(a)b|a)c">("ac") == "0,2 -");
CHECK(find<"(a|ab)-\\1c">("ab-abc") == "0,6 0,2");

// upper and lower case
CHECK(find<"(?i)abc">("xABc") == "1,4");
CHECK(find<"(?i)[a-c]+d">("AbCD") == "0,4");
CHECK(find<"a(?i)b(?c)c">("aBC") == "");
CHECK(find<"[[:upper:]]+">("abCD") == "2,4");
CHECK(find<"(?i)k+">("Kk") == "0,2");

// sets of many kinds of characters
CHECK(find<"[^\"\\\\]+">("ab, c\\\\d") == "0,5");
CHECK(find<"[\\w.+-]+@">("a.b+c-d@e") == "0,8");
CHECK(find<"[^\\w\\s]+">("ab !?") == "3,5");
CHECK(find<"[!-~]+">(" a~ b") == "1,3");
CHECK(find<"[aeiou]+">("xyzaeiouxyz") == "3,8");
CHECK(find<"[acegikmoqsuwy02468!#%')+/;=?]+">("bdacegikmoqsuwy02468!#%b") ==
      "2,23");
CHECK(find<"[\\x80-\\xFF]+">("ab") == "");
CHECK(find<"[\\s\\S]+">("a\tb") == "0,3");

// other kinds of text: the characters behind each other, and wide ones
template <ctll::fixed_string Pattern> places find_in_list(std::string_view in) {
  return find_in<Pattern>(std::list<char>(in.begin(), in.end()));
}

TEST(Compiled, CharactersBehindEachOther) {
  EXPECT_EQ(find_in_list<"(\\w+) (\\w+)">("hello world"), "0,11 0,5 6,11");
  EXPECT_EQ(find_in_list<"[a-z]{2,4}e">("abcdefe"), "0,5");
  EXPECT_EQ(find_in_list<"(?:ab)*abc">("abababd ababc"), "8,13");
  EXPECT_EQ(find_in_list<"(?<=ab|c)d\\b">("adabd"), "4,5");
  EXPECT_EQ(find_in_list<"[^\"\\\\]+">("\"ab, cd"), "1,7");
  EXPECT_EQ(find_in_list<"(a|b)\\1{2}$">("ababbb"), "3,6 3,4");
  EXPECT_EQ(find_in_list<"(\\d+|(?1)\\+\\d+);">("1+23+4+5;"), "0,9 0,8");
  EXPECT_EQ(find_in_list<"a\\Kb">("ab, cd"), "1,2");
}

CHECK(find_in<"[^a-z]+">(std::u32string_view(U"ab\u00E9\u8A9E-c")) == "2,5");
CHECK(find_in<U"[\u0100-\uFFFF]+">(
          std::u32string_view(U"a\u00E9\u8A9E\u0101")) == "2,4");
CHECK(find_in<"\\w+">(std::u32string_view(U"\u8A9Eab\u00E9")) == "1,3");
CHECK(find_in<".{2}\\W">(std::u32string_view(U"\u8A9Eab\u8A9E")) == "1,4");
CHECK(find_in<"(\\D)\\1">(std::u16string_view(u"1\u8A9E\u8A9E")) == "1,3 1,2");

#endif
