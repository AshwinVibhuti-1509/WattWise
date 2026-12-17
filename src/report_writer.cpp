#include "wattwise/report_writer.hpp"
#include "wattwise/analytics.hpp"
#include <fstream>
#include <map>
#include <stdexcept>
namespace wattwise {
namespace fs=std::filesystem;
namespace {
using Files=std::map<std::string,std::string>;
std::string text_cell(const std::string& s){auto pos=s.find_first_not_of(" \t\r\n");return pos!=std::string::npos&&std::string("=+-@").find(s[pos])!=std::string::npos?"'"+s:s;}
std::string num(double v){return csv_decimal(v);}
std::string opt(std::optional<double> v){return v?num(*v):"";}
std::string cls(const Metadata& m){return DatasetContext(m.classification).label();}
void save(const DatasetRepository& repo,const fs::path& destination,const Files& files){
    const auto dir=repo.report_destination(destination);
    auto stage=dir;stage+=".staging";
    if(!fs::create_directory(stage))throw std::runtime_error("Report staging directory exists");
    try{for(const auto& f:files){auto p=stage/f.first;std::ofstream out(p,std::ios::binary);if(!out)throw std::runtime_error("Report write failed");out.write(f.second.data(),static_cast<std::streamsize>(f.second.size()));out.close();if(!out)throw std::runtime_error("Report close failed");std::ifstream in(p,std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(in)),{});if(in.bad()||bytes!=f.second)throw std::runtime_error("Report verification failed");}if(fs::symlink_status(dir).type()!=fs::file_type::not_found)throw std::runtime_error("Destination appeared");fs::rename(stage,dir);}catch(const std::exception& e){throw std::runtime_error(std::string("Report not published; retain staging evidence: ")+e.what());}
}
void meta(Files& files,const Metadata& m,const std::string& type,const std::string& source,const std::string& days,const Tariff* tariff,bool billing,std::optional<double> energy,std::optional<double> cost,const std::string& assumptions){
    std::string mode=billing?"unconfigured":"",fixed,rate;
    if(billing&&tariff){if(auto f=dynamic_cast<const FlatTariff*>(tariff)){mode="flat";fixed=num(f->fixed());rate=num(f->rate());}else if(auto p=dynamic_cast<const ProgressiveTariff*>(tariff)){mode="progressive";fixed=num(p->fixed());CsvRows rows;std::size_t i=0;for(const auto& s:p->slabs())rows.push_back({mode,fixed,"",std::to_string(++i),opt(s.upper),num(s.rate)});files["tariff.csv"]=encode_csv({"mode","fixed_charge_inr","flat_rate_inr_per_kwh","slab_index","cumulative_upper_kwh","slab_rate_inr_per_kwh"},rows);}else throw std::invalid_argument("Unsupported tariff");}
    files["report_metadata.csv"]=encode_csv({"report_type","dataset_id","dataset_class","source","days","tariff_mode","fixed_charge_inr","flat_rate_inr_per_kwh","total_kwh","total_cost_inr","assumptions"},{{type,m.id,cls(m),source,days,mode,fixed,rate,opt(energy),opt(cost),assumptions}});
}
void history_rows(Files& f,const Metadata& m,const History& h,const char* name){
    // Output reports are not import files. Encode bounded chunks to support a full history
    // even when the additional provenance columns make the export exceed the input limit.
    const std::vector<std::string> header={"dataset_id","dataset_class","granularity","period","source","energy_kwh"};
    std::string bytes=encode_csv(header,{});const auto prefix=bytes.size();CsvRows rows;
    auto append=[&]{if(!rows.empty()){bytes+=encode_csv(header,rows).substr(prefix);rows.clear();}};
    for(const auto& r:h){rows.push_back({m.id,cls(m),r.granularity,r.period,r.source,num(r.kwh)});if(rows.size()==1000)append();}append();f[name]=std::move(bytes);
}
void matching(const Metadata& m,const std::string& id,const std::string& classification){if(m.id!=id||cls(m)!=classification)throw std::invalid_argument("Report dataset mismatch");}
}
void export_analysis(DatasetRepository& r,int days,const fs::path& dest,bool include_bill){r.verify_saved();auto a=analyze(r.catalog(),days);auto m=r.metadata();Files f;CsvRows rows,cats;
    for(const auto& x:a.appliances){const auto* p=r.catalog().find(x.id);rows.push_back({m.id,cls(m),std::to_string(x.id),text_cell(x.name),text_cell(x.category),num(p->power_w()),std::to_string(p->quantity()),num(p->daily_hours()),num(EnergyCalculator::daily(*p)),num(x.kwh),opt(x.percent)});}
    for(const auto& x:a.categories)cats.push_back({m.id,cls(m),text_cell(x.category),num(x.kwh),opt(x.percent)});
    f["appliance_summary.csv"]=encode_csv({"dataset_id","dataset_class","id","name","category","power_w","quantity","daily_hours","daily_kwh","period_kwh","share_percent"},rows);
    f["category_summary.csv"]=encode_csv({"dataset_id","dataset_class","category","period_kwh","share_percent"},cats);
    auto bill=include_bill?estimate_bill(r.tariff(),a.total.kwh):std::nullopt;
    meta(f,m,"household_analysis","appliance_estimate",std::to_string(days),include_bill?r.tariff():nullptr,include_bill,a.total.kwh,bill,"Constant effective daily usage; estimates not verified meter readings; illustrative/user-defined tariff if confirmed; blank tariff mode means not applied; fixed charge once; taxes subsidies rebates excluded; import text columns as text");
    history_rows(f,m,r.history(),"history.csv");save(r,dest,f);
}
void export_history(DatasetRepository& r,const fs::path& dest){r.verify_saved();Files f;auto m=r.metadata();history_rows(f,m,r.history(),"history.csv");meta(f,m,"history","mixed_history_sources","",nullptr,false,std::nullopt,std::nullopt,"Per-row source; user-provided or synthetic, not independently verified");save(r,dest,f);}
void export_forecast(DatasetRepository& r,const Forecast& x,const fs::path& dest,const Tariff* tariff){r.verify_saved();auto m=r.metadata();matching(m,x.dataset_id,x.dataset_class);if(x.used.empty()||x.used.size()>365)throw std::invalid_argument("Invalid forecast window");
    auto verified=forecast(m,r.history(),x.granularity,x.history_source,x.granularity=="monthly"?x.target+"-01":x.target,static_cast<int>(x.used.size()));
    if(verified.kwh!=x.kwh||verified.target!=x.target||verified.used.size()!=x.used.size())throw std::invalid_argument("Stale or inconsistent forecast result");
    for(std::size_t i=0;i<x.used.size();++i)if(!same_key(verified.used[i],x.used[i])||verified.used[i].kwh!=x.used[i].kwh)throw std::invalid_argument("Stale or inconsistent forecast observations");
    Files f;
    f["forecast.csv"]=encode_csv({"dataset_id","dataset_class","granularity","target_period","history_source","window_size","window_start","window_end","forecast_kwh"},{{m.id,cls(m),x.granularity,x.target,x.history_source,std::to_string(x.used.size()),x.used.front().period,x.used.back().period,num(x.kwh)}});history_rows(f,m,x.used,"history_used.csv");meta(f,m,"forecast","forecast","",tariff,tariff!=nullptr,x.kwh,estimate_bill(tariff,x.kwh),"Simple moving average; monthly totals not normalized by month length; no accuracy guarantee; not actual reading; confirmed user-defined tariff only; fixed charge once; taxes subsidies rebates excluded");save(r,dest,f);}
