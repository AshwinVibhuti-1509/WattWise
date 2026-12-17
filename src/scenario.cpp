#include "wattwise/scenario.hpp"
#include "wattwise/energy_calculator.hpp"
#include <map>
#include <stdexcept>
#include <cmath>
namespace wattwise {
Scenario compare(const Metadata& m,const ApplianceCatalog& c,int days,const std::vector<Override>& overrides,const Tariff* tariff){
    if(m.classification!=c.context().classification())throw std::invalid_argument("Dataset classification mismatch");
    const double baseline=EnergyCalculator::household_period(c,days).kwh;std::map<int,double> hours;
    for(const auto& o:overrides){if(!c.find(o.id)||!std::isfinite(o.hours)||o.hours<0||o.hours>24||!hours.emplace(o.id,o.hours==0?0:o.hours).second)throw std::invalid_argument("Unknown ID, duplicate override or invalid hours");}
    Scenario s{m.id,DatasetContext(m.classification).label(),days,{},baseline,0,0,std::nullopt,std::nullopt};
    for(const auto& a:c.records()){auto h=hours.find(a.id());double revised=h==hours.end()?a.daily_hours():h->second;Appliance b(a.id(),a.name(),a.category(),a.power_w(),a.quantity(),revised);double e=EnergyCalculator::period(b,days);s.revised+=e;s.rows.push_back({a.id(),a.name(),a.daily_hours(),revised,EnergyCalculator::period(a,days),e});}
    s.saved=s.original-s.revised;if(s.original>0){double pct=s.saved/s.original*100;if(!std::isfinite(pct))throw std::overflow_error("Scenario percentage overflow");s.reduction=pct;}
    if(tariff){
        if(!dynamic_cast<const FlatTariff*>(tariff)&&!dynamic_cast<const ProgressiveTariff*>(tariff))throw std::invalid_argument("Unsupported scenario tariff");
        double original=tariff->cost(s.original),revised=tariff->cost(s.revised);
        if(!std::isfinite(original)||!std::isfinite(revised)||original<0||revised<0)throw std::invalid_argument("Invalid scenario bill");
        s.billing=ScenarioBilling{original,revised,original-revised};
    }return s;
}
}
