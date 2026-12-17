#include "wattwise/consumption_comparison.hpp"
#include "wattwise/consumption_estimator.hpp"
#include <memory>
#include "wattwise/csv_codec.hpp"
#include "wattwise/repositories.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <limits>
#include <set>
#include <stdexcept>
#include <iterator>
using namespace wattwise;
int main(int argc,char** argv){try{const double max=std::numeric_limits<double>::max();if(argc==6&&std::string(argv[1])=="estimate"){
const double value=estimate_consumption(csv_number(argv[2],0,Appliance::max_power,false),csv_integer(argv[3],1,1000),csv_number(argv[4],0,24),csv_integer(argv[5],1,366));
std::cout<<std::setprecision(17)<<"Estimated kWh: "<<value<<"\nEffective hours are full-power-equivalent; not measured consumption.\n";return 0;}
if(argc==5&&std::string(argv[1])=="reconcile"){
const auto r=reconcile_household(csv_number(argv[2],0,max),csv_number(argv[3],0,max),csv_integer(argv[4],1,366));
std::cout<<std::setprecision(17)<<"Estimated kWh: "<<r.estimated<<"\nReported household kWh: "<<r.reported<<"\nDifference kWh: "<<r.difference<<"\nAbsolute difference kWh: "<<r.absolute_difference<<"\nDeviation percent: ";if(r.deviation_percent)std::cout<<*r.deviation_percent;else std::cout<<"N/A";std::cout<<"\nNo appliance-level measurement is inferred.\n";return 0;}
if(argc>=10&&std::string(argv[1])=="efficiency"){
const Appliance a(1,"Baseline","Estimate",csv_number(argv[2],0,Appliance::max_power,false),csv_integer(argv[3],1,1000),csv_number(argv[4],0,24));
const int days=csv_integer(argv[5],1,366);const double alt=csv_number(argv[6],0,Appliance::max_power,false),total=csv_number(argv[7],0,max);
const bool confirmed=std::string(argv[8])=="--comparable";const std::string mode=argv[9];std::unique_ptr<Tariff> tariff;
if(mode=="none"&&argc==10){}
else if(mode=="flat"&&argc==12){tariff=std::make_unique<FlatTariff>(csv_number(argv[10],0,max),csv_number(argv[11],0,max));}
else if(mode=="progressive"&&argc>=13&&(argc-11)%2==0){std::vector<TariffSlab> slabs;for(int i=11;i<argc;i+=2){const auto upper=std::string(argv[i])=="unlimited"?std::nullopt:std::optional<double>(csv_number(argv[i],0,max,false));slabs.push_back({upper,csv_number(argv[i+1],0,max)});}tariff=std::make_unique<ProgressiveTariff>(slabs,csv_number(argv[10],0,max));}
else throw std::invalid_argument("Invalid tariff arguments");
const auto r=compare_efficiency(a,alt,days,total,tariff.get(),confirmed);
std::cout<<std::setprecision(17)<<"Baseline kWh: "<<r.baseline<<"\nAlternative kWh: "<<r.alternative<<"\nSavings kWh: "<<r.saved<<"\nReduction percent: ";if(r.reduction_percent)std::cout<<*r.reduction_percent;else std::cout<<"N/A";std::cout<<"\nFinancial savings INR: ";if(r.financial_savings)std::cout<<*r.financial_savings;else std::cout<<"N/A";std::cout<<"\nIllustrative comparison, not measured savings.\n";return 0;}
if(argc==4&&std::string(argv[1])=="compare"){const auto r=compare_energy(csv_number(argv[2],0,max),csv_number(argv[3],0,max));std::cout<<std::setprecision(17)<<"Difference kWh: "<<*r.difference<<"\nDeviation percent: ";if(r.deviation)std::cout<<*r.deviation;else std::cout<<"N/A";std::cout<<"\nScreening: "<<screening_label(r.screening)<<"\nIllustrative screening, not a fault or electrical safety diagnosis.\n";return 0;}
if(argc==5&&std::string(argv[1])=="import"&&std::string(argv[4])=="--create-new"){const auto path=std::filesystem::u8path(argv[2]);if(std::filesystem::file_size(path)>4U*1024U*1024U)throw std::invalid_argument("Input exceeds 4 MiB");std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Cannot read transfer");std::string bytes((std::istreambuf_iterator<char>(in)),{});if(in.bad())throw std::runtime_error("Read failure");const auto rows=parse_csv(bytes,{"dataset_class","source_id","name","category","power_w","quantity","daily_hours"});if(rows.empty()||rows.size()>1000)throw std::invalid_argument("Expected 1–1000 rows");const auto cls=rows.front()[0];if(cls!="synthetic"&&cls!="household")throw std::invalid_argument("Unknown classification");std::vector<Appliance> appliances;std::set<int> ids;for(const auto& row:rows){if(row[0]!=cls)throw std::invalid_argument("Mixed dataset classes");const int id=csv_integer(row[1],1,Appliance::max_id);if(!ids.insert(id).second)throw std::invalid_argument("Duplicate source ID");appliances.emplace_back(id,row[2],row[3],csv_number(row[4],0,Appliance::max_power,false),csv_integer(row[5],1,1000),csv_number(row[6],0,24));}auto repo=DatasetRepository::create(std::filesystem::u8path(argv[3]),cls=="synthetic"?DatasetClass::synthetic:DatasetClass::household);try{for(const auto& a:appliances)repo->add(a.name(),a.category(),a.power_w(),a.quantity(),a.daily_hours());repo->verify_saved();}catch(...){std::cerr<<"New destination may contain partial dataset; preserve evidence and inspect before reuse.\n";throw;}std::cout<<"Created new "<<cls<<" dataset with "<<appliances.size()<<" appliances. New identity and IDs; tariff/history/measurements not transferred.\n";return 0;}
std::cerr<<"Usage: studio_tool compare EXPECTED_KWH OBSERVED_KWH\n       studio_tool estimate POWER QUANTITY EFFECTIVE_HOURS DAYS\n       studio_tool reconcile ESTIMATED REPORTED DAYS\n       studio_tool efficiency POWER QUANTITY HOURS DAYS ALTERNATIVE_POWER HOUSEHOLD_KWH --comparable none|flat RATE FIXED|progressive FIXED UPPER RATE ... unlimited RATE\n       studio_tool import transfer.csv NEW_DIRECTORY --create-new\n";return 2;}catch(const std::exception& e){std::cerr<<"Rejected: "<<e.what()<<'\n';return 1;}}
