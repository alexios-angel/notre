// A program that has notre from the module, and includes nothing.
import std;
import notre;

int main() {
  const auto found = notre::search<"room (\\d+)">("in room 42");
  constexpr bool is_word = notre::match<"\\p{L}+">(u8"\u00e9t\u00e9");
  const bool is_formatted = std::format("{:>3}", found.get<1>()) == " 42";
  return is_word && is_formatted && found.get<1>().to_number() == 42 ? 0 : 1;
}
