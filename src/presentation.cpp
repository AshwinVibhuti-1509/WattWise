#include "wattwise/presentation.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <stdexcept>
namespace wattwise {
void print_energy_bars(std::ostream& out,const ApplianceCatalog& catalog,int days){
    auto a=analyze(catalog,days);const double max=a.appliances.empty()?0:a.appliances.front().kwh;
    out<<"\nAPPLIANCE RANKING | "<<days<<" days | appliance estimates\n";
    for(const auto& row:a.appliances){const auto filled=static_cast<std::size_t>(max?std::round(20*(row.kwh/max)):0);out<<"ID "<<row.id<<" | "<<row.name<<'\n'<<"  ["<<std::string(filled,'#')<<std::string(20-filled,' ')<<"] "<<std::fixed<<std::setprecision(3)<<row.kwh<<" kWh\n";}
    if(a.appliances.empty())out<<"No appliances.\n";
    out<<std::defaultfloat;
}
void print_bill_breakdown(std::ostream& out,const Tariff* tariff,double energy){
    const auto total=estimate_bill(tariff,energy);if(!total){out<<"Itemized bill: N/A (tariff unconfigured)\n";return;}out<<"ITEMIZED USER-DEFINED TARIFF | INR\n"<<std::fixed<<std::setprecision(2);
    if(const auto* f=dynamic_cast<const FlatTariff*>(tariff)){out<<"Energy "<<energy<<" kWh x "<<f->rate()<<" = "<<energy*f->rate()<<"\nFixed charge: "<<f->fixed()<<'\n';}
    else if(const auto* p=dynamic_cast<const ProgressiveTariff*>(tariff)){double lower=0;for(const auto& slab:p->slabs()){const auto upper=slab.upper?std::min(energy,*slab.upper):energy;const auto used=std::max(0.0,upper-lower);out<<"Slab "<<lower<<" to ";if(slab.upper)out<<*slab.upper;else out<<"unlimited";out<<" kWh | used "<<used<<" x "<<slab.rate<<" = "<<used*slab.rate<<'\n';if(slab.upper)lower=*slab.upper;}out<<"Fixed charge: "<<p->fixed()<<'\n';}
    out<<"Total: "<<*total<<"\n"<<std::defaultfloat;
}
}
