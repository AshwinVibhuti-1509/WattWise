#include "wattwise/sustainability.hpp"
#include <cmath>
#include <stdexcept>
namespace wattwise {
namespace {double checked(double v){if(!std::isfinite(v))throw std::overflow_error("Projection overflow");return v==0?0:v;}}
Projection project_savings(const Scenario& s,bool representative_month,const std::optional<double>& factor){
    if(s.days<1||s.days>31||!std::isfinite(s.original)||!std::isfinite(s.revised)||s.original<0||s.revised<0||!std::isfinite(s.saved)||s.saved!=s.original-s.revised)throw std::invalid_argument("Invalid scenario projection basis");
    if(s.billing&&(!std::isfinite(s.billing->original)||!std::isfinite(s.billing->revised)||s.billing->original<0||s.billing->revised<0||!std::isfinite(s.billing->saved)||s.billing->saved!=s.billing->original-s.billing->revised))throw std::invalid_argument("Invalid scenario billing projection basis");
    Projection out;if(representative_month){if(s.days<28)throw std::invalid_argument("Annualization requires a representative monthly period (28–31 days)");out.annual_energy=checked(s.saved*12);if(s.billing)out.annual_cost=checked(s.billing->saved*12);}
    if(factor){if(!std::isfinite(*factor)||*factor<0)throw std::invalid_argument("Expected finite nonnegative emission factor");out.baseline_emissions=checked(s.original* *factor);out.revised_emissions=checked(s.revised* *factor);out.saved_emissions=checked(s.saved* *factor);}
    return out;
}
}
