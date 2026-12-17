#include "wattwise/consumption_estimator.hpp"
#include "wattwise/consumption_comparison.hpp"
#include "wattwise/csv_codec.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace wattwise;
int main(){
 int passed=0, failed=0;
 auto check=[&](bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';ok?++passed:++failed;};
 auto rejects=[&](auto f,const char* name){bool ok=false;try{f();}catch(const std::exception&){ok=true;}check(ok,name);};
 auto close=[](double a,double b){return std::abs(a-b)<=1e-10;};
 const Appliance fans(1,"Fans","Cooling",75,2,8);
 check(close(estimate_consumption(75,2,8,30),36),"mandatory estimate");
 check(close(estimate_consumption(30,2,8,30),14.4),"mandatory alternative");
 check(close(estimate_consumption(75,2,8,1),1.2),"daily estimate");
 check(close(estimate_consumption(75,2,8,365),438),"annual projection");
 check(close(estimate_consumption(150,1,8,30),36),"illustrative refrigerator equivalent-hours assumption");
 check(close(estimate_consumption(75,2,4,30),18),"edited effective hours");
 check(close(estimate_consumption(1000000,1000,24,366),8784000000.0),"maximum supported estimate");
 check(estimate_consumption(75,2,0,30)==0,"zero effective hours");
 check(!std::signbit(estimate_consumption(75,2,-0.0,30)),"signed zero");
 rejects([]{estimate_consumption(0,2,8,30);},"zero rated power");
 rejects([]{estimate_consumption(75,0,8,30);},"zero quantity");
 rejects([]{estimate_consumption(75,2,25,30);},"invalid effective hours");
 rejects([]{estimate_consumption(75,2,8,367);},"invalid period");
 rejects([]{estimate_consumption(std::numeric_limits<double>::infinity(),2,8,30);},"nonfinite rating");
 rejects([]{estimate_consumption(75,2,std::numeric_limits<double>::quiet_NaN(),30);},"NaN hours");
 rejects([]{estimate_consumption(75,2,csv_number("-1e-999",0,24),30);},"lexical negative underflow");
 const auto absent=compare_efficiency(fans,30,30,142.95,nullptr,true);
 check(close(absent.baseline,36),"efficiency baseline");
 check(close(absent.alternative,14.4),"efficiency alternative");
 check(close(absent.saved,21.6),"mandatory savings");
 check(close(*absent.reduction_percent,60),"mandatory percentage");
 check(!absent.financial_savings&&!absent.baseline_bill&&!absent.revised_bill,"absent tariff");
 const FlatTariff flat(7,100),zero(0,0);
 const ProgressiveTariff progressive({{100,4},{200,6},{std::nullopt,8}},100);
 const auto billed=compare_efficiency(fans,30,30,142.95,&flat,true);
 check(close(*billed.financial_savings,151.2),"flat household bill savings");
 const auto progressiveResult=compare_efficiency(fans,30,30,110,&progressive,true);
 check(close(*progressiveResult.baseline_bill,560),"progressive baseline full bill");
 check(close(*progressiveResult.revised_bill,453.6),"progressive revised full bill");
 check(close(*progressiveResult.financial_savings,106.4),"cross-slab household savings");
 check(*compare_efficiency(fans,30,30,142.95,&zero,true).financial_savings==0,"configured zero tariff");
 rejects([&]{compare_efficiency(fans,30,30,142.95,nullptr,false);},"incompatible service rejected");
 rejects([&]{compare_efficiency(fans,30,30,1,nullptr,true);},"inconsistent household total rejected");
 const Appliance idle(2,"Idle","Other",75,2,0);
 check(!compare_efficiency(idle,30,30,0,nullptr,true).reduction_percent,"zero denominator unavailable");
 const auto worse=compare_efficiency(fans,100,30,142.95,&flat,true);
 check(worse.saved<0&&*worse.financial_savings<0,"negative savings preserved");
 check(fans.power_w()==75&&fans.daily_hours()==8&&fans.quantity()==2,"baseline not mutated");
 check(!assess_appliance(fans,30,{},{}).observed,"no fabricated observation");
 check(!assess_appliance(fans,30,{},{}).deviation,"no observation means no anomaly");
 const auto r=reconcile_household(142.95,180,30);
 check(close(r.difference,37.05)&&close(r.absolute_difference,37.05),"mandatory reconciliation");
 check(close(*r.deviation_percent,37.05/142.95*100),"mandatory relative difference");
 check(reconcile_household(180,142.95,60).difference<0,"signed difference for 60-day bill");
 check(reconcile_household(180,142.95,60).absolute_difference>0,"absolute difference");
 check(!reconcile_household(0,180,30).deviation_percent,"zero estimate unavailable");
 check(*reconcile_household(142.95,0,30).deviation_percent==-100,"zero reported consumption");
 check(!std::signbit(reconcile_household(-0.0,-0.0,30).difference),"reconciliation signed zero");
 rejects([]{reconcile_household(1e-310,1,30);},"percentage overflow");
 rejects([]{reconcile_household(1,std::numeric_limits<double>::infinity(),30);},"nonfinite bill value");
 rejects([]{reconcile_household(-1,2,30);},"negative estimate rejected");
 rejects([]{reconcile_household(1,2,0);},"invalid bill period");
 rejects([]{reconcile_household(1,csv_number("-1e-999",0,10),30);},"negative bill underflow");
 rejects([&]{const FlatTariff huge(std::numeric_limits<double>::max(),0);compare_efficiency(fans,30,30,142.95,&huge,true);},"bill overflow rejected");
 const Appliance tiny(3,"Tiny","Other",1e-310,1,1);
 rejects([&]{compare_efficiency(tiny,1,30,1,nullptr,true);},"efficiency percent overflow");
 std::cout<<passed<<'/'<<passed+failed<<" passed\n";return failed?1:0;
}
