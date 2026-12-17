#include "feasibility.hpp"
#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
using namespace wattwise;
namespace {
int count = 0, failures = 0;
void record(const std::string& name, bool pass) {
    ++count; if (!pass) ++failures;
    std::cout << (pass ? "PASS " : "FAIL ") << name << '\n';
}
template<class F> void equal(const std::string& name, double expected, F f) {
    try { const double actual = f(); record(name, std::isfinite(actual) && std::abs(actual-expected) <= 1e-10 * std::max(1.0, std::abs(expected))); }
    catch (...) { record(name, false); }
}
template<class E = std::invalid_argument, class F> void rejects(const std::string& name, F f) {
    try { (void)f(); record(name, false); } catch (const E&) { record(name, true); } catch (...) { record(name, false); }
}
}
int main() {
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity(), max = std::numeric_limits<double>::max();
    const std::vector<Slab> s{{50.0,4},{100.0,6},{std::nullopt,8}};
    equal("daily fan",1.2,[]{return dailyEnergy({75,2,8});});
    equal("daily LEDs",0.25,[]{return dailyEnergy({10,5,5});});
    equal("fractional hours",0.025,[]{return dailyEnergy({100,1,0.25});});
    equal("zero hours",0,[]{return dailyEnergy({100,1,0});});
    equal("24 hours",2.4,[]{return dailyEnergy({100,1,24});});
    equal("30 days",36,[]{return monthlyEnergy({75,2,8},30);});
    equal("1 day",1.2,[]{return monthlyEnergy({75,2,8},1);});
    equal("31 days",37.2,[]{return monthlyEnergy({75,2,8},31);});
    equal("28 days",33.6,[]{return monthlyEnergy({75,2,8},28);});
    equal("upper load bound",24000000,[]{return dailyEnergy({1000000,1000,24});});
    rejects("negative watts",[]{return dailyEnergy({-1,1,1});});
    rejects("zero watts",[]{return dailyEnergy({0,1,1});});
    rejects("above watt limit",[]{return dailyEnergy({1000001,1,1});});
    rejects("zero quantity",[]{return dailyEnergy({100,0,1});});
    rejects("negative quantity",[]{return dailyEnergy({100,-1,1});});
    rejects("above quantity limit",[]{return dailyEnergy({100,1001,1});});
    rejects("negative hours",[]{return dailyEnergy({100,1,-1});});
    rejects("over 24 hours",[]{return dailyEnergy({100,1,24.1});});
    rejects("NaN watts",[&]{return dailyEnergy({nan,1,1});});
    rejects("infinite hours",[&]{return dailyEnergy({100,1,inf});});
    rejects("zero days",[]{return monthlyEnergy({100,1,1},0);});
    rejects("32 days",[]{return monthlyEnergy({100,1,1},32);});
    equal("flat household",824.5,[]{return flatCost(103.5,7,100);});
    equal("flat zero energy",100,[]{return flatCost(0,7,100);});
    equal("flat zero tariff",0,[]{return flatCost(100,0,0);});
    equal("slab zero",100,[&]{return progressiveCost(0,s,100);});
    equal("slab below first",140,[&]{return progressiveCost(10,s,100);});
    equal("slab first boundary",300,[&]{return progressiveCost(50,s,100);});
    equal("slab interior",450,[&]{return progressiveCost(75,s,100);});
    equal("slab second boundary",600,[&]{return progressiveCost(100,s,100);});
    equal("slab above boundary",628,[&]{return progressiveCost(103.5,s,100);});
    equal("slab fractional boundary",600.08,[&]{return progressiveCost(100.01,s,100);});
    equal("single unlimited slab",824.5,[]{return progressiveCost(103.5,{{std::nullopt,7}},100);});
    equal("zero rate slab",100,[]{return progressiveCost(20,{{std::nullopt,0}},100);});
    rejects("flat negative energy",[]{return flatCost(-1,7,100);});
    rejects("flat negative rate",[]{return flatCost(1,-7,100);});
    rejects("flat negative fixed",[]{return flatCost(1,7,-100);});
    rejects("flat NaN",[&]{return flatCost(nan,7,100);});
    rejects("flat infinite rate",[&]{return flatCost(1,inf,100);});
    rejects<std::overflow_error>("flat multiply overflow",[&]{return flatCost(max,2,0);});
    rejects<std::overflow_error>("flat add overflow",[&]{return flatCost(max,1,max);});
    rejects("empty slabs",[]{return progressiveCost(0,{},0);});
    rejects("missing unlimited slab",[]{return progressiveCost(1,{{50,4}},0);});
    rejects("non-final unlimited",[]{return progressiveCost(1,{{std::nullopt,4},{std::nullopt,8}},0);});
    rejects("equal thresholds",[]{return progressiveCost(1,{{50,4},{50,6},{std::nullopt,8}},0);});
    rejects("descending thresholds",[]{return progressiveCost(1,{{50,4},{40,6},{std::nullopt,8}},0);});
    rejects("zero threshold",[]{return progressiveCost(1,{{0,4},{std::nullopt,8}},0);});
    rejects("NaN threshold",[&]{return progressiveCost(1,{{nan,4},{std::nullopt,8}},0);});
    rejects("infinite threshold",[&]{return progressiveCost(1,{{inf,4},{std::nullopt,8}},0);});
    rejects("negative slab rate even when unused",[]{return progressiveCost(0,{{50,4},{std::nullopt,-8}},0);});
    rejects("NaN slab rate",[&]{return progressiveCost(1,{{std::nullopt,nan}},0);});
    rejects("slab negative energy",[&]{return progressiveCost(-1,s,0);});
    rejects("slab infinite fixed",[&]{return progressiveCost(1,s,inf);});
    rejects<std::overflow_error>("slab multiply overflow",[&]{return progressiveCost(max,{{std::nullopt,2}},0);});
    rejects<std::overflow_error>("slab add overflow",[&]{return progressiveCost(max,{{std::nullopt,1}},max);});
    equal("household aggregate",103.5,[]{return monthlyEnergy({75,2,8},30)+monthlyEnergy({10,5,5},30)+monthlyEnergy({150,1,10},30)+monthlyEnergy({500,1,1},30);});
    std::cout << count-failures << '/' << count << " passed\n";
    return failures == 0 ? 0 : 1;
}
