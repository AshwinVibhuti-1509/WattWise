#include "wattwise/appliance.hpp"
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
namespace wattwise {
namespace {
bool space(std::uint32_t c) {
    return c == 0x20 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x202f || c == 0x205f || c == 0x3000;
}
std::string checked_text(const std::string& s) {
    std::size_t first = s.size(), last = 0;
    for (std::size_t i = 0; i < s.size();) {
        const auto start = i;
        const auto lead = static_cast<unsigned char>(s[i++]);
        std::uint32_t c = lead, minimum = 0;
        int extra = 0;
        if (lead <= 0x7f) {}
        else if (lead >= 0xc2 && lead <= 0xdf) { c = lead & 0x1fU; extra = 1; minimum = 0x80; }
        else if (lead >= 0xe0 && lead <= 0xef) { c = lead & 0x0fU; extra = 2; minimum = 0x800; }
        else if (lead >= 0xf0 && lead <= 0xf4) { c = lead & 0x07U; extra = 3; minimum = 0x10000; }
        else throw std::invalid_argument("Invalid UTF-8 text");
        for (int n = 0; n < extra; ++n) {
            if (i == s.size()) throw std::invalid_argument("Truncated UTF-8 text");
            const auto b = static_cast<unsigned char>(s[i++]);
            if ((b & 0xc0U) != 0x80U) throw std::invalid_argument("Invalid UTF-8 continuation");
            c = (c << 6U) | (b & 0x3fU);
        }
        if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) throw std::invalid_argument("Invalid UTF-8 code point");
        if (c < 0x20 || (c >= 0x7f && c <= 0x9f) || c == 0x2028 || c == 0x2029) throw std::invalid_argument("Control character or line break in text");
        if (!space(c)) { if (first == s.size()) first = start; last = i; }
    }
    if (last == 0 || last - first > 100) throw std::invalid_argument("Text must contain 1 to 100 UTF-8 bytes after trimming");
    return s.substr(first, last - first);
}
}
Appliance::Appliance(int id, std::string name, std::string category, double power_w, int quantity, double daily_hours)
    : id_(id), name_(checked_text(name)), category_(checked_text(category)), power_w_(power_w), quantity_(quantity), daily_hours_(daily_hours == 0.0 ? 0.0 : daily_hours) {
    if (id < 1 || id > max_id) throw std::invalid_argument("Invalid appliance ID");
    if (!std::isfinite(power_w) || power_w <= 0 || power_w > max_power) throw std::invalid_argument("Power must be greater than 0 and at most 1000000 W");
    if (quantity < 1 || quantity > max_quantity) throw std::invalid_argument("Quantity must be 1 to 1000");
    if (!std::isfinite(daily_hours) || daily_hours < 0 || daily_hours > 24) throw std::invalid_argument("Hours must be 0 to 24");
}
Appliance& Appliance::operator=(const Appliance& other) {
    if (this != &other) { Appliance candidate(other); *this = std::move(candidate); }
    return *this;
}
Appliance& Appliance::operator=(Appliance&& other) noexcept {
    using std::swap;
    swap(id_, other.id_); name_.swap(other.name_); category_.swap(other.category_);
    swap(power_w_, other.power_w_); swap(quantity_, other.quantity_); swap(daily_hours_, other.daily_hours_);
    return *this;
}
}
