#include "wattwise/consumption_comparison.hpp"
#include "wattwise/energy_calculator.hpp"
#include <cmath>
#include <stdexcept>
namespace wattwise { namespace {
double nonnegative(double v){if(!std::isfinite(v)||v<0)throw std::invalid_argument("Expected finite nonnegative value");return v==0?0:v;}
void thresholds(double low,double high){nonnegative(low);nonnegative(high);if(high<=low)throw std::invalid_argument("Thresholds must increase");}
bool compatible(const ComparableReading& m,const Appliance& a,int days){nonnegative(m.kwh);nonnegative(m.hours);if(m.days<1||m.days>31||m.quantity<1||m.quantity>1000||m.hours>24)throw std::invalid_argument("Invalid reading assumptions"); // Reuse domain validation for source text.
    const Appliance validated(1,m.source,"Source",1,1,0); (void)validated;
    return m.days==days&&m.quantity==a.quantity()&&m.hours==a.daily_hours();}
}
Comparison compare_energy(double expected,double observed,double low,double high){thresholds(low,high);expected=nonnegative(expected);observed=nonnegative(observed);const double delta=observed-expected;Comparison out{expected,expected,observed,delta,std::nullopt,Screening::unavailable,false};if(expected==0)return out;const double p=delta/expected*100;if(!std::isfinite(p))throw std::overflow_error("Comparison percentage overflow");out.deviation=p==0?0:p;out.screening=p< -low?Screening::below_reference:p<=low?Screening::within_range:p<=high?Screening::elevated:Screening::significant;return out;}
Comparison assess_appliance(const Appliance& a,int days,const std::optional<ComparableReading>& reference,const std::optional<ComparableReading>& observation,double low,double high){thresholds(low,high);const double rated=EnergyCalculator::period(a,days);Comparison out{rated,rated,std::nullopt,std::nullopt,std::nullopt,Screening::unavailable,reference.has_value()};if(reference){out.expected=compatible(*reference,a,days)?std::optional<double>(nonnegative(reference->kwh)):std::nullopt;}if(observation&&compatible(*observation,a,days))out.observed=nonnegative(observation->kwh);if(out.expected&&out.observed){auto r=compare_energy(*out.expected,*out.observed,low,high);out.difference=r.difference;out.deviation=r.deviation;out.screening=r.screening;}return out;}
const char* screening_label(Screening s) noexcept {switch(s){case Screening::unavailable:return "Unavailable";case Screening::within_range:return "Within range";case Screening::elevated:return "Elevated";case Screening::significant:return "Significant anomaly";case Screening::below_reference:return "Below reference";}return "Unavailable";}
}
