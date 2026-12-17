#include "test_support.hpp"
#include "wattwise/appliance_catalog.hpp"
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
namespace wattwise {
struct CatalogTestAccess {
    static void near_limit(ApplianceCatalog& c) {
        if (!c.records_.empty() || c.high_water_ != 0) throw std::logic_error("Test seam requires fresh catalog");
        c.high_water_ = Appliance::max_id - 1;
    }
};
}
void test_appliance(Tests& t) {
    using namespace wattwise;
    using I = std::invalid_argument;
    const auto bad_text = [&](const std::string& label, const std::string& text) {
        t.rejects<I>(label + " name", [&]{ Appliance a(1,text,"C",1,1,1); });
        t.rejects<I>(label + " category", [&]{ Appliance a(1,"N",text,1,1,1); });
    };
    bad_text("empty", ""); bad_text("space-only", "   "); bad_text("Unicode space-only", u8"\u3000\u00a0");
    bad_text("oversize", std::string(101,'a')); bad_text("NUL", std::string("a\0b",3));
    bad_text("tab", "a\tb"); bad_text("newline", "a\nb"); bad_text("carriage return", "a\rb");
    bad_text("DEL", "a\x7f"); bad_text("C1", "\xc2\x85"); bad_text("Unicode line separator", u8"\u2028");
    bad_text("lone continuation", "\x80"); bad_text("overlong", "\xc0\xaf"); bad_text("truncated", "\xe2\x82");
    bad_text("surrogate", "\xed\xa0\x80"); bad_text("above Unicode range", "\xf4\x90\x80\x80"); bad_text("bad continuation", "\xe2\x28\xa1");
    const Appliance a(1, "  Fan, \"Hall\"  ", u8" \u0915\u0942\u0932\u093f\u0902\u0917 ", 1000000, 1000, 24);
    t.check("trimmed name and punctuation", a.name() == "Fan, \"Hall\"");
    t.check("valid UTF-8 category", a.category() == u8"\u0915\u0942\u0932\u093f\u0902\u0917");
    t.check("maximum power quantity hours", a.power_w() == 1000000 && a.quantity() == 1000 && a.daily_hours() == 24);
    t.check("100 byte text", Appliance(1,std::string(100,'a'),std::string(100,'b'),1,1,0).name().size() == 100);
    t.check("Unicode trim", Appliance(1,u8"\u00a0x\u3000","c",1,1,0).name() == "x");
    std::string multibyte; for (int i=0;i<50;++i) multibyte += u8"\u00e9";
    t.check("100 UTF-8 bytes", Appliance(1,multibyte,"c",1,1,0).name() == multibyte); bad_text("102 UTF-8 bytes", multibyte+u8"\u00e9");
    Appliance original(1,"Name","Category",10,1,2);
    Appliance copied(std::move(original));
    t.check("rvalue construction preserves valid source", copied.name()=="Name" && original.name()=="Name");
    Appliance target(2,"Other","Other",20,1,3);
    target=std::move(copied);
    t.check("rvalue assignment preserves valid source", target.id()==1 && copied.id()==2 && copied.name()=="Other");
    t.check("max ID", Appliance(Appliance::max_id,"n","c",1,1,0).id() == Appliance::max_id);
    t.check("zero hours", Appliance(1,"n","c",1,1,0).daily_hours() == 0);
    const double nan=std::numeric_limits<double>::quiet_NaN(), inf=std::numeric_limits<double>::infinity();
    for (double p : {0.0,-1.0,1000001.0,nan,inf,-inf}) t.rejects<I>("invalid power", [=]{Appliance x(1,"n","c",p,1,1);});
    for (double h : {-1.0,24.01,nan,inf,-inf}) t.rejects<I>("invalid hours", [=]{Appliance x(1,"n","c",1,1,h);});
    for (int q : {-1,0,1001}) t.rejects<I>("invalid quantity", [=]{Appliance x(1,"n","c",1,q,1);});
    for (int id : {-1,0}) t.rejects<I>("invalid ID", [=]{Appliance x(id,"n","c",1,1,1);});
    t.rejects<I>("invalid dataset class", []{DatasetContext x(static_cast<DatasetClass>(99));});
    t.check("context not assignable", !std::is_copy_assignable<DatasetContext>::value);
    t.check("catalog not assignable", !std::is_copy_assignable<ApplianceCatalog>::value);
    ApplianceCatalog c(DatasetContext(DatasetClass::synthetic));
    t.check("empty catalog", c.records().empty() && c.high_water()==0 && c.find(1)==nullptr);
    t.check("add first", c.add("A","C",75,2,8)==1);
    t.check("add second unique", c.add("B","C",10,5,5)==2);
    t.check("find ID", c.find(1) && c.find(1)->name()=="A");
    t.check("edit stable ID", c.edit(1,"A2","D",50,1,4) && c.find(1)->id()==1 && c.find(1)->name()=="A2");
    t.rejects<I>("invalid edit rejected", [&]{c.edit(1,"new","D",-1,1,4);});
    t.check("rejected edit unchanged", c.find(1)->name()=="A2" && c.find(1)->power_w()==50 && c.high_water()==2);
    t.rejects<I>("invalid add rejected", [&]{c.add("","C",1,1,1);});
    t.check("rejected add unchanged", c.records().size()==2 && c.high_water()==2);
    t.check("unknown edit/remove/find", !c.edit(99,"N","C",1,1,1) && !c.remove(99) && !c.find(99));
    t.check("remove highest", c.remove(2) && c.high_water()==2 && !c.find(2));
    t.check("no reuse", c.add("N","C",1,1,1)==3);
    t.check("context still synthetic", c.context().classification()==DatasetClass::synthetic);
    ApplianceCatalog full(DatasetContext(DatasetClass::household));
    bool unique=true; for (int i=1;i<=1000;++i) unique = (full.add("N","C",1,1,1)==i) && unique;
    t.check("1000 unique IDs", unique && full.records().size()==1000);
    t.rejects<std::length_error>("record cap", [&]{full.add("N","C",1,1,1);});
    t.check("cap failure unchanged", full.high_water()==1000 && full.records().size()==1000);
    t.check("add after capacity freed", full.remove(1000) && full.add("N","C",1,1,1)==1001);
    ApplianceCatalog limit(DatasetContext(DatasetClass::synthetic)); CatalogTestAccess::near_limit(limit);
    t.check("issue last valid ID", limit.add("N","C",1,1,1)==Appliance::max_id);
    t.check("delete last ID", limit.remove(Appliance::max_id));
    t.rejects<std::overflow_error>("ID exhaustion", [&]{limit.add("N","C",1,1,1);});
    t.check("no wrap or reuse", limit.records().empty() && limit.high_water()==Appliance::max_id);
}
