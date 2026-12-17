#pragma once
#include <istream>
#include <ostream>
#include <string>
#include <optional>
namespace wattwise {
class InputReader {
public:
    InputReader(std::istream& in, std::ostream& out) : in_(in), out_(out) {}
    std::optional<std::string> text(const char* prompt);
    std::optional<int> integer(const char* prompt, int min, int max);
    std::optional<double> number(const char* prompt, double min, double max, bool min_inclusive = true);
    bool ended() const noexcept { return ended_; }
private:
    std::istream& in_;
    std::ostream& out_;
    bool ended_ = false;
};
}