void export_scenario(DatasetRepository& r,const Scenario& x,const fs::path& dest,const Tariff* tariff){r.verify_saved();auto m=r.metadata();matching(m,x.dataset_id,x.dataset_class);if(static_cast<bool>(x.billing)!=static_cast<bool>(tariff))throw std::invalid_argument("Scenario billing mismatch");
    std::vector<Override> overrides;for(const auto& row:x.rows)overrides.push_back({row.id,row.revised_hours});
    auto checked=compare(m,r.catalog(),x.days,overrides,tariff);
    if(checked.rows.size()!=x.rows.size()||checked.original!=x.original||checked.revised!=x.revised||checked.saved!=x.saved||checked.reduction!=x.reduction)throw std::invalid_argument("Stale or inconsistent scenario totals");
    for(std::size_t i=0;i<x.rows.size();++i){const auto& a=checked.rows[i];const auto& b=x.rows[i];if(a.id!=b.id||a.name!=b.name||a.original_hours!=b.original_hours||a.revised_hours!=b.revised_hours||a.original_kwh!=b.original_kwh||a.revised_kwh!=b.revised_kwh)throw std::invalid_argument("Stale or inconsistent scenario rows");}
    if(x.billing&&(checked.billing->original!=x.billing->original||checked.billing->revised!=x.billing->revised||checked.billing->saved!=x.billing->saved))throw std::invalid_argument("Stale or inconsistent scenario billing");
    Files f;CsvRows rows;for(const auto& a:x.rows)rows.push_back({m.id,cls(m),std::to_string(a.id),text_cell(a.name),num(a.original_hours),num(a.revised_hours),num(a.original_kwh),num(a.revised_kwh),num(a.original_kwh-a.revised_kwh)});
    f["scenario.csv"]=encode_csv({"dataset_id","dataset_class","id","name","original_hours","revised_hours","original_period_kwh","revised_period_kwh","saved_kwh"},rows);
    f["scenario_summary.csv"]=encode_csv({"dataset_id","dataset_class","baseline_kwh","revised_kwh","saved_kwh","baseline_cost_inr","revised_cost_inr","saved_cost_inr","reduction_percent"},{{m.id,cls(m),num(x.original),num(x.revised),num(x.saved),x.billing?num(x.billing->original):"",x.billing?num(x.billing->revised):"",x.billing?num(x.billing->saved):"",opt(x.reduction)}});
    meta(f,m,"scenario","scenario_estimate",std::to_string(x.days),tariff,tariff!=nullptr||r.tariff()==nullptr,x.revised,x.billing?std::optional<double>(x.billing->revised):std::nullopt,"Appliance-estimate basis; both household bills recalculated when confirmed; blank tariff mode means configured tariff not applied; user-defined tariff; fixed charge once; taxes subsidies rebates excluded");save(r,dest,f);}
