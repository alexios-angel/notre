#include <notre.hpp>

#include <gtest/gtest.h>
#include <list>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"

// Patterns as objects, what is made of them, and what they can be called with.

using namespace std::string_view_literals;

static constexpr ctll::fixed_string word = "([a-z]+)";
static constexpr ctll::fixed_string number = "[0-9]+";
static constexpr ctll::fixed_string lines = "^b$";

constexpr auto a_word = notre::re<word>();
constexpr auto a_line = notre::re<lines>();

CHECK(a_word.match("ab"));
CHECK(a_word.search("12 ab") == "ab");
CHECK(a_word.starts_with("ab 12") == "ab");
CHECK(!a_word.starts_with("12 ab"));
CHECK(*a_word.range("12 ab cd").begin() == "ab");
CHECK(a_word.count("12 ab cd") == 2);
CHECK(*a_word.split("12 ab cd").begin() == "12 ");
CHECK(*a_word.tokenize("ab12").begin() == "ab");
CHECK(*a_word.iterator("12 ab") == "ab");
CHECK(a_word.iterator("12") == a_word.iterator());

CHECK(!a_line.search("a\nb"));
CHECK(a_line.multiline_match("b"));
CHECK(a_line.multiline_search("a\nb"));
CHECK(!a_line.multiline_starts_with("a\nb"));
CHECK(*a_line.multiline_range("a\nb").begin() == "b");
CHECK(a_line.multiline_count("a\nb\nb") == 2);
CHECK(*a_line.multiline_split("a\nb\nc").begin() == "a\n");
CHECK(*a_line.multiline_tokenize("b\nb").begin() == "b");
CHECK(*a_line.multiline_iterator("a\nb") == "b");

// The functions are such objects, too.
CHECK(notre::search<word>.try_extract("12 ab") == "ab");
CHECK(notre::search<word>.exec("12 ab") == "ab");
CHECK(notre::regular_expression(a_word).match("ab"));
CHECK(notre::re<word, notre::search_method>()("12 ab") == "ab");

// Everything that can be a subject.
constexpr std::string_view subject = "12 ab";
CHECK(notre::search<word>("12 ab") == "ab");
CHECK(notre::search<word>(L"12 ab") == L"ab"sv);
CHECK(notre::search<word>(L"12 ab"sv) == L"ab"sv);
CHECK(notre::search<word>(u"12 ab"sv) == u"ab"sv);
CHECK(notre::search<word>(U"12 ab"sv) == U"ab"sv);
CHECK(notre::search<word>(subject.begin(), subject.end()) == "ab");
CHECK(notre::search<word>(subject.begin(), subject.begin() + 2) == false);

// A search can begin in the middle, and a look back sees what comes before.
static constexpr ctll::fixed_string behind_a = "(?<=a)b";
constexpr const char *middle = "ab";
CHECK(notre::search<behind_a>.exec_with_result_iterator<const char *>(
    middle, middle + 1, middle + 2));
CHECK(!notre::search<behind_a>(middle + 1));

TEST(Objects, SearchesContainers) {
  EXPECT_EQ(notre::search<word>(std::string(subject)), "ab");
  EXPECT_EQ(notre::search<word>(std::list<char>{'1', 'a'}).get<1>().size(), 1U);
  EXPECT_TRUE(notre::search<word>(std::vector<char>{'1', 'a'}));
}

// Two patterns make another one, even where the operators have other meanings.
namespace elsewhere {

struct other {};
[[maybe_unused]] constexpr other operator|(other, other) { return {}; }
[[maybe_unused]] constexpr other operator>>(other, other) { return {}; }

constexpr auto either = notre::re<word>() | notre::re<number>();
constexpr auto both = notre::re<number>() >> notre::re<word>();

} // namespace elsewhere

CHECK(elsewhere::either.match("ab").get<1>() == "ab");
CHECK(elsewhere::either.match("12"));
CHECK(!elsewhere::either.match("12ab"));
CHECK(elsewhere::both.match("12ab").get<1>() == "ab");
CHECK(!elsewhere::both.match("ab12"));

// Of two that match, the first one wins.
static constexpr ctll::fixed_string one_letter = "[a-z]";
CHECK((notre::re<one_letter>() | a_word).starts_with("ab") == "a");
CHECK((a_word | notre::re<one_letter>()).starts_with("ab") == "ab");

// A round of a loop may take nothing, and then it is the last one. In CTRE's
// types it may not, and in what is made of both each keeps its own rule.
static constexpr ctll::fixed_string nothing_or_a = "(?:|a)++";
constexpr auto from_text = notre::re<nothing_or_a>();
constexpr auto from_type = notre::regular_expression<notre::possessive_plus<
    notre::select<notre::empty, notre::character<'a'>>>>();
CHECK(from_text.match("") && !from_text.match("aa"));
CHECK(from_type.match("aa") && !from_type.match(""));
CHECK((from_text >> from_text).match(""));
CHECK((from_text >> from_type).match("aa"));

// The names of groups can be compared.
CHECK(notre::id<'a', 'b'>() == notre::id<'a', 'b'>());
CHECK(!(notre::id<'a', 'b'>() == notre::id<'a', 'c'>()));
CHECK(!(notre::id<'a'>() == 'a'));
CHECK(!('a' == notre::id<'a'>()));

#ifdef NOTRE_ENABLE_LITERALS

using namespace notre::literals;
using namespace notre::test_literals;

CHECK("[a-z]+"_notre.match("ab"));
CHECK("a|b"_notre_test && "a|b"_notre_syntax);
CHECK(!"(a"_notre_test && !"(a"_notre_syntax);
CHECK("\\1"_notre_test && !"\\1"_notre_syntax);
CHECK(
    std::is_same_v<decltype("a"_notre_gen), ctll::list<notre::character<'a'>>>);
#if !NOTRE_CNTTP_COMPILER_CHECK
CHECK("no"_notre_id == notre::id<'n', 'o'>());
#endif

#endif
