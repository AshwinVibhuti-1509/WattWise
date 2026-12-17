#include "wattwise/tariff_breakdown.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace wattwise {
namespace {

double checked_finite(double v) {
    if (!std::isfinite(v)) {
        throw std::overflow_error("Bill arithmetic overflow");
    }
    return v == 0.0 ? 0.0 : v;
}

std::string format_bound(double v) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::setprecision(15) << (v == 0.0 ? 0.0 : v);
    return oss.str();
}

}  // namespace

TariffBreakdown itemize_bill(const Tariff* tariff, double kwh) {
    const std::optional<double> total = estimate_bill(tariff, kwh);
    if (!total) {
        return {std::nullopt, 0.0, {}};
    }
    const double clean_kwh = kwh == 0.0 ? 0.0 : kwh;
    if (const auto* flat = dynamic_cast<const FlatTariff*>(tariff)) {
        const double item_cost = checked_finite(clean_kwh * flat->rate());
        return {
            checked_finite(*total),
            checked_finite(flat->fixed()),
            {{"All consumption", 0.0, std::nullopt, clean_kwh, flat->rate(), item_cost}}
        };
    }
    if (const auto* prog = dynamic_cast<const ProgressiveTariff*>(tariff)) {
        TariffBreakdown out{checked_finite(*total), checked_finite(prog->fixed()), {}};
        double lower = 0.0;
        const auto& slabs = prog->slabs();
        for (std::size_t i = 0; i < slabs.size(); ++i) {
            const bool is_last = (i + 1 == slabs.size());
            const auto& slab = slabs[i];
            const double upper_val = is_last ? clean_kwh : std::min(clean_kwh, *slab.upper);
            const double used = std::max(0.0, upper_val - lower);
            const double item_cost = checked_finite(used * slab.rate);
            const std::string range_label = is_last
                ? (format_bound(lower) + "+")
                : (format_bound(lower) + "\xe2\x80\x93" + format_bound(*slab.upper));
            out.items.push_back({
                range_label,
                lower,
                slab.upper,
                used == 0.0 ? 0.0 : used,
                slab.rate,
                item_cost
            });
            if (!is_last) {
                lower = *slab.upper;
            }
        }
        return out;
    }
    throw std::invalid_argument("Unsupported tariff type");
}

}  // namespace wattwise