void export_evaluation(DatasetRepository& r,const std::string& g,const std::string& source,const std::string& as_of,int window,const fs::path& dest){
    r.verify_saved();auto x=backtest(r.history(),g,source,as_of,window);auto m=r.metadata();Files f;
    const std::vector<std::string> header={"dataset_id","dataset_class","granularity","history_source","period","actual_kwh","predicted_kwh","absolute_error_kwh"};
    auto bytes=encode_csv(header,{});const auto prefix=bytes.size();CsvRows rows;
    auto append=[&]{if(!rows.empty()){bytes+=encode_csv(header,rows).substr(prefix);rows.clear();}};
    for(const auto& p:x.points){rows.push_back({m.id,cls(m),g,source,p.period,num(p.actual),num(p.predicted),num(p.absolute_error)});if(rows.size()==1000)append();}append();f["evaluation.csv"]=std::move(bytes);
    f["evaluation_summary.csv"]=encode_csv({"dataset_id","dataset_class","granularity","history_source","as_of","window","predictions","excluded_zero","skipped_gaps","mae_kwh","rmse_kwh","mape_percent"},{{m.id,cls(m),g,source,as_of,std::to_string(window),std::to_string(x.points.size()),std::to_string(x.excluded_zero),std::to_string(x.skipped_gaps),num(x.mae),num(x.rmse),opt(x.mape)}});
    meta(f,m,"forecast_evaluation","rolling_origin","",nullptr,false,std::nullopt,std::nullopt,"Historical backtest; prior consecutive observations only; not guaranteed future accuracy; zero actuals excluded from MAPE");save(r,dest,f);
}

}
