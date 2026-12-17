#include "test_support.hpp"
#include "wattwise/energy_calculator.hpp"
#include <stdexcept>
void test_energy(Tests& t) {
    using namespace wattwise;
    using E = EnergyCalculator;
    ApplianceCatalog c(DatasetContext(DatasetClass::synthetic));
    t.near("empty daily", E::household_daily(c).kwh,0);
    t.near("empty period", E::household_period(c,31).kwh,0);
    c.add("Fan","Cooling",75,2,8); c.add("LED","Lighting",10,5,5);
    c.add("Refrigerator","Kitchen",150,1,10); c.add("Washing machine","Laundry",500,1,1);
    t.near("fan daily", E::daily(*c.find(1)),1.2); t.near("LED daily", E::daily(*c.find(2)),0.25);
    t.near("refrigerator daily", E::daily(*c.find(3)),1.5); t.near("washer daily", E::daily(*c.find(4)),0.5);
    t.near("synthetic daily", E::household_daily(c).kwh,3.45);
    t.near("synthetic 1 day", E::household_period(c,1).kwh,3.45);
    t.near("synthetic 28 days", E::household_period(c,28).kwh,96.6);
    t.near("synthetic 29 days", E::household_period(c,29).kwh,100.05);
    t.near("synthetic 30 days", E::household_period(c,30).kwh,103.5);
    t.near("synthetic 31 days", E::household_period(c,31).kwh,106.95);
    t.check("synthetic source metadata", E::household_period(c,30).classification==DatasetClass::synthetic && E::household_period(c,30).days==30 && std::string(HouseholdEstimate::source)=="appliance_estimate");
    const Appliance fraction(1,"N","C",65,1,0.25);
    t.near("fractional hours", E::daily(fraction),0.01625);
    t.near("no intermediate rounding", E::period(fraction,31),0.50375);
    t.near("zero hours", E::daily(Appliance(1,"N","C",1,1,0)),0);
    for (int d : {-1,0,32,999}) {
        t.rejects<std::invalid_argument>("invalid appliance days", [&]{E::period(fraction,d);});
        t.rejects<std::invalid_argument>("invalid household days", [&]{E::household_period(c,d);});
    }
    ApplianceCatalog empty(DatasetContext(DatasetClass::household));
    t.rejects<std::invalid_argument>("invalid days empty", [&]{E::household_period(empty,0);});
    t.check("household source metadata", E::household_daily(empty).classification==DatasetClass::household);
    ApplianceCatalog independent(DatasetContext(DatasetClass::synthetic));
    independent.add("Bulbs","Lighting",10,4,6); independent.add("Fans","Cooling",75,3,8);
    independent.add("Laptop","Office",65,1,5); independent.add("TV","Entertainment",100,1,4); independent.add("Heater","Other",2000,1,1);
    t.near("auditor synthetic daily", E::household_daily(independent).kwh,4.765);
    t.near("auditor synthetic 30 days", E::household_period(independent,30).kwh,142.95);
    const Appliance maximum(1,"N","C",1000000,1000,24);
    t.near("maximum daily", E::daily(maximum),24000000);
    t.near("maximum period", E::period(maximum,31),744000000);
    ApplianceCatalog full(DatasetContext(DatasetClass::synthetic));
    for (int i=0;i<1000;++i) full.add("N","C",1000000,1000,24);
    t.near("maximum household period", E::household_period(full,31).kwh,744000000000.0);
}
