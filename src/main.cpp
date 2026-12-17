#include "wattwise/repositories.hpp"
#include "wattwise/forecast.hpp"
#include "wattwise/scenario.hpp"
#include "wattwise/report_writer.hpp"
#include "wattwise/presentation.hpp"
#include "wattwise/sustainability.hpp"
#include <set>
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
// Seed a fresh, separately identified synthetic dataset. Never copy a live ID.
std::unique_ptr<DatasetRepository> demo(const Path& dir,int fixture){
    auto r=DatasetRepository::create(dir,DatasetClass::synthetic);
    if(fixture==1){
        r->add("Fan","Cooling",75,2,8);r->add("LED","Lighting",10,5,5);r->add("Refrigerator","Kitchen",150,1,10);r->add("Washing machine","Laundry",500,1,1);
        r->configure(std::make_unique<ProgressiveTariff>(std::vector<TariffSlab>{{50,4},{100,6},{std::nullopt,8}},100));
    }else{
        r->add("LED bulbs","Lighting",10,4,6);r->add("Fans","Cooling",75,3,8);r->add("Laptop","Electronics",65,1,5);r->add("Television","Electronics",100,1,4);r->add("Water heater","Heating",2000,1,1);
        r->configure(std::make_unique<ProgressiveTariff>(std::vector<TariffSlab>{{100,4},{200,6},{std::nullopt,8}},100));
    }
    const std::vector<double> values=fixture==1?std::vector<double>{90,105,120}:std::vector<double>{120,150,180};
    for(std::size_t i=0;i<values.size();++i)r->add_history({"monthly","2026-"+std::string(i==0?"09":i==1?"10":"11"),"user_entered_estimate",values[i]},"2026-12-01");
    r->verify_saved();return r;
}
std::unique_ptr<DatasetRepository> select(InputReader& in,bool& guided){
    while(!in.ended()){
        std::cout<<"\n=== DATASET WORKSPACE ===\n 1 Create       2 Open       8 Fresh synthetic demo\n 3 Recover appliance backup  5 Recover tariff backup\n 7 Recover history backup    6 Inspect appliance rows (read-only)\n 4 Create replacement identity   9 Guided synthetic demo   0 Exit\n";
        auto mode=in.integer("Dataset option",0,9);if(!mode||!*mode)return nullptr;
        auto dir=path(in,"Dataset directory");if(!dir)continue;
        try{
            if(*mode==1){auto c=in.integer("Class (1 synthetic, 2 household user-provided)",1,2);if(!c)continue;return DatasetRepository::create(*dir,*c==1?DatasetClass::synthetic:DatasetClass::household);}
            if(*mode==2)return DatasetRepository::open(*dir);
            if(*mode==9){auto fresh=demo(*dir,2);guided=true;return fresh;}
            if(*mode==8){auto fixture=in.integer("Demo (1 standard, 2 comprehensive)",1,2);if(!fixture)continue;auto r=demo(*dir,*fixture);std::cout<<"Fresh synthetic demo created and verified; illustrative tariff, not official.\n";return r;}
            if(*mode==3){auto confirm=in.integer("Restore older appliance rows; possible record loss; preserve metadata (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){auto recovered=DatasetRepository::recover_records(*dir);std::cout<<"Appliance backup recovered.\n";return recovered;}continue;}
            if(*mode==5){auto confirm=in.integer("Restore earlier tariff; preserve original (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){auto recovered=DatasetRepository::recover_tariff(*dir);std::cout<<"Tariff backup recovered.\n";return recovered;}continue;}
            if(*mode==7){auto confirm=in.integer("Restore older history; potential loss (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){auto recovered=DatasetRepository::recover_history(*dir);std::cout<<"History backup recovered and verified.\n";return recovered;}continue;}
            if(*mode==6){auto backup=in.integer("Inspect current (0) or backup (1) rows",0,1);if(!backup)continue;
                auto rows=DatasetRepository::diagnostic_records(*dir,*backup==1);std::cout<<"Diagnostic only | provenance uncertain | no calculations or writes\n";
                for(const auto& a:rows)std::cout<<"ID "<<a.id()<<" | "<<a.name()<<" | "<<a.category()<<" | "<<a.power_w()<<" W | quantity "<<a.quantity()<<" | "<<a.daily_hours()<<" h/day\n";
                continue;}
            auto dest=path(in,"New replacement directory");if(!dest)continue;
            auto source=in.integer("Copy validated rows (0 empty, 1 current, 2 backup)",0,2);if(!source)continue;
            auto confirm=in.integer("New identity; only selected appliance rows copied; history/tariff not copied; old files preserved; unknown class becomes synthetic (1 confirm, 0 cancel)",0,1);
            if(confirm&&*confirm)return DatasetRepository::replacement(*dir,*dest,*source==2,*source!=0);
        }catch(const std::exception& e){std::cout<<"Dataset operation rejected: "<<e.what()<<"; no success reported.\n";}
    }return nullptr;
}
std::optional<std::string> granularity(InputReader& in){auto g=in.integer("Granularity (1 daily, 2 monthly)",1,2);if(!g)return {};return *g==1?"daily":"monthly";}
std::optional<std::string> source(InputReader& in){auto x=in.integer("Source (1 user-entered estimate, 2 user-reported meter-derived; not verified)",1,2);if(!x)return {};return *x==1?"user_entered_estimate":"user_reported_meter_derived";}
std::optional<HistoryRecord> history_key(InputReader& in){auto g=granularity(in);if(!g)return {};auto period=in.text("Period (YYYY-MM-DD or YYYY-MM)");if(!period)return {};auto src=source(in);if(!src)return {};return HistoryRecord{*g,*period,*src,0};}
void provenance(const DatasetRepository& r,const char* src){std::cout<<"Dataset: "<<r.catalog().context().label()<<" | ID "<<r.metadata().id<<" | "<<src<<" | not independently verified\n";}
void history_menu(InputReader& in,DatasetRepository& r){auto mode=in.integer("History (1 add, 2 list, 3 edit energy, 4 remove, 0 back)",0,4);if(!mode||!*mode)return;provenance(r,"historical period totals");
    if(*mode==2){auto as=in.text("Confirmed as-of date YYYY-MM-DD");if(!as)return;validate_date(*as);for(const auto& row:r.history()){std::cout<<row.granularity<<" | "<<row.period<<" | "<<row.source<<" | "<<std::fixed<<std::setprecision(3)<<row.kwh<<" kWh";if(row.period>=as->substr(0,row.period.size()))std::cout<<" | incomplete/future (excluded)";std::cout<<'\n';}if(r.history().empty())std::cout<<"No history records.\n";return;}
    auto key=history_key(in);if(!key)return;if(*mode==4){auto confirm=in.integer("Remove this exact source/period (1 confirm, 0 cancel)",0,1);if(confirm&&*confirm){r.remove_history(*key);std::cout<<"History removed; saved.\n";}return;}
    auto date=in.text("Confirmed as-of date YYYY-MM-DD");if(!date)return;auto value=in.number("Completed period total kWh (not cumulative meter register)",0,max_number);if(!value)return;key->kwh=*value;
    if(*mode==1)r.add_history(*key,*date);else r.edit_history(*key,*value,*date);std::cout<<"History saved.\n";
}
void forecast_menu(InputReader& in,DatasetRepository& r){auto g=granularity(in);if(!g)return;auto src=source(in);if(!src)return;auto date=in.text("Confirmed as-of date YYYY-MM-DD");if(!date)return;auto n=in.integer("Moving-average window",1,*g=="daily"?365:120);if(!n)return;auto x=forecast(r.metadata(),r.history(),*g,*src,*date,*n);provenance(r,"forecast");for(const auto& row:x.used)std::cout<<row.period<<" | "<<row.source<<" | "<<std::fixed<<std::setprecision(3)<<row.kwh<<" kWh\n";
    std::cout<<"Window: "<<x.used.size()<<" | Target: "<<x.target<<" | Forecast: "<<std::fixed<<std::setprecision(3)<<x.kwh<<" kWh\nSimple moving average; no guarantee; monthly totals not adjusted for month length.\n";
    bool confirmed=false;if(r.tariff()){tariff_summary(r.tariff());auto yes=in.integer("Confirm tariff applies to forecast period (1 yes, 0 no)",0,1);if(!yes)return;confirmed=*yes!=0;}if(confirmed)std::cout<<"Estimated forecast bill: INR "<<std::fixed<<std::setprecision(2)<<*estimate_bill(r.tariff(),x.kwh)<<" (illustrative/user-defined tariff; fixed once; taxes subsidies rebates excluded)\n";else std::cout<<"Estimated forecast bill: N/A\n";
    auto yes=in.integer("Export forecast report (1 yes, 0 no)",0,1);if(yes&&*yes){auto dest=path(in,"New report directory outside datasets");if(dest){export_forecast(r,x,*dest,confirmed?r.tariff():nullptr);std::cout<<"Forecast report saved.\n";}}
}
void scenario_menu(InputReader& in,DatasetRepository& r){auto days=in.integer("Days",1,31);if(!days)return;auto count=in.integer("Number of distinct appliance overrides",0,1000);if(!count)return;list(r);std::vector<Override> overrides;std::set<int> ids;
    for(int i=0;i<*count;++i){auto id=in.integer("Appliance ID",1,Appliance::max_id);if(!id)return;if(!r.catalog().find(*id)||!ids.insert(*id).second)throw std::invalid_argument("Unknown or duplicate override ID");auto h=in.number("Revised effective hours/day",0,24);if(!h)return;overrides.push_back({*id,*h});}
    const Tariff* t=nullptr;if(r.tariff()){tariff_summary(r.tariff());auto yes=in.integer("Confirm tariff applies to both scenarios (1 yes, 0 energy only)",0,1);if(!yes)return;if(*yes)t=r.tariff();}auto x=compare(r.metadata(),r.catalog(),*days,overrides,t);provenance(r,"scenario_estimate | appliance_estimate basis");std::cout<<std::fixed<<std::setprecision(3);
    for(const auto& row:x.rows)std::cout<<"ID "<<row.id<<" | "<<row.name<<" | "<<row.original_kwh<<" -> "<<row.revised_kwh<<" kWh\n";
    std::cout<<"Baseline: "<<x.original<<" kWh | Revised: "<<x.revised<<" kWh | Saved: "<<x.saved<<" kWh\nReduction: ";share(x.reduction);std::cout<<'\n';if(x.billing)std::cout<<std::fixed<<std::setprecision(2)<<"Baseline bill: INR "<<x.billing->original<<" | Revised bill: INR "<<x.billing->revised<<" | Saved: INR "<<x.billing->saved<<" (illustrative/user-defined tariff; fixed once; taxes subsidies rebates excluded)\n";else std::cout<<"Bill and financial savings: N/A (tariff absent or not confirmed)\n";
    std::cout<<"Original records unchanged.\n";auto yes=in.integer("Export scenario report (1 yes, 0 no)",0,1);if(yes&&*yes){auto dest=path(in,"New report directory outside datasets");if(dest){export_scenario(r,x,*dest,t);std::cout<<"Scenario report saved.\n";}}
}
void evaluation_menu(InputReader& in,DatasetRepository& r){auto g=granularity(in);if(!g)return;auto src=source(in);if(!src)return;auto as=in.text("Confirmed as-of date YYYY-MM-DD");if(!as)return;auto n=in.integer("Backtest window",1,*g=="daily"?365:120);if(!n)return;auto x=backtest(r.history(),*g,*src,*as,*n);provenance(r,"rolling-origin backtest");std::cout<<std::fixed<<std::setprecision(3);for(const auto& p:x.points)std::cout<<p.period<<" | actual "<<p.actual<<" | predicted "<<p.predicted<<" | absolute error "<<p.absolute_error<<" kWh\n";std::cout<<"Predictions: "<<x.points.size()<<" | MAE: "<<x.mae<<" kWh | RMSE: "<<x.rmse<<" kWh | MAPE: ";share(x.mape);std::cout<<" | zero actuals excluded: "<<x.excluded_zero<<" | gap windows skipped: "<<x.skipped_gaps<<"\nHistorical evaluation only; no guarantee of future accuracy.\n";auto yes=in.integer("Export evaluation (1 yes, 0 no)",0,1);if(yes&&*yes){auto dest=path(in,"New report directory outside datasets");if(dest){export_evaluation(r,*g,*src,*as,*n,*dest);std::cout<<"Evaluation report saved.\n";}}}
void projection_menu(InputReader& in,DatasetRepository& r){auto days=in.integer("Days",1,31);if(!days)return;auto n=in.integer("Number of distinct appliance overrides",0,1000);if(!n)return;list(r);std::vector<Override> overrides;std::set<int> ids;for(int i=0;i<*n;++i){auto id=in.integer("Appliance ID",1,Appliance::max_id);if(!id)return;if(!r.catalog().find(*id)||!ids.insert(*id).second)throw std::invalid_argument("Unknown or duplicate override ID");auto h=in.number("Revised hours/day",0,24);if(!h)return;overrides.push_back({*id,*h});}
    const Tariff* t=nullptr;if(r.tariff()){tariff_summary(r.tariff());auto c=in.integer("Confirm tariff applies to both scenarios (1 yes, 0 energy only)",0,1);if(!c)return;if(*c)t=r.tariff();}
    const auto s=compare(r.metadata(),r.catalog(),*days,overrides,t);bool annual=false;if(*days>=28){auto c=in.integer("Treat period as representative monthly usage repeated 12 times (1 yes, 0 no)",0,1);if(!c)return;annual=*c!=0;}else std::cout<<"Annualization unavailable for nonmonthly period.\n";
    auto use=in.integer("Configure user-supplied emission factor (1 yes, 0 no)",0,1);if(!use)return;std::optional<double> factor;std::string source_name,region,year;if(*use){factor=in.number("Emission factor kg CO2e/kWh",0,max_number);if(!factor)return;auto a=in.text("Factor source (blank if not supplied)");if(!a)return;source_name=*a;auto b=in.text("Region (blank if not supplied)");if(!b)return;region=*b;auto c=in.text("Reference year (blank if not supplied)");if(!c)return;year=*c;}
    const auto p=project_savings(s,annual,factor);provenance(r,"scenario projection | not measured");auto display=[](const char* name,const std::optional<double>& value,const char* unit){std::cout<<name<<": ";if(value)std::cout<<std::fixed<<std::setprecision(3)<<*value<<' '<<unit;else std::cout<<"N/A";std::cout<<'\n';};
    display("Period energy savings",s.saved,"kWh");display("Annualized energy",p.annual_energy,"kWh");display("Annualized cost",p.annual_cost,"INR");display("Baseline emissions",p.baseline_emissions,"kg CO2e");display("Revised emissions",p.revised_emissions,"kg CO2e");display("Emissions saved",p.saved_emissions,"kg CO2e");if(factor)std::cout<<"User factor "<<*factor<<" kg CO2e/kWh | Source: "<<(source_name.empty()?"not supplied":source_name)<<" | Region: "<<(region.empty()?"not supplied":region)<<" | Year: "<<(year.empty()?"not supplied":year)<<'\n';std::cout<<"Estimates only; seasonality, actual usage and tariffs may vary. Original records unchanged.\n";
}
void guided_demo(InputReader& in,DatasetRepository& r){
    std::cout<<"\n=== GUIDED DEMONSTRATION | SYNTHETIC ONLY ===\nFresh separate dataset; not measured household data.\n";list(r);analysis(r,30);print_energy_bars(std::cout,r.catalog(),30);tariff_summary(r.tariff());print_bill_breakdown(std::cout,r.tariff(),EnergyCalculator::household_period(r.catalog(),30).kwh);
    const auto f=forecast(r.metadata(),r.history(),"monthly","user_entered_estimate","2026-12-01",3);std::cout<<std::fixed<<std::setprecision(3);for(const auto& row:r.history())std::cout<<row.period<<" | "<<row.kwh<<" kWh | "<<row.source<<'\n';std::cout<<"Moving-average forecast: "<<f.kwh<<" kWh for "<<f.target<<" (estimate)\n";
    const auto s=compare(r.metadata(),r.catalog(),30,{{2,6},{5,0.5}},r.tariff());std::cout<<std::fixed<<std::setprecision(2)<<"Optimization scenario: "<<s.original<<" -> "<<s.revised<<" kWh | Saved: "<<s.saved<<" kWh | Estimated cost savings: INR "<<s.billing->saved<<"\n";
    auto yes=in.integer("Export guided reports (1 yes, 0 skip)",0,1);if(yes&&*yes){auto a=path(in,"New analysis report directory outside datasets");if(!a)return;export_analysis(r,30,*a,true);std::cout<<"Analysis report saved.\n";auto b=path(in,"New forecast report directory outside datasets");if(!b)return;export_forecast(r,f,*b,r.tariff());std::cout<<"Forecast report saved.\n";auto c=path(in,"New scenario report directory outside datasets");if(!c)return;export_scenario(r,s,*c,r.tariff());std::cout<<"Scenario report saved.\n";}
    std::cout<<"Dashboard: open dashboard/index.html manually in your browser and use Reports Explorer to select exported CSV files. Browser simulations are not C++ outputs. No external program was launched.\n";
}

void reports(InputReader& in,DatasetRepository& r){auto mode=in.integer("Report (1 consolidated household analysis, 2 history, 0 back)",0,2);if(!mode||!*mode)return;auto dest=path(in,"New report directory outside datasets");if(!dest)return;if(*mode==2)export_history(r,*dest);else{auto d=in.integer("Days",1,31);if(!d)return;bool bill=false;if(r.tariff()){tariff_summary(r.tariff());auto yes=in.integer("Confirm tariff applies (1 yes, 0 energy only)",0,1);if(!yes)return;bill=*yes!=0;}else bill=true;export_analysis(r,*d,*dest,bill);}std::cout<<"Report saved to new directory.\n";}

}
int main(){
    using namespace wattwise;std::cout.imbue(std::locale::classic());InputReader in(std::cin,std::cout);
    std::cout<<"===============================================\n WATTWISE  |  Understand. Optimize. Save.\n===============================================\nWattWise Visual Edition 1.1.0-rc3 | local CSV; each successful mutation is saved. Single-process use only.\n";
    bool guided=false;auto repo=select(in,guided);if(!repo)return 0;label(*repo);if(guided){try{guided_demo(in,*repo);}catch(const std::exception& e){std::cout<<"Guided demonstration stopped: "<<e.what()<<"\n";}}
    while(!in.ended()){
        if(repo->frozen()){std::cout<<"Dataset frozen after persistence failure; inspect files and reopen/recover explicitly. No further writes.\n";break;}
        std::cout<<"\n=== WATTWISE | ANALYSIS WORKSPACE ===\n 1 Add appliance   2 List appliances   3 Edit   4 Remove\n 5 Daily analysis  6 Period analysis   7 Tariff   8 Bill\n 10 History        11 Forecast         12 What-if\n 13 Reports        9 Verify saved      0 Exit\n 14 Forecast accuracy (backtest)   15 Sustainability projections\n 16 ASCII energy ranking\n";
        auto choice=in.integer("Menu option",0,16);if(!choice){if(in.ended())break;continue;}if(!*choice)break;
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
                auto confirm=in.integer("Confirm tariff applies to this selected period (1 yes, 0 cancel)",0,1);if(confirm&&*confirm){const auto cost=estimate_bill(repo->tariff(),e.kwh);std::cout<<"Estimated bill: INR "<<std::fixed<<std::setprecision(2)<<*cost<<'\n'<<std::defaultfloat;print_bill_breakdown(std::cout,repo->tariff(),e.kwh);}break;}
            case 9:repo->verify_saved();std::cout<<"Current files verified; no unsaved changes.\n";break;
            case 10:history_menu(in,*repo);break;
            case 11:forecast_menu(in,*repo);break;
            case 12:scenario_menu(in,*repo);break;
            case 13:reports(in,*repo);break;
            case 14:evaluation_menu(in,*repo);break;
            case 15:projection_menu(in,*repo);break;
            case 16:{auto days=in.integer("Days",1,31);if(days){label(*repo);print_energy_bars(std::cout,repo->catalog(),*days);}break;}
            default:break;
        }}catch(const std::exception& e){std::cout<<"Operation rejected: "<<e.what()<<"\n";}
    }
    std::cout<<"Session ended. Only confirmed successful writes are saved; check recovery status after failures.\n";return 0;
}
