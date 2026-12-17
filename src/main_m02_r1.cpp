#include "wattwise/repositories.hpp"
#include "wattwise/analytics.hpp"
#include "wattwise/input_reader.hpp"
#include <exception>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <utility>
namespace {
using namespace wattwise;
using Path=std::filesystem::path;
constexpr double max_number=std::numeric_limits<double>::max();
void label(const DatasetRepository& r){std::cout<<"Dataset: "<<r.catalog().context().label()<<" | ID "<<r.metadata().id<<" | appliance_estimate | not verified meter readings\n";}
void list(const DatasetRepository& r){label(r);if(r.catalog().records().empty())std::cout<<"No appliances.\n";
    for(const auto& a:r.catalog().records())std::cout<<"ID "<<a.id()<<" | "<<a.name()<<" | "<<a.category()<<" | "<<std::defaultfloat<<std::setprecision(10)<<a.power_w()<<" W | quantity "<<a.quantity()<<" | "<<a.daily_hours()<<" h/day\n";}
void record(InputReader& in,DatasetRepository& r,int id){
    auto name=in.text("Name");if(!name){std::cout<<"Cancelled; no changes.\n";return;}auto category=in.text("Category");if(!category){std::cout<<"Cancelled; no changes.\n";return;}
    auto power=in.number("Rated power (W)",0,Appliance::max_power,false);if(!power){std::cout<<"Cancelled; no changes.\n";return;}
    auto quantity=in.integer("Quantity",1,1000);if(!quantity){std::cout<<"Cancelled; no changes.\n";return;}
    auto hours=in.number("Effective daily hours",0,24);if(!hours){std::cout<<"Cancelled; no changes.\n";return;}
    if(!id){auto added=r.add(*name,*category,*power,*quantity,*hours);std::cout<<"Added ID "<<added<<"; saved.\n";}
    else if(r.edit(id,*name,*category,*power,*quantity,*hours))std::cout<<"Edited ID "<<id<<"; saved.\n";
}
void share(const std::optional<double>& p){if(p)std::cout<<std::fixed<<std::setprecision(2)<<*p<<'%';else std::cout<<"N/A";}
void analysis(const DatasetRepository& r,int days){
    label(r);auto a=analyze(r.catalog(),days);std::cout<<"Period: "<<days<<" days; constant effective daily usage.\n";
    for(const auto& row:a.appliances){std::cout<<"ID "<<row.id<<" | "<<row.name<<": "<<std::fixed<<std::setprecision(3)<<row.kwh<<" kWh | ";share(row.percent);std::cout<<'\n';}
    std::cout<<"Household total: "<<std::fixed<<std::setprecision(3)<<a.total.kwh<<" kWh\nCategories (case-sensitive):\n";
    for(const auto& row:a.categories){std::cout<<row.category<<": "<<std::setprecision(3)<<row.kwh<<" kWh | ";share(row.percent);std::cout<<'\n';}
    if(a.total.kwh==0)std::cout<<"No positive consumers.\n";else {std::cout<<"Highest consumers (review operating hours):";for(const auto& row:a.appliances){if(row.kwh!=a.appliances.front().kwh)break;std::cout<<" ID "<<row.id;}std::cout<<'\n';}
    std::cout<<std::defaultfloat;
}
void tariff_summary(const Tariff* t){
    std::cout<<std::defaultfloat<<std::setprecision(10);
    if(const auto* f=dynamic_cast<const FlatTariff*>(t))std::cout<<"Flat tariff: INR "<<f->rate()<<"/kWh; fixed INR "<<f->fixed()<<'\n';
    else if(const auto* p=dynamic_cast<const ProgressiveTariff*>(t)){std::cout<<"Progressive tariff: fixed INR "<<p->fixed()<<'\n';for(const auto& s:p->slabs()){std::cout<<"Cumulative upper kWh: ";if(s.upper)std::cout<<*s.upper;else std::cout<<"unlimited";std::cout<<" | INR "<<s.rate<<"/kWh\n";}}
    else std::cout<<"Tariff unconfigured.\n";
}
void configure(InputReader& in,DatasetRepository& r){
    auto mode=in.integer("Tariff mode (0 unconfigured, 1 flat, 2 progressive)",0,2);if(!mode)return;
    std::unique_ptr<Tariff> candidate;
    if(*mode){auto fixed=in.number("Fixed charge INR",0,max_number);if(!fixed)return;
        if(*mode==1){auto rate=in.number("Rate INR/kWh",0,max_number);if(!rate)return;candidate=std::make_unique<FlatTariff>(*rate,*fixed);}
        else {auto count=in.integer("Slab count including unlimited final slab",1,64);if(!count)return;std::vector<TariffSlab> slabs;double lower=0;
            for(int i=1;i<=*count;++i){std::optional<double> upper;if(i<*count){upper=in.number("Cumulative upper kWh",lower,max_number,false);if(!upper)return;lower=*upper;}
                auto rate=in.number("Slab rate INR/kWh",0,max_number);if(!rate)return;slabs.push_back({upper,*rate});}candidate=std::make_unique<ProgressiveTariff>(std::move(slabs),*fixed);}}
    tariff_summary(candidate.get());auto confirm=in.integer("Confirm user-defined tariff (1 yes, 0 cancel)",0,1);if(confirm&&*confirm){r.configure(std::move(candidate));std::cout<<"Tariff configuration saved.\n";}
}
std::optional<Path> path(InputReader& in,const char* prompt){auto value=in.text(prompt);if(!value||value->empty())return std::nullopt;return std::filesystem::u8path(*value);}
std::unique_ptr<DatasetRepository> select(InputReader& in){
    while(!in.ended()){
        auto mode=in.integer("Dataset (1 create, 2 open, 3 recover appliance backup, 4 replacement, 5 recover tariff backup, 6 inspect rows read-only, 0 exit)",0,6);if(!mode||!*mode)return nullptr;
        auto dir=path(in,"Dataset directory");if(!dir)continue;
        try{
            if(*mode==1){auto c=in.integer("Class (1 synthetic, 2 household user-provided)",1,2);if(!c)continue;return DatasetRepository::create(*dir,*c==1?DatasetClass::synthetic:DatasetClass::household);}
            if(*mode==2)return DatasetRepository::open(*dir);
            if(*mode==3){auto confirm=in.integer("Restore older appliance rows; possible record loss; preserve metadata (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){auto recovered=DatasetRepository::recover_records(*dir);std::cout<<"Appliance backup recovered.\n";return recovered;}continue;}
            if(*mode==5){auto confirm=in.integer("Restore earlier tariff; preserve original (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){auto recovered=DatasetRepository::recover_tariff(*dir);std::cout<<"Tariff backup recovered.\n";return recovered;}continue;}
            if(*mode==6){auto backup=in.integer("Inspect current (0) or backup (1) rows",0,1);if(!backup)continue;
                auto rows=DatasetRepository::diagnostic_records(*dir,*backup==1);std::cout<<"Diagnostic only | provenance uncertain | no calculations or writes\n";
                for(const auto& a:rows)std::cout<<"ID "<<a.id()<<" | "<<a.name()<<" | "<<a.category()<<" | "<<a.power_w()<<" W | quantity "<<a.quantity()<<" | "<<a.daily_hours()<<" h/day\n";
                continue;}
            auto dest=path(in,"New replacement directory");if(!dest)continue;
            auto source=in.integer("Copy validated rows (0 empty, 1 current, 2 backup)",0,2);if(!source)continue;
            auto confirm=in.integer("New identity; possible record loss; old files preserved; unknown class becomes synthetic (1 confirm, 0 cancel)",0,1);
            if(confirm&&*confirm)return DatasetRepository::replacement(*dir,*dest,*source==2,*source!=0);
        }catch(const std::exception& e){std::cout<<"Dataset operation rejected: "<<e.what()<<"; no success reported.\n";}
    }return nullptr;
}
}
int main(){
    using namespace wattwise;std::cout.imbue(std::locale::classic());InputReader in(std::cin,std::cout);
    std::cout<<"WattWise 0.2.1-dev | local CSV; each successful mutation is saved. Single-process use only.\n";
    auto repo=select(in);if(!repo)return 0;label(*repo);
    while(!in.ended()){
        if(repo->frozen()){std::cout<<"Dataset frozen after persistence failure; inspect files and reopen/recover explicitly. No further writes.\n";break;}
        auto choice=in.integer("Menu: 1 Add | 2 List | 3 Edit | 4 Remove | 5 Daily | 6 Period analysis | 7 Configure tariff | 8 Estimate bill | 9 Verify saved | 0 Exit",0,9);if(!choice){if(in.ended())break;continue;}if(!*choice)break;
        try{switch(*choice){
            case 1:record(in,*repo,0);break;
            case 2:list(*repo);break;
            case 3:case 4:{auto id=in.integer("ID",1,Appliance::max_id);if(!id)break;if(!repo->catalog().find(*id)){std::cout<<"Unknown ID.\n";break;}if(*choice==3)record(in,*repo,*id);else if(repo->remove(*id))std::cout<<"Removed ID "<<*id<<"; saved.\n";break;}
            case 5:analysis(*repo,1);break;
            case 6:{auto d=in.integer("Days",1,31);if(d)analysis(*repo,*d);break;}
            case 7:configure(in,*repo);break;
            case 8:{auto d=in.integer("Days",1,31);if(!d)break;label(*repo);tariff_summary(repo->tariff());auto e=EnergyCalculator::household_period(repo->catalog(),*d);std::cout<<std::fixed<<std::setprecision(3)<<"Household total: "<<e.kwh<<" kWh\n";
                std::cout<<"User-defined tariff, not an official utility tariff. Fixed charge once; taxes, subsidies, rebates and other charges excluded.\n";
                if(!repo->tariff()){std::cout<<"Estimated bill: N/A (tariff unconfigured)\n";break;}
                auto confirm=in.integer("Confirm tariff applies to this selected period (1 yes, 0 cancel)",0,1);if(confirm&&*confirm){const auto cost=estimate_bill(repo->tariff(),e.kwh);std::cout<<"Estimated bill: INR "<<std::fixed<<std::setprecision(2)<<*cost<<'\n'<<std::defaultfloat;}break;}
            case 9:repo->verify_saved();std::cout<<"Current files verified; no unsaved changes.\n";break;
            default:break;
        }}catch(const std::exception& e){std::cout<<"Operation rejected: "<<e.what()<<"\n";}
    }
    std::cout<<"Session ended. Only confirmed successful writes are saved; check recovery status after failures.\n";return 0;
}
