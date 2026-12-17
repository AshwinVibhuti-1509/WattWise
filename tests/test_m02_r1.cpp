#include "test_support.hpp"
#include "wattwise/repositories.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
#include <utility>
namespace fs=std::filesystem;
using namespace wattwise;
namespace {
struct Scratch {
    fs::path path;
    Scratch(){std::random_device rng;for(int i=0;i<100;++i){path=fs::temp_directory_path()/("wattwise m02 r1 "+std::to_string(rng()));if(fs::create_directory(path))return;}throw std::runtime_error("Cannot create corrective scratch");}
    ~Scratch(){std::error_code ec;fs::remove_all(path,ec);}
};
std::string get(const fs::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Fixture read failed");return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
void put(const fs::path& p,const std::string& bytes){std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<bytes;f.close();if(!f)throw std::runtime_error("Fixture write failed");}
using Snapshot=std::map<std::string,std::pair<fs::file_type,std::string>>;
Snapshot snapshot(const fs::path& p){Snapshot s;for(const auto& e:fs::directory_iterator(p)){const auto type=e.symlink_status().type();s.emplace(e.path().filename().string(),std::make_pair(type,type==fs::file_type::regular?get(e.path()):std::string{}));}return s;}
class UnsupportedTariff final:public Tariff {public:double cost(double)const override{return 123;}};
ProgressiveTariff tariff(){return ProgressiveTariff({{100,4},{std::nullopt,6}},100);}
void verify_blocked(Tests& t,const fs::path& p,const std::string& label){
    const auto before=snapshot(p);
    t.rejects<std::runtime_error>(label+" appliance recovery rejected",[&]{DatasetRepository::recover_records(p);});
    t.rejects<std::runtime_error>(label+" tariff recovery rejected",[&]{DatasetRepository::recover_tariff(p);});
    t.check(label+" files and evidence unchanged",snapshot(p)==before);
}
}
void test_m02_r1(Tests& t){
    // WW-D005: both lvalues and rvalues copy. No invalid moved-from public state.
    auto source=tariff();ProgressiveTariff copied(source);
    t.near("D005 copy construction destination",copied.cost(150),800);
    t.near("D005 copy construction source",source.cost(150),800);
    ProgressiveTariff moved(std::move(source));
    t.check("D005 move construction retains source slabs",source.slabs().size()==2);
    t.near("D005 move construction destination",moved.cost(150),800);
    t.near("D005 move construction source",source.cost(150),800);
    ProgressiveTariff assigned({{std::nullopt,1}},0);assigned=source;
    t.near("D005 copy assignment destination",assigned.cost(150),800);
    t.near("D005 copy assignment source",source.cost(150),800);
    ProgressiveTariff move_assigned({{std::nullopt,2}},0);move_assigned=std::move(source);
    t.near("D005 move assignment destination",move_assigned.cost(150),800);
    t.near("D005 move assignment source",source.cost(150),800);
    const auto& self=source;source=self;t.near("D005 self copy assignment",source.cost(150),800);
    auto& self_move=source;source=std::move(self_move);t.near("D005 self move assignment",source.cost(150),800);
    Scratch s;const auto p=s.path/"tariff invariant";auto r=DatasetRepository::create(p,DatasetClass::synthetic);
    r->configure(std::make_unique<ProgressiveTariff>(source));
    t.near("D005 formerly moved source active billing",r->tariff()->cost(150),800);
    t.check("D005 progressive serialization not absent",get(p/"tariff.csv").find("progressive,")!=std::string::npos);
    auto reopened=DatasetRepository::open(p);t.check("D005 reopened progressive type",dynamic_cast<const ProgressiveTariff*>(reopened->tariff())!=nullptr);
    t.near("D005 reopened bill",reopened->tariff()->cost(150),800);reopened.reset();
    const auto before=snapshot(p);
    t.rejects<std::invalid_argument>("D005 unsupported configuration rejected",[&]{r->configure(std::make_unique<UnsupportedTariff>());});
    t.rejects<std::invalid_argument>("D005 invalid progressive constructor rejected before configure",[&]{r->configure(std::make_unique<ProgressiveTariff>(std::vector<TariffSlab>{},100));});
    t.check("D005 rejected configuration no file or evidence mutation",snapshot(p)==before);
    t.check("D005 rejected configuration active type and frozen state unchanged",dynamic_cast<const ProgressiveTariff*>(r->tariff())!=nullptr&&!r->frozen());
    t.near("D005 rejected configuration active bill unchanged",r->tariff()->cost(150),800);
    reopened=DatasetRepository::open(p);t.near("D005 rejected configuration reopened bill unchanged",reopened->tariff()->cost(150),800);reopened.reset();
    r->configure(std::make_unique<FlatTariff>(7,100));r.reset();r=DatasetRepository::open(p);t.near("D005 flat round trip",r->tariff()->cost(103.5),824.5);
    r->configure(std::make_unique<ProgressiveTariff>(std::vector<TariffSlab>{{100,0},{std::nullopt,0}},0));r.reset();r=DatasetRepository::open(p);t.check("D005 configured progressive zero round trip",dynamic_cast<const ProgressiveTariff*>(r->tariff())&&estimate_bill(r->tariff(),150)==0);
    r->configure(std::make_unique<FlatTariff>(0,0));r.reset();r=DatasetRepository::open(p);t.check("D005 configured flat zero round trip",r->tariff()&&estimate_bill(r->tariff(),150)==0);
    r->configure(nullptr);r.reset();r=DatasetRepository::open(p);t.check("D005 absent tariff round trip",!r->tariff()&&!estimate_bill(r->tariff(),150));r.reset();

    // WW-D006: ordinary recovery verifies the whole dataset before returning it.
    const auto q=s.path/"verified recovery";auto v=DatasetRepository::create(q,DatasetClass::synthetic);
    v->add("A","B",10,1,2);v->add("C","B",20,1,3);v->configure(std::make_unique<FlatTariff>(7,100));v->configure(std::make_unique<FlatTariff>(9,200));v.reset();
    const auto meta=get(q/"metadata.csv"),meta_bak=get(q/"metadata.csv.bak"),rows=get(q/"appliances.csv"),old_rows=get(q/"appliances.csv.bak"),bill=get(q/"tariff.csv"),old_bill=get(q/"tariff.csv.bak");
    put(q/"appliances.csv.tmp",rows); // constructed interruption, not a real crash
    v=DatasetRepository::recover_records(q);
    t.check("D006 verified appliance recovery returns repository",v&&v->catalog().records().size()==1&&v->metadata().high_water==2);
    t.check("D006 appliance backup and original retained",get(q/"appliances.csv")==old_rows&&get(q/"appliances.csv.bak")==old_rows&&get(q/"appliances.csv.damaged")==rows);
    t.check("D006 interrupted candidate retained",get(q/"appliances.csv.abandoned")==rows&&!fs::exists(q/"appliances.csv.tmp"));
    t.check("D006 metadata unchanged after records recovery",get(q/"metadata.csv")==meta&&get(q/"metadata.csv.bak")==meta_bak&&v->metadata().classification==DatasetClass::synthetic);v.reset();
    v=DatasetRepository::recover_tariff(q);
    t.near("D006 verified tariff recovery returns repository",v->tariff()->cost(10),170);
    t.check("D006 tariff backup and original retained",get(q/"tariff.csv")==old_bill&&get(q/"tariff.csv.bak")==old_bill&&get(q/"tariff.csv.damaged")==bill);
    t.check("D006 metadata unchanged after tariff recovery",get(q/"metadata.csv")==meta&&get(q/"metadata.csv.bak")==meta_bak&&v->metadata().high_water==2);v.reset();
    v=DatasetRepository::open(q);t.check("D006 explicit reopen verified recovered dataset",v->catalog().records().size()==1&&v->metadata().high_water==2&&v->tariff()->cost(10)==170);v.reset();
    verify_blocked(t,q,"D006 retained diagnostics");

    const auto a=s.path/"preflight";v=DatasetRepository::create(a,DatasetClass::synthetic);v->add("A","B",1,1,1);v->add("B","B",1,1,1);v->configure(std::make_unique<FlatTariff>(1,2));v->configure(std::make_unique<FlatTariff>(2,3));v.reset();
    const auto good=get(a/"metadata.csv"),backup=get(a/"metadata.csv.bak");
    fs::remove(a/"metadata.csv");verify_blocked(t,a,"D006 missing authoritative metadata");
    put(a/"metadata.csv","bad\n");verify_blocked(t,a,"D006 corrupt authoritative metadata");
    put(a/"metadata.csv",backup);verify_blocked(t,a,"D006 stale authoritative metadata");
    put(a/"metadata.csv",good);put(a/"metadata.csv.pending",good);verify_blocked(t,a,"D006 pending reservation");fs::remove(a/"metadata.csv.pending");
    put(a/"appliances.csv.pending","interrupted\n");verify_blocked(t,a,"D006 appliance pending evidence");fs::remove(a/"appliances.csv.pending");
    put(a/"tariff.csv.pending","interrupted\n");verify_blocked(t,a,"D006 tariff pending evidence");fs::remove(a/"tariff.csv.pending");
    fs::create_directory(a/"appliances.csv.tmp");verify_blocked(t,a,"D006 nonregular appliance candidate");fs::remove(a/"appliances.csv.tmp");
    fs::create_directory(a/"tariff.csv.tmp");verify_blocked(t,a,"D006 nonregular tariff candidate");fs::remove(a/"tariff.csv.tmp");
    const auto original_rows=get(a/"appliances.csv"),original_tariff=get(a/"tariff.csv");
    put(a/"tariff.csv","invalid\n");auto pre=snapshot(a);t.rejects<std::runtime_error>("D006 invalid companion tariff preflight",[&]{DatasetRepository::recover_records(a);});t.check("D006 companion tariff rejection unchanged",snapshot(a)==pre);put(a/"tariff.csv",original_tariff);
    put(a/"appliances.csv","invalid\n");pre=snapshot(a);t.rejects<std::runtime_error>("D006 invalid companion rows preflight",[&]{DatasetRepository::recover_tariff(a);});t.check("D006 companion rows rejection unchanged",snapshot(a)==pre);put(a/"appliances.csv",original_rows);
    const auto missing=s.path/"not present";
    t.rejects<std::runtime_error>("D006 missing directory record recovery",[&]{DatasetRepository::recover_records(missing);});
    t.rejects<std::runtime_error>("D006 missing directory tariff recovery",[&]{DatasetRepository::recover_tariff(missing);});
    t.check("D006 missing directory not created",!fs::exists(missing));
    t.rejects<std::runtime_error>("D006 file path recovery",[&]{DatasetRepository::recover_records(a/"metadata.csv");});
}
