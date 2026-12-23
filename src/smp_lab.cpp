#include "smp_lab.hpp"
#include <windows.h>
#include <msxml6.h>
#include <wrl/client.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <charconv>
#include <format>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <sstream>

namespace kr::lab {
namespace {
template<class T>using Ptr=Microsoft::WRL::ComPtr<T>;
using Node=Ptr<IXMLDOMNode>;
void ok(HRESULT hr){if(FAILED(hr))throw std::runtime_error("MSXML could not read this FSMP document.");}
struct String {
    BSTR data=nullptr;
    String()=default;
    explicit String(const wchar_t* value):data(SysAllocString(value)){}
    ~String(){SysFreeString(data);}
    String(const String&)=delete;
    std::string utf8()const{
        if(!data)return {};
        int n=SysStringLen(data);
        std::string s(WideCharToMultiByte(CP_UTF8,0,data,n,nullptr,0,nullptr,nullptr),'\0');
        WideCharToMultiByte(CP_UTF8,0,data,n,s.data(),int(s.size()),nullptr,nullptr);
        return s;
    }
};
struct Apartment {
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
std::string text(const Node& n){
    if(!n)return {};
    String str;ok(n->get_text(&str.data));return str.utf8();
}
Node child(const Node& parent,const wchar_t* xpath){
    Node result;
    if(parent)ok(parent->selectSingleNode(String(xpath).data,&result));
    return result;
}
std::string lower(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c+=32;
    return s;
}
int zone(std::string s){
    s=lower(s);
    if(s.contains("breast")||s.contains("pec "))return 0;
    if(s.contains("butt"))return 1;
    if(s.contains("belly"))return 2;
    if(s.contains("thigh")||s.contains("calf"))return 3;
    if(s.contains("genital")||s.contains("schlong")||s.contains("scrotum")||s.contains("testicle"))return 4;
    if(s.contains("hand")||s.contains("forearm")||s.contains("finger"))return 5;
    if(s.contains("vagina")||s.contains("pussy")||s.contains("clitoral"))return 6;
    return -1;
}
double number(const Node& n){
    auto s=text(n);auto v=s.find_first_not_of(" \r\n\t");
    double x=0;
    if(v==s.npos)throw std::runtime_error("Empty FSMP property.");
    auto end=s.data()+s.find_last_not_of(" \r\n\t")+1;
    auto [p,err]=std::from_chars(s.data()+v,end,x);
    if(err!=std::errc{}||p!=end||!std::isfinite(x)||std::abs(x)>1e9)throw std::runtime_error("Unsupported numeric FSMP property.");
    return x;
}
void put(const Node& n,double value){
    ok(n->put_text(String(std::format(L"{:.9g}",value).c_str()).data));
}
}
Edited edit(const std::string& xml,const Settings& options){
    if(xml.empty()||xml.size()>16*1024*1024||xml.contains('\0')||xml.contains("<!DOCTYPE"))
        throw std::runtime_error("Expected UTF-8 FSMP XML without DTD, up to 16 MiB.");
    for(auto& t:options)if(t.mass<1||t.mass>300||t.gravity<0||t.gravity>300||t.damping<5||t.damping>300||
        t.range<0||t.range>300||t.stiffness<0||t.stiffness>300)throw std::runtime_error("Invalid SMP slider range.");
    Apartment apartment;
    if(apartment.hr!=RPC_E_CHANGED_MODE)ok(apartment.hr);
    Ptr<IXMLDOMDocument2> doc;
    ok(CoCreateInstance(__uuidof(DOMDocument60),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&doc)));
    ok(doc->put_async(VARIANT_FALSE));ok(doc->put_resolveExternals(VARIANT_FALSE));ok(doc->put_validateOnParse(VARIANT_FALSE));
    VARIANT deny{};deny.vt=VT_BOOL;deny.boolVal=VARIANT_TRUE;ok(doc->setProperty(String(L"ProhibitDTD").data,deny));
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,xml.data(),int(xml.size()),nullptr,0);
    if(!n)throw std::runtime_error("Invalid UTF-8 XML.");
    String data;data.data=SysAllocStringLen(nullptr,n);
    if(!data.data)throw std::bad_alloc();
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,xml.data(),int(xml.size()),data.data,n);
    VARIANT_BOOL loaded=VARIANT_FALSE;ok(doc->loadXML(data.data,&loaded));
    if(!loaded)throw std::runtime_error("Invalid FSMP XML document.");
    Node root;ok(doc->selectSingleNode(String(L"/system").data,&root));
    if(!root)throw std::runtime_error("Expected an FSMP system.");
    Ptr<IXMLDOMNodeList> list;
    ok(root->selectNodes(String(L".//bone-default | .//bone | .//generic-constraint-default | .//generic-constraint").data,&list));
    Node boneDefaults,jointDefaults,element;
    Edited out;
    while(list->nextNode(element.ReleaseAndGetAddressOf())==S_OK&&element){
        String tag;ok(element->get_nodeName(&tag.data));auto s=tag.utf8();
        if(s=="bone-default"){boneDefaults=element;continue;}
        if(s=="generic-constraint-default"){jointDefaults=element;continue;}
        bool bone=s=="bone";
        auto name=text(child(element,bone?L"@name":L"@bodyA"));
        int z=zone(name);
        if(!bone&&z<0)z=zone(text(child(element,L"@bodyB")));
        auto inherited=bone?boneDefaults:jointDefaults;
        if(bone){
            auto mass=child(element,L"mass");if(!mass)mass=child(inherited,L"mass");
            if(!mass||number(mass)<=0)continue;
            if(!name.empty()&&(z<0||!options[z].freeze))out.dynamic.insert(lower(name));
        }
        if(z<0||options[z]==Tune{})continue;
        auto& tune=options[z];
        auto change=[&](const wchar_t* key,int percent,bool damp=false){
            if(percent==100)return;
            auto prop=child(element,key);bool missing=!prop;
            if(!prop){
                if(auto def=child(inherited,key))ok(def->cloneNode(VARIANT_TRUE,&prop));
                else if(std::wstring_view(key)==L"gravity-factor"){
                    Ptr<IXMLDOMElement> added;ok(doc->createElement(String(key).data,&added));
                    prop=added;put(prop,1);
                }else return;
            }
            bool changed=false;
            auto scale=[&](const Node& item){
                if(!item)return;
                double before=number(item),factor=percent*.01;
                double after=damp?std::clamp(1-(1-before)/factor,0.,.999):before*factor;
                if(after!=before){put(item,after);changed=true;}
            };
            if(bone)scale(prop);
            else for(auto axis:{L"@x",L"@y",L"@z"})scale(child(prop,axis));
            if(changed){
                ++out.changes;
                if(missing){Node added;ok(element->appendChild(prop.Get(),&added));}
            }
        };
        if(bone){
            change(L"mass",tune.freeze?0:tune.mass);
            change(L"gravity-factor",tune.gravity);
            change(L"linearDamping",tune.damping,true);change(L"angularDamping",tune.damping,true);
        }else for(auto axis:{L"linear",L"angular"}){
            auto a=std::wstring(axis);
            change((a+L"LowerLimit").c_str(),tune.range);change((a+L"UpperLimit").c_str(),tune.range);
            change((a+L"Stiffness").c_str(),tune.stiffness);change((a+L"Damping").c_str(),tune.damping);
        }
    }
    String result;ok(root->get_xml(&result.data));out.xml=result.utf8();
    return out;
}
Edited read(const std::filesystem::path& path,const Settings& options){
    namespace fs=std::filesystem;
    if(fs::is_symlink(path)||!fs::is_regular_file(path)||fs::file_size(path)>16*1024*1024)
        throw std::runtime_error("Missing or oversized SMP XML.");
    std::ifstream input(path,std::ios::binary);
    std::string s{std::istreambuf_iterator<char>(input),{}};
    return edit(s,options);
}
std::string publish(const std::filesystem::path& root,const Edited& output){
    namespace fs=std::filesystem;
    if(!output.changes||output.xml.empty())throw std::runtime_error("No supported dynamic properties changed.");
    auto folder=root/"SMP"/"Live";
    if(fs::is_symlink(root)||fs::is_symlink(root/"SMP")||fs::is_symlink(folder))throw std::runtime_error("Linked SMP output folder.");
    fs::create_directories(folder);
    auto name=std::format("Edit-{}.xml",std::chrono::system_clock::now().time_since_epoch().count());
    std::ofstream f(folder/name,std::ios::binary|std::ios::noreplace);
    f<<output.xml;f.close();
    if(!f)throw std::runtime_error("Unable to create SMP edit.");
    return "SKSE\\Plugins\\KineticRig\\SMP\\Live\\"+name;
}
Settings load(const std::filesystem::path& path){
    Settings options{};
    if(!std::filesystem::exists(path))return options;
    std::ifstream f(path);
    std::string header;std::getline(f,header);
    if(header!="KineticRig SMP 1")throw std::runtime_error("Unrecognized live SMP settings.");
    for(auto& t:options)if(!(f>>t.mass>>t.gravity>>t.damping>>t.range>>t.stiffness>>t.freeze))
        throw std::runtime_error("Incomplete live SMP settings.");
    return options;
}
void save(const std::filesystem::path& path,const Settings& options){
    if(std::filesystem::is_symlink(path)||std::filesystem::is_symlink(path.parent_path()))
        throw std::runtime_error("Linked SMP settings.");
    load(path);
    auto tmp=path;tmp+=L".tmp";
    std::ofstream file(tmp,std::ios::noreplace);
    file<<"KineticRig SMP 1\n";
    for(auto& t:options)file<<t.mass<<" "<<t.gravity<<" "<<t.damping<<" "<<t.range<<" "<<t.stiffness<<" "<<t.freeze<<"\n";
    file.close();
    if(!file||!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))
        throw std::runtime_error("Cannot publish SMP settings.");
}
}
