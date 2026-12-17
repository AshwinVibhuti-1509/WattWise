#pragma once
#include "wattwise/appliance.hpp"
#include <optional>
#include <string>
namespace wattwise {
struct ComparableReading { double kwh; int days; int quantity; double hours; std::string source; };
enum class Screening { unavailable, within_range, elevated, significant, below_reference };
struct Comparison { double rated_estimate; std::optional<double> expected, observed, difference, deviation; Screening screening; bool documented_reference; };
Comparison compare_energy(double expected,double observed,double low=10,double high=25);
Comparison assess_appliance(const Appliance& appliance,int days,const std::optional<ComparableReading>& reference,const std::optional<ComparableReading>& observation,double low=10,double high=25);
const char* screening_label(Screening status) noexcept;
}
