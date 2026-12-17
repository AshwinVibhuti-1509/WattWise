#include "wattwise/forecast_evaluation.hpp"
#include "wattwise/scenario.hpp"
#include "wattwise/analytics.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace wattwise;
using Clock=std::chrono::steady_clock;
int main(){ApplianceCatalog catalog(DatasetContext(DatasetClass::synthetic));for(int i=0;i<1000;++i)catalog.add("Appliance "+std::to_string(i+1),"Category "+std::to_string(i%10),100,1,4);History h;for(int i=0;i<10000;++i){std::ostringstream p;p<<1000+i/12<<'-'<<std::setw(2)<<std::setfill('0')<<(i%12+1);h.push_back({"monthly",p.str(),"user_entered_estimate",static_cast<double>(i%100)});}const Metadata m{"0123456789abcdef0123456789abcdef",DatasetClass::synthetic,1000};ProgressiveTariff t({{100,4},{200,6},{std::nullopt,8}},100);auto ms=[](auto start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};std::cout<<"run,analysis_ms,scenario_ms,history_csv_roundtrip_ms,backtest_ms,total_kwh,saved_kwh,observations,predictions\n";for(int run=1;run<=3;++run){auto start=Clock::now();auto a=analyze(catalog,30);double x=ms(start);start=Clock::now();auto s=compare(m,catalog,30,{{1,2}},&t);double y=ms(start);start=Clock::now();auto rows=decode_history(encode_history(h));double z=ms(start);start=Clock::now();auto b=backtest(rows,"monthly","user_entered_estimate","2026-12-01",3);double v=ms(start);std::cout<<run<<','<<x<<','<<y<<','<<z<<','<<v<<','<<a.total.kwh<<','<<s.saved<<','<<rows.size()<<','<<b.points.size()<<'\n';if(a.total.kwh!=12000||s.saved!=6||rows.size()!=10000||b.points.size()!=9997)return 1;}return 0;}
