// Finnish cardinal numbers in running text: "Vuonna 2024" -> "Vuonna kaksituhatta kaksikymmentäneljä". Without case endings.
#ifndef PUHUJA_FINNISH_NUMBERS_H_
#define PUHUJA_FINNISH_NUMBERS_H_

#include <cstdint>
#include <string>
#include <string_view>

namespace puhuja {

// 0 .. 999 999 999 999 in words; a space after the thousands and the millions.
inline std::string finnishCardinal(uint64_t n) {
  static const char* const kOnes[10] = {"", "yksi", "kaksi", "kolme", "neljä", "viisi", "kuusi", "seitsemän", "kahdeksan", "yhdeksän"};
  if (n == 0) return "nolla";
  auto below1000 = [](unsigned v) {
    std::string s;
    if (v >= 200) s += kOnes[v / 100], s += "sataa";
    else if (v >= 100) s += "sata";
    v %= 100;
    if (v > 10 && v < 20) return s + kOnes[v - 10] + "toista";
    if (v >= 20) s += kOnes[v / 10], s += "kymmentä";
    else if (v == 10) s += "kymmenen";
    if (v != 10) s += kOnes[v % 10];
    return s;
  };
  std::string out;
  auto group = [&](uint64_t size, const char* one, const char* many) {
    const unsigned v = static_cast<unsigned>(n / size % 1000);
    if (!v) return;
    if (!out.empty()) out += ' ';
    out += v == 1 ? one : below1000(v) + many;
  };
  group(1000000000ull, "miljardi", " miljardia");
  group(1000000ull, "miljoona", " miljoonaa");
  group(1000ull, "tuhat", "tuhatta");
  if (const unsigned v = static_cast<unsigned>(n % 1000)) {
    if (!out.empty()) out += ' ';
    out += below1000(v);
  }
  return out;
}

// Text in pieces of any size in, the text with its numbers in words out. A run of digits waits until what follows it is known:
// "10 000" is one number, "3,14" has a decimal part, digits after a leading 0 are read one by one.
class FinnishNumbers {
 public:
  std::string push(std::string_view text) {
    std::string out;
    for (char c : text) {
      const bool digit = c >= '0' && c <= '9';
      if (digit || (!held_.empty() && (c == ' ' || c == ',') && held_.back() != ' ' && held_.back() != ',' && held_.find(',') == std::string::npos)) {
        held_ += c;
        continue;
      }
      out += flush();
      out += c;
    }
    return out;
  }
  // What still waits, in words (at the end of the text).
  std::string flush() {
    std::string out;
    size_t i = 0;
    while (i < held_.size()) {
      if (!isDigit(i)) {
        out += held_[i++];
        continue;
      }
      std::string number;
      while (isDigit(i)) number += held_[i++];
      // groups of exactly three after one to three digits: "10 000"
      while (number[0] != '0' && (number.size() <= 3 || grouped_) && held_[i] == ' ' && isDigit(i + 1) && isDigit(i + 2) && isDigit(i + 3) && !isDigit(i + 4)) {
        number += held_.substr(i + 1, 3);
        i += 4;
        grouped_ = true;
      }
      grouped_ = false;
      if (!out.empty() && out.back() != ' ') out += ' ';
      out += words(number);
      if (i < held_.size() && held_[i] == ',' && isDigit(i + 1)) {  // 3,14: "kolme pilkku yksi neljä"
        out += " pilkku";
        for (++i; isDigit(i); ++i) out += ' ' + finnishCardinal(static_cast<uint64_t>(held_[i] - '0'));
      }
    }
    held_.clear();
    return out;
  }

 private:
  bool isDigit(size_t i) const { return i < held_.size() && held_[i] >= '0' && held_[i] <= '9'; }
  static std::string words(const std::string& number) {
    if (number.size() <= 12 && (number[0] != '0' || number.size() == 1)) return finnishCardinal(std::stoull(number));
    std::string out;
    for (char d : number) out += (out.empty() ? "" : " ") + finnishCardinal(static_cast<uint64_t>(d - '0'));
    return out;
  }
  std::string held_;
  bool grouped_ = false;
};

}  // namespace puhuja

#endif  // PUHUJA_FINNISH_NUMBERS_H_
