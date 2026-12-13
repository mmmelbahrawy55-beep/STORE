#include "interface.h"
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>

namespace stockflow {
static int hexDigit(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    if (c>='A' && c<='F') return c-'A'+10;
    return -1;
}
static std::string unescape(const std::string& s) {
    std::string result;
    for (std::size_t i=0;i<s.size();++i) {
        if (s[i]=='+') result+=' ';
        else if (s[i]=='%') {
            if (i+2>=s.size()) throw RuleError("البيانات المرسلة غير مكتملة.");
            int a=hexDigit(s[i+1]),b=hexDigit(s[i+2]);
            if (a<0 || b<0) throw RuleError("ترميز البيانات غير صحيح.");
            result+=static_cast<char>(16*a+b); i+=2;
        } else result+=s[i];
    }
    return result;
}
Fields parseForm(const std::string& input) {
    Fields result;
    std::size_t start=0;
    while (start<input.size()) {
        auto end=input.find('&',start);
        const std::string pair=input.substr(start,end==std::string::npos?end:end-start);
        auto equal=pair.find('=');
        if (equal==std::string::npos) throw RuleError("صيغة البيانات غير صحيحة.");
        result.emplace(unescape(pair.substr(0,equal)),unescape(pair.substr(equal+1)));
        if (end==std::string::npos) break;
        start=end+1;
    }
    return result;
}
static std::string field(const Fields& f,const std::string& key) {
    auto it=f.find(key);
    if (f.count(key)>1) throw RuleError("أحد الحقول مكرر.");
    return it==f.end()?"":it->second;
}
static int integer(const Fields& f,const std::string& key) {
    return static_cast<int>(decimalInteger(field(f,key),std::numeric_limits<int>::max()));
}
static std::string quote(const std::string& text) {
    std::ostringstream s; s<<'"';
    for (unsigned char c:text) {
        if (c=='"' || c=='\\') s<<'\\'<<static_cast<char>(c);
        else if (c<32) s<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<int(c)<<std::dec;
        else s<<static_cast<char>(c);
    }
    s<<'"'; return s.str();
}
template<class T,class Fn> static std::string array(const T& values,Fn render) {
    std::ostringstream s; s<<'['; bool first=true;
    for (const auto& v:values) {
        if (!first) s<<',';
        first=false; s<<render(v);
    }
    s<<']'; return s.str();
}
static std::string productJson(const Product* p) {
    std::ostringstream s;
    s<<"{\"id\":"<<p->id<<",\"name\":"<<quote(p->name)<<",\"category\":"<<quote(p->category)
     <<",\"price\":"<<p->price<<",\"onHand\":"<<p->onHand<<",\"reserved\":"<<p->reserved
     <<",\"available\":"<<p->available()<<'}';
    return s.str();
}
static std::string lineJson(const OrderLine& l) {
    std::ostringstream s;
    s<<"{\"id\":"<<l.productId<<",\"quantity\":"<<l.quantity<<",\"price\":"<<l.unitPrice
     <<",\"name\":"<<quote(l.productName)<<'}'; return s.str();
}
static std::string orderJson(const Order& o) {
    std::ostringstream s;
    s<<"{\"id\":"<<o.id<<",\"created\":"<<o.created<<",\"closed\":"<<o.closed
     <<",\"customer\":"<<quote(o.customer)<<",\"channel\":"<<quote(o.channel)
     <<",\"status\":"<<quote(o.status)<<",\"total\":"<<o.total()
     <<",\"lines\":"<<array(o.lines,lineJson)<<'}';return s.str();
}
static std::string stateJson(const Store& s) {
    std::ostringstream out;
    out<<"{\"revision\":"<<s.revision<<",\"products\":"<<array(s.catalog().items(),productJson)
       <<",\"pending\":[";
    for (int i=0;i<s.pending().size();++i) {
        if (i) out<<',';
        out<<orderJson(*s.pending().at(i));
    }
    out<<"],\"history\":"<<array(s.history(),orderJson)<<'}';return out.str();
}
static int change(Store& s,const Fields& f) {
    const std::string a=field(f,"action");
    const auto now=std::time(nullptr);
    if (a=="place") {
        std::vector<std::pair<int,int>> lines;
        auto range=f.equal_range("line");
        for (auto it=range.first;it!=range.second;++it) {
            auto split=it->second.find(',');
            if (split==std::string::npos) throw RuleError("راجع المنتج والكمية.");
            lines.emplace_back(static_cast<int>(decimalInteger(it->second.substr(0,split),999999)),
                               static_cast<int>(decimalInteger(it->second.substr(split+1),1000000)));
        }
        return s.place(field(f,"customer"),field(f,"channel"),lines,now);
    }
    int id=integer(f,"id");
    if (a=="add" || a=="edit") {
        auto name=field(f,"name"),cat=field(f,"category");
        Money price=decimalInteger(field(f,"price"),100000000);
        int units=integer(f,"stock");
        if (a=="add") return s.add(id,name,cat,price,units);
        s.edit(id,name,cat,price,units);
    } else if (a=="remove") s.remove(id);
    else if (a=="restock") s.restock(id,integer(f,"quantity"));
    else if (a=="fulfill") return s.fulfill(id,now);
    else if (a=="cancel") return s.cancel(id,now);
    else throw RuleError("العملية غير معروفة.");
    return id;
}
Reply api(Repository& repo,const std::string& method,const std::string& path,const Fields& f) {
    const std::string type="application/json; charset=utf-8";
    try {
        const std::string shop=field(f,"shop");
        const Store& s=repo.read(shop);
        if (method=="GET" && path=="/api/state") return {200,type,stateJson(s)};
        if (method=="GET" && path=="/api/products") {
            return {200,type,"{\"products\":"+array(s.products(field(f,"q"),field(f,"sort"),field(f,"low")=="1"),productJson)+"}"};
        }
        if (method=="POST" && path=="/api/action") {
            int id=repo.update(shop,integer(f,"revision"),[&](Store& store){return change(store,f);});
            return {200,type,"{\"id\":"+std::to_string(id)+",\"revision\":"+std::to_string(s.revision)+"}"};
        }
        return {404,type,"{\"error\":\"الصفحة غير موجودة.\"}"};
    } catch (const StaleView& e) {return {409,type,"{\"error\":"+quote(e.what())+"}"};}
      catch (const RuleError& e) {return {422,type,"{\"error\":"+quote(e.what())+"}"};}
      catch (const std::exception&) {return {500,type,"{\"error\":\"تعذّر حفظ العملية. راجع مساحة القرص وصلاحيات مجلد البيانات.\"}"};}
}
}
