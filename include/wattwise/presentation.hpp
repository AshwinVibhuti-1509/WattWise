#pragma once
#include "wattwise/analytics.hpp"
#include "wattwise/tariff.hpp"
#include <ostream>
namespace wattwise {
void print_energy_bars(std::ostream& out,const ApplianceCatalog& catalog,int days);
void print_bill_breakdown(std::ostream& out,const Tariff* tariff,double energy);
}
