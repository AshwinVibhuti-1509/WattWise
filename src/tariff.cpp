#include "wattwise/tariff.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
namespace wattwise {
namespace {
double nonnegative(double v) {
    if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Expected finite nonnegative tariff value or consumption");
    return v == 0 ? 0 : v;
}
double checked(double v) {
    if (!std::isfinite(v)) throw std::overflow_error("Bill arithmetic overflow");
    return v;
}
}
FlatTariff::FlatTariff(double rate, double fixed) : rate_(nonnegative(rate)), fixed_(nonnegative(fixed)) {}
double FlatTariff::cost(double kwh) const { return checked(nonnegative(kwh)*rate_+fixed_); }
ProgressiveTariff::ProgressiveTariff(std::vector<TariffSlab> slabs, double fixed)
    : slabs_(std::move(slabs)), fixed_(nonnegative(fixed)) {
    if (slabs_.empty() || slabs_.size()>64) throw std::invalid_argument("Expected 1 to 64 slabs");
    double lower=0;
    for (std::size_t i=0; i<slabs_.size(); ++i) {
        auto& s=slabs_[i]; s.rate=nonnegative(s.rate);
        if (i+1==slabs_.size()) {
            if (s.upper) throw std::invalid_argument("Final slab must be unlimited");
        } else {
            if (!s.upper || !std::isfinite(*s.upper) || *s.upper<=lower) throw std::invalid_argument("Slab thresholds must strictly increase");
            lower=*s.upper;
        }
    }
}
double ProgressiveTariff::cost(double kwh) const {
    kwh=nonnegative(kwh); double total=fixed_, lower=0;
    for (const auto& s: slabs_) {
        const double upper=s.upper ? std::min(kwh,*s.upper) : kwh;
        total=checked(total+checked(std::max(0.0,upper-lower)*s.rate));
        if (!s.upper || kwh<=*s.upper) break;
        lower=*s.upper;
    }
    return total;
}
std::optional<double> estimate_bill(const Tariff* tariff,double kwh) {
    nonnegative(kwh); if (!tariff) return std::nullopt; return tariff->cost(kwh);
}
}
