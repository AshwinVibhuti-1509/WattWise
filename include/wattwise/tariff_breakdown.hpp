#pragma once
#include "wattwise/tariff.hpp"
#include <optional>
#include <string>
#include <vector>

namespace wattwise {

struct TariffLineItem {
    std::string range;
    double lower;
    std::optional<double> upper;
    double used;
    double rate;
    double cost;
};

struct TariffBreakdown {
    std::optional<double> total;
    double fixed;
    std::vector<TariffLineItem> items;
};

TariffBreakdown itemize_bill(const Tariff* tariff, double kwh);

}  // namespace wattwise
