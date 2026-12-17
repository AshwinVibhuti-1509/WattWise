#include "wattwise/input_reader.hpp"
#include <cmath>
#include <locale>
#include <sstream>
namespace wattwise {
namespace {
template<class T> bool parse(const std::string& text, T& value) {
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    if (!(in >> value)) return false;
    in >> std::ws;
    return in.eof();
}
// Call only after successful whole-token decimal parsing. Exponent digits
// do not determine whether the significand is mathematically zero.
bool negative_nonzero_significand(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\n\r\f\v");
    if (first == std::string::npos || text[first] != '-') return false;
    for (auto i = first + 1; i < text.size() && text[i] != 'e' && text[i] != 'E'; ++i) {
        if (text[i] >= '1' && text[i] <= '9') return true;
    }
    return false;
}
}
std::optional<std::string> InputReader::text(const char* prompt) {
    out_ << prompt << " (:cancel to cancel): " << std::flush;
    std::string line;
    if (!std::getline(in_, line)) { ended_ = true; return std::nullopt; }
    if (!in_.eof() && !line.empty() && line.back() == '\r') line.pop_back();
    if (line == ":cancel") return std::nullopt;
    return line;
}
std::optional<int> InputReader::integer(const char* prompt, int min, int max) {
    while (auto s = text(prompt)) {
        int v = 0;
        if (parse(*s, v) && v >= min && v <= max) return v;
        out_ << "Invalid integer; expected " << min << " to " << max << ".\n";
    }
    return std::nullopt;
}
std::optional<double> InputReader::number(const char* prompt, double min, double max, bool min_inclusive) {
    while (auto s = text(prompt)) {
        double v = 0;
        if (parse(*s, v) && std::isfinite(v) && (min_inclusive ? v >= min : v > min) && v <= max
            && !(min >= 0.0 && v == 0.0 && negative_nonzero_significand(*s))) {
            return v == 0.0 ? 0.0 : v;
        }
        out_ << "Invalid number; expected " << (min_inclusive ? "at least " : "greater than ") << min << " and at most " << max << ".\n";
    }
    return std::nullopt;
}
}
