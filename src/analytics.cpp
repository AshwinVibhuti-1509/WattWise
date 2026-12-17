#include "wattwise/analytics.hpp"
#include <algorithm>
#include <map>
namespace wattwise {
Analysis analyze(const ApplianceCatalog& catalog,int days) {
    Analysis a{EnergyCalculator::household_period(catalog,days),{}, {}};
    const auto share=[&](double v)->std::optional<double>{ if(a.total.kwh==0) return std::nullopt; return 100*v/a.total.kwh; };
    std::map<std::string,double> categories;
    for(const auto& r:catalog.records()) {
        const double e=EnergyCalculator::period(r,days);
        a.appliances.push_back({r.id(),r.name(),r.category(),e,share(e)}); categories[r.category()]+=e;
    }
    std::sort(a.appliances.begin(),a.appliances.end(),[](const auto& x,const auto& y){return x.kwh==y.kwh ? x.id<y.id : x.kwh>y.kwh;});
    for(const auto& c:categories) a.categories.push_back({c.first,c.second,share(c.second)});
    std::sort(a.categories.begin(),a.categories.end(),[](const auto& x,const auto& y){return x.kwh==y.kwh ? x.category<y.category : x.kwh>y.kwh;});
    return a;
}
}
