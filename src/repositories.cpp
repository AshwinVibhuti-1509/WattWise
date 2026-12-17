#include "wattwise/repositories.hpp"
#include "wattwise/csv_codec.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>
namespace wattwise {
namespace fs=std::filesystem;
namespace {
const std::vector<std::string> mh={"schema_version","dataset_id","dataset_class","appliance_high_water_id"};
const std::vector<std::string> ah={"id","name","category","power_w","quantity","daily_hours"};
const std::vector<std::string> th={"mode","fixed_charge_inr","flat_rate_inr_per_kwh","slab_index","cumulative_upper_kwh","slab_rate_inr_per_kwh"};
constexpr double max_number=std::numeric_limits<double>::max();
fs::path sibling(const fs::path& p,const char* suffix){auto result=p;result+=suffix;return result;}
bool path_exists(const fs::path& p){return fs::symlink_status(p).type()!=fs::file_type::not_found;}
// Check each component before following it, including a final link followed by / or /.
// Supported model: one process, no concurrent external path manipulation.
void require_dataset_directory(const fs::path& dir){
    if(dir.empty())throw std::runtime_error("Expected existing dataset directory");
    auto current=dir.root_path();
    for(const auto& part:dir.relative_path()){
        current/=part;
        if(fs::symlink_status(current).type()!=fs::file_type::directory)
            throw std::runtime_error("Expected existing dataset directory; symbolic-link paths unsupported");
    }
    if(fs::symlink_status(dir).type()!=fs::file_type::directory)
        throw std::runtime_error("Expected existing dataset directory; symbolic-link paths unsupported");
}
std::string read(const fs::path& p){
    if(fs::symlink_status(p).type()!=fs::file_type::regular)throw std::runtime_error("Missing or nonregular file: "+p.string());
    std::ifstream f(p,std::ios::binary); if(!f)throw std::runtime_error("Cannot read "+p.string());
    std::string s;char buffer[4096];while(f.read(buffer,sizeof buffer)||f.gcount()>0){s.append(buffer,static_cast<std::size_t>(f.gcount()));if(s.size()>1024*1024)throw std::runtime_error("CSV too large: "+p.string());}
    if(f.bad()||!f.eof())throw std::runtime_error("Read failed: "+p.string());
    return s;
}
void write_new(const fs::path& p,const std::string& bytes){
    if(path_exists(p))throw std::runtime_error("Refusing to overwrite "+p.string());
    std::ofstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Cannot create "+p.string());
    f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.flush();if(!f)throw std::runtime_error("Write failed: "+p.string());f.close();if(!f)throw std::runtime_error("Close failed: "+p.string());
    if(read(p)!=bytes)throw std::runtime_error("Write verification failed: "+p.string());
}
Metadata decode_meta(const std::string& bytes){
    const auto rows=parse_csv(bytes,mh);if(rows.size()!=1)throw std::runtime_error("metadata.csv: exactly one row required");const auto& r=rows.front();
    if(r[0]!="1"||r[1].size()!=32||r[1].find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("metadata.csv: invalid version or identity");
    DatasetClass c;if(r[2]=="synthetic")c=DatasetClass::synthetic;else if(r[2]=="household")c=DatasetClass::household;else throw std::runtime_error("metadata.csv: invalid class");
    return {r[1],c,csv_integer(r[3],0,Appliance::max_id)};
}
std::string encode_meta(const Metadata& m){return encode_csv(mh,{{"1",m.id,DatasetContext(m.classification).label(),std::to_string(m.high_water)}});}
std::vector<Appliance> decode_rows(const std::string& bytes,int mark){
    auto rows=parse_csv(bytes,ah);if(rows.size()>ApplianceCatalog::max_records)throw std::runtime_error("appliances.csv: capacity exceeded");std::vector<Appliance> result;std::set<int> ids;
    for(std::size_t i=0;i<rows.size();++i){const auto& r=rows[i];try{
        const int id=csv_integer(r[0],1,mark);if(!ids.insert(id).second)throw std::runtime_error("duplicate id");
        result.emplace_back(id,r[1],r[2],csv_number(r[3],0,Appliance::max_power,false),csv_integer(r[4],1,1000),csv_number(r[5],0,24));
    }catch(const std::exception& e){throw std::runtime_error("appliances.csv row "+std::to_string(i+2)+": "+e.what());}}
    return result;
}
std::string encode_rows(const std::vector<Appliance>& rows){CsvRows values;for(const auto& a:rows)values.push_back({std::to_string(a.id()),a.name(),a.category(),csv_decimal(a.power_w()),std::to_string(a.quantity()),csv_decimal(a.daily_hours())});return encode_csv(ah,values);}
std::unique_ptr<Tariff> decode_tariff(const std::string& bytes){
    const auto rows=parse_csv(bytes,th);if(rows.empty())return nullptr;const auto& first=rows.front();const double fixed=csv_number(first[1],0,max_number);
    if(first[0]=="flat"){
        if(rows.size()!=1||!first[3].empty()||!first[4].empty()||!first[5].empty())throw std::runtime_error("tariff.csv: malformed flat tariff");
        return std::make_unique<FlatTariff>(csv_number(first[2],0,max_number),fixed);
    }
    if(rows.size()>64)throw std::runtime_error("tariff.csv: too many slabs");
    std::vector<TariffSlab> slabs;
    for(std::size_t i=0;i<rows.size();++i){const auto& r=rows[i];if(r[0]!="progressive"||!r[2].empty()||csv_integer(r[3],1,64)!=static_cast<int>(i+1)||csv_number(r[1],0,max_number)!=fixed)throw std::runtime_error("tariff.csv: invalid progressive row "+std::to_string(i+2));
        std::optional<double> upper;if(!r[4].empty())upper=csv_number(r[4],0,max_number,false);slabs.push_back({upper,csv_number(r[5],0,max_number)});}
    return std::make_unique<ProgressiveTariff>(std::move(slabs),fixed);
}
std::string encode_tariff(const Tariff* t){
    CsvRows rows;if(const auto* flat=dynamic_cast<const FlatTariff*>(t))rows.push_back({"flat",csv_decimal(flat->fixed()),csv_decimal(flat->rate()),"","",""});
    else if(const auto* p=dynamic_cast<const ProgressiveTariff*>(t)){if(p->slabs().empty())throw std::invalid_argument("Configured progressive tariff requires slabs");std::size_t i=0;for(const auto& s:p->slabs())rows.push_back({"progressive",csv_decimal(p->fixed()),"",std::to_string(++i),s.upper?csv_decimal(*s.upper):"",csv_decimal(s.rate)});}
    else if(t)throw std::invalid_argument("Unsupported tariff type");
    return encode_csv(th,rows);
}
void no_pending(const fs::path& p){if(path_exists(sibling(p,".tmp"))||path_exists(sibling(p,".recovery"))||path_exists(sibling(p,".pending")))throw std::runtime_error("Unresolved write evidence: "+p.string());}
Metadata authority(const fs::path& dir){
    const auto p=dir/"metadata.csv";no_pending(p);auto m=decode_meta(read(p));auto backup=sibling(p,".bak");
    if(path_exists(backup)){const auto b=decode_meta(read(backup));if(b.id!=m.id||b.classification!=m.classification||b.high_water>m.high_water)throw std::runtime_error("Metadata authority conflict");}
    for(const char* name:{"appliances.csv","appliances.csv.bak","appliances.csv.tmp","appliances.csv.damaged","appliances.csv.abandoned"}){
        std::vector<Appliance> known;
        try{if(path_exists(dir/name))known=decode_rows(read(dir/name),Appliance::max_id);}catch(const std::exception&){}
        for(const auto& a:known)if(a.id()>m.high_water)throw std::runtime_error("Known appliance row exceeds metadata mark");
    }
    return m;
}
// Single-process, same-directory staging. A leftover .tmp is an explicit
// interruption signal. Never restore old metadata after ambiguous publication.
void commit(const fs::path& p,const std::string& old,const std::string& next){
    no_pending(p);if(read(p)!=old)throw std::runtime_error("File changed externally: "+p.string());
    const auto tmp=sibling(p,".tmp"), backup=sibling(p,".bak"), pending=sibling(p,".pending");
    const bool meta=p.filename()=="metadata.csv";
    if(meta)write_new(pending,next);
    write_new(tmp,next);
    // Current file was validated and byte-compared. Replace only its backup.
    if(path_exists(backup)){if(fs::symlink_status(backup).type()!=fs::file_type::regular)throw std::runtime_error("Invalid backup path: "+backup.string());fs::remove(backup);}
    fs::rename(p,backup);
    try{fs::rename(tmp,p);}catch(...){
        // Ordinary records may restore the validated previous canonical file;
        // preserve .tmp and block subsequent writes regardless.
        if(p.filename()!="metadata.csv"&&!path_exists(p)){std::error_code ec;fs::copy_file(backup,p,ec);}
        throw;
    }
    if(read(p)!=next)throw std::runtime_error("Commit verification failed: "+p.string());
    if(meta){decode_meta(read(p));if(!fs::remove(pending))throw std::runtime_error("Cannot clear reservation evidence");}
}
std::string identity(const fs::path& dir,const std::set<std::string>& forbidden={}){
    std::set<std::string> known=forbidden;auto parent=dir.parent_path();if(parent.empty())parent=".";
    for(const auto& entry:fs::directory_iterator(parent)){
        if(!entry.is_directory())continue;
        for(const char* file:{"metadata.csv","metadata.csv.bak","metadata.csv.tmp","metadata.csv.pending"}){try{known.insert(decode_meta(read(entry.path()/file)).id);}catch(const std::exception&){} }
    }
    std::random_device rng;for(int tries=0;tries<128;++tries){std::ostringstream s;s<<std::hex<<std::setfill('0');for(int i=0;i<16;++i)s<<std::setw(2)<<(rng()&255U);if(!known.count(s.str()))return s.str();}throw std::runtime_error("Cannot generate unique local identity");
}
void initialize(const fs::path& dir,const Metadata& m,const std::vector<Appliance>& rows){
    auto parent=dir.parent_path();if(parent.empty())parent=".";require_dataset_directory(parent);
    const auto mb=encode_meta(m),ab=encode_rows(rows),tb=encode_tariff(nullptr);decode_meta(mb);decode_rows(ab,m.high_water);decode_tariff(tb);
    if(!fs::create_directory(dir))throw std::runtime_error("Destination must be a new directory");
    // Creation marker blocks ordinary open on any interrupted creation.
    write_new(dir/"metadata.csv.tmp",mb);write_new(dir/"appliances.csv",ab);write_new(dir/"tariff.csv",tb);write_new(dir/"history.csv",encode_history({}));fs::rename(dir/"metadata.csv.tmp",dir/"metadata.csv");
}
}
DatasetRepository::DatasetRepository(fs::path dir,Metadata m,std::vector<Appliance> rows,std::unique_ptr<Tariff> t):directory_(std::move(dir)),metadata_(std::move(m)),catalog_(std::make_unique<ApplianceCatalog>(DatasetContext(metadata_.classification))),tariff_(std::move(t)){
    catalog_->records_=std::move(rows);catalog_->high_water_=metadata_.high_water;
}
std::unique_ptr<DatasetRepository> DatasetRepository::create(const fs::path& dir,DatasetClass c){DatasetContext checked(c);(void)checked;Metadata m{identity(dir),c,0};initialize(dir,m,{});return open(dir);}
std::unique_ptr<DatasetRepository> DatasetRepository::open(const fs::path& dir){
    require_dataset_directory(dir);
    auto m=authority(dir);no_pending(dir/"appliances.csv");no_pending(dir/"tariff.csv");
    auto mb=read(dir/"metadata.csv"),ab=read(dir/"appliances.csv"),tb=read(dir/"tariff.csv");auto rows=decode_rows(ab,m.high_water);auto t=decode_tariff(tb);
    auto r=std::unique_ptr<DatasetRepository>(new DatasetRepository(dir,m,std::move(rows),std::move(t)));r->metadata_bytes_=std::move(mb);r->appliance_bytes_=std::move(ab);r->tariff_bytes_=std::move(tb);no_pending(dir/"history.csv");r->history_bytes_=read(dir/"history.csv");r->history_=decode_history(r->history_bytes_);return r;
}
void DatasetRepository::verify_current(){
    if(frozen_)throw std::runtime_error("Dataset frozen; reopen or recover explicitly");
    try{require_dataset_directory(directory_);const auto m=authority(directory_);no_pending(directory_/"appliances.csv");no_pending(directory_/"tariff.csv");no_pending(directory_/"history.csv");
        if(m.id!=metadata_.id||m.classification!=metadata_.classification||m.high_water!=metadata_.high_water||read(directory_/"metadata.csv")!=metadata_bytes_||read(directory_/"appliances.csv")!=appliance_bytes_||read(directory_/"tariff.csv")!=tariff_bytes_||read(directory_/"history.csv")!=history_bytes_)throw std::runtime_error("Dataset changed; authority not established");
    }catch(...){frozen_=true;throw;}
}
void DatasetRepository::verify_saved(){verify_current();}
fs::path DatasetRepository::report_destination(const fs::path& destination) const {
    if(destination.empty() || destination.filename().empty() || destination.filename()=="." || destination.filename()=="..")
        throw std::invalid_argument("Use a new report directory name");
    // Inspect original components before canonicalization, including links before '..'.
    auto parent=destination.parent_path();
    if(parent.empty())parent=".";
    require_dataset_directory(parent);
    parent=fs::canonical(parent);
    const auto active=fs::canonical(directory_);
    const char* bases[]={"metadata.csv","appliances.csv","tariff.csv","history.csv"};
    const char* suffixes[]={"",".tmp",".bak",".pending",".recovery",".damaged",".abandoned"};
    for(auto ancestor=parent;;ancestor=ancestor.parent_path()){
        if(fs::equivalent(ancestor,active))throw std::invalid_argument("Report destination must be outside the active dataset directory");
        // Recognize other datasets even if only metadata or appliance recovery files survive.
        for(const auto* base:{"metadata.csv","appliances.csv"})
            for(const auto* suffix:suffixes)
                if(path_exists(ancestor/(std::string(base)+suffix)))
                    throw std::invalid_argument("Report destination must be outside recognized dataset directories");
        if(ancestor==ancestor.root_path())break;
    }
    auto final=parent/destination.filename();auto stage=final;stage+=".staging";
    for(const auto& candidate:{final,stage}){
        auto name=candidate.filename().u8string();
        // Reserve names conservatively on every platform, including Windows aliases.
        for(auto& c:name)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
        while(!name.empty()&&(name.back()=='.'||name.back()==' '))name.pop_back();
        for(const auto* base:bases)for(const auto* suffix:suffixes)
            if(name==std::string(base)+suffix)throw std::invalid_argument("Reserved dataset persistence name is not a report destination");
#ifdef _WIN32
        const auto raw=candidate.filename().u8string();
        if(raw.back()=='.'||raw.back()==' '||raw.find(':')!=std::string::npos)
            throw std::invalid_argument("Ambiguous Windows report directory name");
#endif
        if(path_exists(candidate))throw std::runtime_error(candidate==final?"Report destination already exists":"Report staging directory exists");
    }
    return final;
}
void DatasetRepository::save_history(History rows){validate_history(rows);auto next=encode_history(rows);decode_history(next);verify_current();try{commit(directory_/"history.csv",history_bytes_,next);}catch(...){frozen_=true;throw;}history_bytes_=std::move(next);history_=std::move(rows);}
void DatasetRepository::add_history(HistoryRecord row,const std::string& as_of){require_completed(row,as_of);auto rows=history_;rows.push_back(std::move(row));save_history(std::move(rows));}
void DatasetRepository::edit_history(const HistoryRecord& key,double kwh,const std::string& as_of){auto rows=history_;auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return same_key(r,key);});if(it==rows.end())throw std::invalid_argument("Unknown history key");require_completed(*it,as_of);it->kwh=kwh;save_history(std::move(rows));}
void DatasetRepository::remove_history(const HistoryRecord& key){auto rows=history_;auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return same_key(r,key);});if(it==rows.end())throw std::invalid_argument("Unknown history key");rows.erase(it);save_history(std::move(rows));}
void DatasetRepository::save_rows(std::vector<Appliance> rows){
    auto next=encode_rows(rows);decode_rows(next,metadata_.high_water);
    try{commit(directory_/"appliances.csv",appliance_bytes_,next);}catch(...){frozen_=true;throw;}
    appliance_bytes_=std::move(next);catalog_->records_=std::move(rows);
}
int DatasetRepository::add(std::string name,std::string category,double power,int quantity,double hours){
    if(catalog_->records_.size()>=ApplianceCatalog::max_records)throw std::length_error("Catalog full");
    if(metadata_.high_water>=Appliance::max_id)throw std::overflow_error("Dataset IDs exhausted");
    const int id=metadata_.high_water+1;Appliance a(id,std::move(name),std::move(category),power,quantity,hours);auto rows=catalog_->records_;rows.push_back(a);verify_current();
    Metadata next=metadata_;next.high_water=id;auto bytes=encode_meta(next);decode_meta(bytes);
    try{commit(directory_/"metadata.csv",metadata_bytes_,bytes);const auto reopened=authority(directory_);if(reopened.id!=next.id||reopened.classification!=next.classification||reopened.high_water!=id)throw std::runtime_error("Reservation verification failed");}catch(...){frozen_=true;throw;}
    metadata_.high_water=id;catalog_->high_water_=id;metadata_bytes_=std::move(bytes);save_rows(std::move(rows));return id;
}
bool DatasetRepository::edit(int id,std::string name,std::string category,double power,int quantity,double hours){
    if(!catalog_->find(id))return false;
    Appliance candidate(id,std::move(name),std::move(category),power,quantity,hours);auto rows=catalog_->records_;
    for(auto& a:rows){if(a.id()==id){a=candidate;break;}}verify_current();save_rows(std::move(rows));return true;
}
bool DatasetRepository::remove(int id){if(!catalog_->find(id))return false;auto rows=catalog_->records_;rows.erase(std::remove_if(rows.begin(),rows.end(),[id](const Appliance& a){return a.id()==id;}),rows.end());verify_current();save_rows(std::move(rows));return true;}
void DatasetRepository::configure(std::unique_ptr<Tariff> t){auto bytes=encode_tariff(t.get());auto verified=decode_tariff(bytes);if(static_cast<bool>(t)!=static_cast<bool>(verified))throw std::invalid_argument("Tariff serialization changed configuration presence");verify_current();try{commit(directory_/"tariff.csv",tariff_bytes_,bytes);}catch(...){frozen_=true;throw;}tariff_bytes_=std::move(bytes);tariff_=std::move(verified);}
namespace {
std::string recovery_observation(const fs::path& p){
    std::string result;
    for(const char* suffix:{"",".bak",".tmp",".pending",".recovery",".damaged",".abandoned"}){
        std::error_code ec;const auto status=fs::symlink_status(sibling(p,suffix),ec);
        result+=" ";result+=*suffix?suffix:"canonical";result+="=";
        if(status.type()==fs::file_type::not_found)result+="missing";
        else if(ec||status.type()==fs::file_type::none||status.type()==fs::file_type::unknown)result+="unavailable";
        else result+="present";
    }
    return result;
}
std::unique_ptr<DatasetRepository> restore_backup(const fs::path& dir,const fs::path& p,const std::string& bytes){
    const auto recovery=sibling(p,".recovery"), damaged=sibling(p,".damaged"),tmp=sibling(p,".tmp"),abandoned=sibling(p,".abandoned");
    if(path_exists(recovery)||path_exists(damaged)||path_exists(abandoned)||path_exists(sibling(p,".pending")))
        throw std::runtime_error("Existing diagnostic evidence; retain original and use replacement if needed");
    for(const auto& candidate:{p,tmp}){
        if(path_exists(candidate)&&fs::symlink_status(candidate).type()!=fs::file_type::regular)
            throw std::runtime_error("Unsupported recovery file path: "+candidate.string());
    }
    const char* stage="staging";
    try{
        write_new(recovery,bytes);
        stage="retaining original";
        if(path_exists(p))fs::rename(p,damaged);
        stage="retaining interrupted candidate";
        if(path_exists(tmp))fs::rename(tmp,abandoned);
        stage="publishing backup";
        fs::rename(recovery,p);
        stage="verifying recovered dataset";
        if(read(p)!=bytes)throw std::runtime_error("Recovery verification failed");
        return DatasetRepository::open(dir);
    }catch(const std::exception& e){
        throw std::runtime_error(std::string("Recovery not verified at ")+stage+": "+e.what()+
            "; partial filesystem changes possible; observed:"+recovery_observation(p)+"; retain evidence");
    }
}
}
std::unique_ptr<DatasetRepository> DatasetRepository::recover_records(const fs::path& dir){
    require_dataset_directory(dir);
    const auto m=authority(dir);const auto p=dir/"appliances.csv";
    const auto bytes=read(sibling(p,".bak"));decode_rows(bytes,m.high_water);
    no_pending(dir/"tariff.csv");decode_tariff(read(dir/"tariff.csv"));
    no_pending(dir/"history.csv");decode_history(read(dir/"history.csv"));
    return restore_backup(dir,p,bytes);
}
std::unique_ptr<DatasetRepository> DatasetRepository::recover_tariff(const fs::path& dir){
    require_dataset_directory(dir);
    const auto m=authority(dir);const auto p=dir/"tariff.csv";
    const auto bytes=read(sibling(p,".bak"));decode_tariff(bytes);
    no_pending(dir/"appliances.csv");decode_rows(read(dir/"appliances.csv"),m.high_water);
    no_pending(dir/"history.csv");decode_history(read(dir/"history.csv"));
    return restore_backup(dir,p,bytes);
}
std::unique_ptr<DatasetRepository> DatasetRepository::recover_history(const fs::path& dir){
    require_dataset_directory(dir);const auto m=authority(dir);const auto p=dir/"history.csv";
    const auto bytes=read(sibling(p,".bak"));decode_history(bytes);
    no_pending(dir/"appliances.csv");decode_rows(read(dir/"appliances.csv"),m.high_water);
    no_pending(dir/"tariff.csv");decode_tariff(read(dir/"tariff.csv"));return restore_backup(dir,p,bytes);
}
std::vector<Appliance> DatasetRepository::diagnostic_records(const fs::path& dir,bool backup){
    require_dataset_directory(dir);
    return decode_rows(read(dir/(backup?"appliances.csv.bak":"appliances.csv")),Appliance::max_id);
}
std::unique_ptr<DatasetRepository> DatasetRepository::replacement(const fs::path& src,const fs::path& dest,bool copy_backup,bool copy_rows){
    require_dataset_directory(src);
    std::set<std::string> ids;std::optional<DatasetClass> known;bool conflict=false;
    for(const char* name:{"metadata.csv","metadata.csv.bak","metadata.csv.tmp","metadata.csv.pending"}){try{
        auto rows=parse_csv(read(src/name),mh);if(rows.size()!=1)continue;const auto& row=rows.front();
        if(row[0]!="1"||row[1].size()!=32||row[1].find_first_not_of("0123456789abcdef")!=std::string::npos)continue;
        ids.insert(row[1]);std::optional<DatasetClass> c;
        if(row[2]=="synthetic")c=DatasetClass::synthetic;else if(row[2]=="household")c=DatasetClass::household;
        if(!c){conflict=true;continue;}if(known&&*known!=*c)conflict=true;known=*c;
    }catch(const std::exception&){} }
    const auto c=known&&!conflict?*known:DatasetClass::synthetic;std::vector<Appliance> rows;
    if(copy_rows)rows=decode_rows(read(src/(copy_backup?"appliances.csv.bak":"appliances.csv")),Appliance::max_id);
    int mark=0;for(const auto& a:rows)mark=std::max(mark,a.id());Metadata m{identity(dest,ids),c,mark};initialize(dest,m,rows);return open(dest);
}
}
