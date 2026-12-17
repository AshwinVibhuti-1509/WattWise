#include "wattwise/forecast_evaluation.hpp"
#include "wattwise/sustainability.hpp"
#include "wattwise/presentation.hpp"
#include "wattwise/report_writer.hpp"
#include "test_support.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace wattwise;
std::string read_bytes(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){if(argc!=2)return 2;Tests t;const auto dir=fs::u8path(argv[1]);const std::string src="user_entered_estimate",meter="user_reported_meter_derived";auto monthly=[&](std::string period,double kwh){return HistoryRecord{"monthly",period,src,kwh};};
    auto metrics=evaluate_predictions({{"2026-01",100,90,0},{"2026-02",120,110,0},{"2026-03",140,150,0}},2);
    t.near("reference MAE",metrics.mae,10);t.near("reference RMSE",metrics.rmse,10);t.near("reference MAPE",*metrics.mape,8.492063492063492);t.check("prediction count",metrics.points.size()==3&&metrics.excluded_zero==0);
    auto z=evaluate_predictions({{"2026-01",0,3,0},{"2026-02",0,0,0}},1);t.check("all zero MAPE absent",!z.mape&&z.excluded_zero==2);t.near("zeros still in MAE",z.mae,1.5);t.near("zeros still in RMSE",z.rmse,std::sqrt(4.5));
    z=evaluate_predictions({{"2026-01",0,10,0},{"2026-02",10,5,0}},1);t.near("MAPE nonzero only",*z.mape,50);t.check("zero count",z.excluded_zero==1);
    const double big=std::numeric_limits<double>::max();z=evaluate_predictions({{"a",big,0,0},{"b",big,0,0}},1);t.near("extreme finite RMSE",z.rmse,big);t.near("extreme finite MAE",z.mae,big);t.near("extreme finite MAPE",*z.mape,100);
    t.rejects<std::exception>("MAPE overflow",[&]{evaluate_predictions({{"a",std::numeric_limits<double>::denorm_min(),big,0}},1);});t.rejects<std::exception>("negative actual",[]{evaluate_predictions({{"a",-1,0,0}},1);});t.rejects<std::exception>("nonfinite predicted",[&]{evaluate_predictions({{"a",1,std::numeric_limits<double>::infinity(),0}},1);});t.rejects<std::exception>("empty evaluation",[]{evaluate_predictions({},1);});
    History h={monthly("2026-11",180),monthly("2026-09",120),monthly("2026-10",150),monthly("2026-12",999)};auto b=backtest(h,"monthly",src,"2026-12-01",2);t.check("rolling origin prediction count",b.points.size()==1&&b.points[0].period=="2026-11");t.near("no look-ahead",b.points[0].predicted,135);t.near("backtest MAE",b.mae,45);t.near("backtest RMSE",b.rmse,45);t.near("backtest MAPE",*b.mape,25);t.check("input preserved",h.front().period=="2026-11"&&h.back().kwh==999);
    b=backtest({monthly("2026-01",10),monthly("2026-02",20),monthly("2026-04",30),monthly("2026-05",40)},"monthly",src,"2026-06-01",1);t.check("gap skipped explicitly",b.skipped_gaps==1&&b.points.size()==2);t.near("gap excluded from accuracy",b.mae,10);
    t.rejects<std::exception>("insufficient history",[&]{backtest(h,"monthly",src,"2026-12-01",3);});t.rejects<std::exception>("invalid window",[&]{backtest(h,"monthly",src,"2026-12-01",0);});t.rejects<std::exception>("mixed sources cannot fill gap",[&]{backtest({monthly("2026-01",10),{"monthly","2026-02",meter,20},monthly("2026-03",30)},"monthly",src,"2026-04-01",1);});
    b=backtest({{"daily","2024-02-28",src,5},{"daily","2024-02-29",src,6},{"daily","2024-03-01",src,7}},"daily",src,"2024-03-02",2);t.near("leap rolling window",b.points.front().predicted,5.5);
    t.rejects<std::exception>("duplicate history",[&]{backtest({monthly("2026-01",1),monthly("2026-01",2)},"monthly",src,"2026-04-01",1);});
    auto repo=DatasetRepository::create(dir/"dataset",DatasetClass::synthetic);repo->add("Fans","Cooling",75,3,8);repo->add("Water heater","Heating",2000,1,1);repo->configure(std::make_unique<ProgressiveTariff>(std::vector<TariffSlab>{{100,4},{200,6},{std::nullopt,8}},100));
    for(const auto& x:h){if(x.period<"2026-12")repo->add_history(x,"2026-12-01");}
    const auto before=read_bytes(dir/"dataset"/"history.csv");
    t.rejects<std::exception>("evaluation export reserved destination",[&]{export_evaluation(*repo,"monthly",src,"2026-12-01",2,dir/"dataset"/"history.csv.tmp");});t.check("no reserved export artifacts",!fs::exists(dir/"dataset"/"history.csv.tmp")&&!fs::exists(dir/"dataset"/"history.csv.tmp.staging"));
    export_evaluation(*repo,"monthly",src,"2026-12-01",2,dir/"evaluation");t.check("evaluation CSV and provenance",read_bytes(dir/"evaluation"/"evaluation.csv").find(repo->metadata().id)!=std::string::npos);t.check("evaluation summary available",read_bytes(dir/"evaluation"/"evaluation_summary.csv").find("mae_kwh,rmse_kwh,mape_percent")!=std::string::npos);t.check("evaluation nonmutation",before==read_bytes(dir/"dataset"/"history.csv"));repo->verify_saved();
    const auto scenario=compare(repo->metadata(),repo->catalog(),30,{{1,6},{2,0.5}},repo->tariff());const auto before_appliances=read_bytes(dir/"dataset"/"appliances.csv");auto projection=project_savings(scenario,true,0.5);t.near("annualized energy",*projection.annual_energy,522);t.near("annualized cost",*projection.annual_cost,scenario.billing->saved*12);t.near("saved carbon",*projection.saved_emissions,21.75);t.near("baseline carbon",*projection.baseline_emissions,scenario.original*0.5);t.near("revised carbon",*projection.revised_emissions,scenario.revised*0.5);
    projection=project_savings(scenario,false,std::nullopt);t.check("absent factor and no annualization",!projection.baseline_emissions&&!projection.saved_emissions&&!projection.annual_energy);projection=project_savings(scenario,true,0);t.near("configured zero factor",*projection.saved_emissions,0);
    const auto short_period=compare(repo->metadata(),repo->catalog(),1,{},nullptr);t.rejects<std::exception>("nonmonthly annualization rejected",[&]{project_savings(short_period,true,1);});t.rejects<std::exception>("negative factor rejected",[&]{project_savings(scenario,false,-1);});t.rejects<std::exception>("factor overflow rejected",[&]{project_savings(scenario,false,big);});t.check("projection nonmutation",before_appliances==read_bytes(dir/"dataset"/"appliances.csv"));
    projection=project_savings(compare(repo->metadata(),repo->catalog(),30,{{1,6}},nullptr),true,std::nullopt);t.check("energy only annual cost absent",projection.annual_energy&&!projection.annual_cost);projection=project_savings(compare(repo->metadata(),repo->catalog(),30,{{1,12}},nullptr),true,1);t.check("negative projected savings preserved",*projection.annual_energy<0&&*projection.saved_emissions<0);
    std::ostringstream text;print_bill_breakdown(text,repo->tariff(),142.95);t.check("bill itemization",text.str().find("used 42.95 x 6.00 = 257.70")!=std::string::npos&&text.str().find("Total: 757.70")!=std::string::npos);std::ostringstream absent;print_bill_breakdown(absent,nullptr,10);t.check("absent tariff itemization",absent.str().find("N/A")!=std::string::npos);std::ostringstream bars;print_energy_bars(bars,repo->catalog(),30);t.check("ASCII ranking",bars.str().find("[####################]")!=std::string::npos);
    std::cout<<t.total-t.failed<<'/'<<t.total<<" passed\n";return t.failed?1:0;
}
