// A program that has notre from the module, and includes nothing.
import std;
import notre;

int main() {
  const auto found = notre::search<"room (\\d+)">("in room 42");
  constexpr bool is_word = notre::match<"\\p{L}+">(u8"\u00e9t\u00e9");
  return is_word && found.get<1>().to_number() == 42 ? 0 : 1;
}
