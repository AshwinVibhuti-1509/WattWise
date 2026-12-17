#ifndef WATTWISE_FEASIBILITY_HPP
#define WATTWISE_FEASIBILITY_HPP
#include <optional>
#include <vector>
namespace wattwise {
struct Load { double watts; int quantity; double dailyHours; };
struct Slab { std::optional<double> cumulativeKWh; double rate; };
double dailyEnergy(const Load& load);
double monthlyEnergy(const Load& load, int days);
double flatCost(double energyKWh, double rate, double fixedCharge);
double progressiveCost(double energyKWh, const std::vector<Slab>& slabs, double fixedCharge);
}
#endif
