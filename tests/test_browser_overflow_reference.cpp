#include "wattwise/scenario.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace wattwise;
int main(){
    ApplianceCatalog c(DatasetContext{DatasetClass::synthetic});
    const auto id=c.add("Tiny","Test",1,1,1e-310);
    const Metadata m{"00000000000000000000000000000001",DatasetClass::synthetic,id};
    try{(void)compare(m,c,30,{{id,24}},nullptr);std::cerr<<"Expected overflow rejection\n";return 1;}
    catch(const std::overflow_error& e){std::cout<<e.what()<<'\n';}
    const auto x=compare(m,c,30,{{id,0}},nullptr);
    if(!x.reduction||*x.reduction!=100||!std::isfinite(x.original)||!(x.original>0))return 1;
    std::cout<<"Positive subnormal baseline; bounded 100 percent reduction\n2/2 passed\n";
}
