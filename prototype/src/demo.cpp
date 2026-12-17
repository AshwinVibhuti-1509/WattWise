#include "feasibility.hpp"
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>
int main() {
    using namespace wattwise;
    const std::vector<std::pair<std::string, Load>> loads{
        {"Fan", {75, 2, 8}}, {"LED", {10, 5, 5}}, {"Refrigerator (effective hours)", {150, 1, 10}}, {"Washing machine", {500, 1, 1}}
    };
    double daily = 0.0, monthly = 0.0;
    std::cout << std::fixed << std::setprecision(2) << "SYNTHETIC ESTIMATES ONLY; illustrative INR tariff; 30 days\n";
    for (const auto& entry : loads) {
        const double d = dailyEnergy(entry.second), m = monthlyEnergy(entry.second, 30);
        daily += d; monthly += m;
        std::cout << entry.first << ": " << d << " kWh/day, " << m << " kWh/month\n";
    }
    const std::vector<Slab> slabs{{50.0, 4.0}, {100.0, 6.0}, {std::nullopt, 8.0}};
    std::cout << "Total: " << daily << " kWh/day, " << monthly << " kWh/month\n"
              << "Flat (7 INR/kWh + 100 INR): " << flatCost(monthly, 7, 100) << " INR\n"
              << "Progressive (50@4, next 50@6, remainder@8, fixed 100): " << progressiveCost(monthly, slabs, 100) << " INR\n";
}
