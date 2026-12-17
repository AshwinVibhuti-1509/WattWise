#include "feasibility.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
namespace wattwise {
namespace {
void nonnegative(double value, const char* name) {
    if (!std::isfinite(value) || value < 0.0) throw std::invalid_argument(name);
}
double checked(double value) {
    if (!std::isfinite(value)) throw std::overflow_error("non-finite calculation");
    return value;
}
}
double dailyEnergy(const Load& load) {
    nonnegative(load.watts, "invalid watts");
    nonnegative(load.dailyHours, "invalid hours");
    if (load.watts <= 0.0 || load.watts > 1000000.0 || load.quantity < 1 || load.quantity > 1000 || load.dailyHours > 24.0)
        throw std::invalid_argument("load outside supported range");
    return checked(load.watts * static_cast<double>(load.quantity) * load.dailyHours / 1000.0);
}
double monthlyEnergy(const Load& load, int days) {
    if (days < 1 || days > 31) throw std::invalid_argument("days must be 1..31");
    return checked(dailyEnergy(load) * static_cast<double>(days));
}
double flatCost(double energyKWh, double rate, double fixedCharge) {
    nonnegative(energyKWh, "invalid energy"); nonnegative(rate, "invalid rate"); nonnegative(fixedCharge, "invalid fixed charge");
    return checked(checked(energyKWh * rate) + fixedCharge);
}
double progressiveCost(double energyKWh, const std::vector<Slab>& slabs, double fixedCharge) {
    nonnegative(energyKWh, "invalid energy"); nonnegative(fixedCharge, "invalid fixed charge");
    if (slabs.empty()) throw std::invalid_argument("empty slabs");
    double lower = 0.0;
    for (std::size_t i = 0; i < slabs.size(); ++i) {
        const auto& slab = slabs[i];
        nonnegative(slab.rate, "invalid slab rate");
        if (!slab.cumulativeKWh) {
            if (i + 1 != slabs.size()) throw std::invalid_argument("unlimited slab must be last");
        } else {
            const double upper = *slab.cumulativeKWh;
            if (!std::isfinite(upper) || upper <= lower || i + 1 == slabs.size()) throw std::invalid_argument("invalid slab bounds or missing unlimited slab");
            lower = upper;
        }
    }
    lower = 0.0;
    double total = fixedCharge;
    for (const auto& slab : slabs) {
        const double upper = slab.cumulativeKWh ? std::min(energyKWh, *slab.cumulativeKWh) : energyKWh;
        const double units = std::max(0.0, upper - lower);
        total = checked(total + checked(units * slab.rate));
        if (slab.cumulativeKWh) lower = *slab.cumulativeKWh;
    }
    return total;
}
}
