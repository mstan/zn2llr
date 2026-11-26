#include "zn2/inputs.h"
#include "zn2/nvram.h"
#include "archive_input.h"
#include "psx_sha256.h"
#include "lobby_ws/rnet_sha1.h"
#include "toml.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
struct Input {std::string id,label,patterns,path,status;int role=0;bool verified=false;};
struct Region {std::string name;uint32_t size;uint8_t fill;};
struct Rom {std::string source,file,region,sha1,transform;uint32_t size,offset;};
std::vector<Input> inputs;
std::vector<Region> regions;
std::vector<Rom> roms;
fs::path private_root,settings,manifest_file;
std::string manifest_digest,region_root,bios_file,last_error;

bool name_ok(const std::string& name) {
    return !name.empty() && name.size()<96 && name[0]>='a' && name[0]<='z' &&
        std::all_of(name.begin(),name.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';});
}
Bytes read(const fs::path& path,size_t limit) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if (!f) throw std::runtime_error("Cannot read selected input: "+path.u8string());
    auto size=f.tellg();
    if (size<0 || uint64_t(size)>limit) throw std::runtime_error("Selected input exceeds its expected size");
    Bytes b(static_cast<size_t>(size));f.seekg(0);
    if (!b.empty() && !f.read(reinterpret_cast<char*>(b.data()),b.size()))
        throw std::runtime_error("Selected input could not be read completely");
    return b;
}
std::string hex(const uint8_t* data,size_t size) {
    static const char digits[]="0123456789abcdef";
    std::string out(size*2,'0');
    for (size_t i=0;i<size;++i) {out[2*i]=digits[data[i]>>4];out[2*i+1]=digits[data[i]&15];}
    return out;
}
uint32_t integer(const toml::value& v,const char* key,uint32_t fallback=0,bool required=true) {
    auto n=v.contains(key)?toml::find<int64_t>(v,key):int64_t(fallback);
    if ((required&&!v.contains(key)) || n<0 || n>128ll*1024*1024)
        throw std::runtime_error(std::string("Invalid input manifest field: ")+key);
    return uint32_t(n);
}
std::string text(const toml::value& v,const char* key,const char* fallback="") {
    return v.contains(key)?toml::find<std::string>(v,key):std::string(fallback);
}
std::map<std::string,Bytes> validate(Input& input) {
    input.verified=false;
    if (input.path.empty()) throw std::runtime_error("Select "+input.label);
    std::map<std::string,uint32_t> wanted;
    for (const auto& rom:roms) if (rom.source==input.id)
        if (!wanted.emplace(rom.file,rom.size).second) throw std::runtime_error("Duplicate ROM input member");
    std::map<std::string,Bytes> data;
    const fs::path source=fs::u8path(input.path);
    std::string ext=source.extension().string();
    std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});
    if (ext==".zip") {
        std::string error;
        if (!PSXRecompV4::read_zip_inputs(source,wanted,data,&error)) throw std::runtime_error(error);
    } else {
        if (wanted.size()!=1) throw std::runtime_error("Select the original ZIP archive for "+input.label);
        data[wanted.begin()->first]=read(source,wanted.begin()->second);
    }
    for (const auto& rom:roms) if (rom.source==input.id) {
        const auto& bytes=data.at(rom.file);uint8_t digest[20];
        rnet_sha1(bytes.data(),bytes.size(),digest);
        if (bytes.size()!=rom.size || hex(digest,20)!=rom.sha1)
            throw std::runtime_error("Original input size/hash mismatch: "+rom.file);
    }
    input.verified=true;input.status="Verified original input";
    return data;
}
void persist() {
    toml::value table(toml::table{});
    for (const auto& input:inputs) table[input.id]=input.path;
    const auto serialized=toml::format(table);
    if (!zn2_nvram_save(settings.u8string().c_str(),reinterpret_cast<const uint8_t*>(serialized.data()),serialized.size()))
        throw std::runtime_error("Cannot remember selected original input paths");
}
int configure(const char* manifest,const char* directory) {
    try {
        if (!manifest || !directory) throw std::runtime_error("Missing board input configuration");
        manifest_file=fs::u8path(manifest);private_root=fs::u8path(directory);
        inputs.clear();regions.clear();roms.clear();region_root.clear();bios_file.clear();
        const auto raw=read(manifest_file,1024*1024);uint8_t digest[32];
        psx_sha256_compute(raw.data(),raw.size(),digest);manifest_digest=hex(digest,32);
        const auto doc=toml::parse(manifest_file.u8string());
        std::map<std::string,int> ids;
        int game_count=0,bios_count=0;
        for (const auto& value:toml::find<toml::array>(doc,"input")) {
            Input input;input.id=text(value,"id");input.label=text(value,"label");
            input.patterns=text(value,"patterns","*.zip");
            const auto role=text(value,"role");
            if (!name_ok(input.id) || input.label.empty() || !ids.emplace(input.id,1).second)
                throw std::runtime_error("Invalid or duplicate board input");
            if (role=="game") {input.role=PSX_BOARD_INPUT_GAME;++game_count;}
            else if (role=="bios") {input.role=PSX_BOARD_INPUT_BIOS;++bios_count;}
            else if (role!="aux") throw std::runtime_error("Unknown board input role");
            inputs.push_back(std::move(input));
        }
        if (game_count!=1 || bios_count!=1 || inputs.size()>16) throw std::runtime_error("Board inputs need one game and one BIOS source");
        uint64_t total=0;std::map<std::string,uint32_t> sizes;
        for (const auto& value:toml::find<toml::array>(doc,"region")) {
            Region region{text(value,"name"),integer(value,"size"),uint8_t(integer(value,"fill",255,false))};
            if (!name_ok(region.name) || !region.size || integer(value,"fill",255,false)>255 ||
                !sizes.emplace(region.name,region.size).second || (total+=region.size)>256ull*1024*1024)
                throw std::runtime_error("Invalid board region geometry");
            regions.push_back(region);
        }
        std::map<std::string,std::vector<std::pair<uint32_t,uint32_t>>> spans;
        for (const auto& value:toml::find<toml::array>(doc,"rom")) {
            Rom rom{text(value,"source"),text(value,"file"),text(value,"region"),text(value,"sha1"),
                    text(value,"transform","none"),integer(value,"size"),integer(value,"offset",0,false)};
            if (!ids.count(rom.source) || !sizes.count(rom.region) || !rom.size || rom.file.empty() ||
                rom.file.find_first_of("/\\")!=std::string::npos || rom.sha1.size()!=40 ||
                !std::all_of(rom.sha1.begin(),rom.sha1.end(),[](unsigned char c){return std::isxdigit(c)&&!(c>='A'&&c<='F');}) ||
                uint64_t(rom.offset)+rom.size>sizes[rom.region] ||
                (rom.transform!="none" && rom.transform!="swap16") || (rom.transform=="swap16" && rom.size%2))
                throw std::runtime_error("Invalid ROM identity or wiring span");
            for (auto span:spans[rom.region]) if (rom.offset<span.second && span.first<rom.offset+rom.size)
                throw std::runtime_error("Overlapping board ROM spans");
            spans[rom.region].push_back({rom.offset,rom.offset+rom.size});roms.push_back(std::move(rom));
        }
        if (roms.empty() || !sizes.count("bios")) throw std::runtime_error("Board manifest has no BIOS region");
        fs::create_directories(private_root);settings=private_root/"inputs.toml";
        if (fs::exists(settings)) {
            const auto saved=toml::parse(settings.u8string());
            for (auto& input:inputs) input.path=text(saved,input.id.c_str());
        }
        for (auto& input:inputs) {
            try {validate(input);} catch(const std::exception& e) {input.status=e.what();}
        }
        last_error.clear();return 1;
    } catch(const std::exception& e) {last_error=e.what();return 0;}
}
int count() {return int(inputs.size());}
int info(int index,PsxBoardInputInfo* out) {
    if (!out || index<0 || size_t(index)>=inputs.size()) return 0;
    const auto& i=inputs[size_t(index)];
    *out={i.id.c_str(),i.label.c_str(),i.patterns.c_str(),i.path.c_str(),i.status.c_str(),i.role,i.verified?1:0};return 1;
}
int set_input(const char* id,const char* path) {
    for (auto& input:inputs) if (id && input.id==id) {
        input.path=path?path:"";region_root.clear();bios_file.clear();
        try {validate(input);persist();last_error.clear();return 1;}
        catch(const std::exception& e) {input.status=last_error=e.what();return 0;}
    }
    last_error="Unknown board input";return 0;
}
int prepare() {
    try {
        std::map<std::string,std::map<std::string,Bytes>> originals;
        for (auto& input:inputs) {
            try {originals[input.id]=validate(input);}
            catch(const std::exception& e) {input.status=e.what();throw;}
        }
        std::map<std::string,Bytes> images;
        for (auto region:regions) images[region.name]=Bytes(region.size,region.fill);
        for (const auto& rom:roms) {
            auto bytes=originals.at(rom.source).at(rom.file);
            if (rom.transform=="swap16") for (size_t i=0;i<bytes.size();i+=2) std::swap(bytes[i],bytes[i+1]);
            std::copy(bytes.begin(),bytes.end(),images.at(rom.region).begin()+rom.offset);
        }
        const auto destination=private_root/"roms"/manifest_digest;
        fs::create_directories(destination);
        for (const auto& image:images) {
            const auto target=destination/(image.first+".bin");
            if (fs::exists(target)) {
                if (read(target,image.second.size())!=image.second) throw std::runtime_error("Existing board input cache is corrupt; preserving it");
            } else if (!zn2_nvram_save(target.u8string().c_str(),image.second.data(),image.second.size()))
                throw std::runtime_error("Cannot write validated board input cache");
        }
        region_root=destination.u8string();bios_file=(destination/"bios.bin").u8string();
        persist();last_error.clear();return 1;
    } catch(const std::exception& e) {last_error=e.what();return 0;}
}
const char* bios_path() {return bios_file.c_str();}
const char* error() {return last_error.c_str();}
}
extern "C" {
extern const PsxBoardFrontend zn2_input_frontend={configure,count,info,set_input,prepare,bios_path,error};
const char* zn2_inputs_region_root(void) {return region_root.c_str();}
}
