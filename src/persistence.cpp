#include "repository.h"
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include <limits>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <direct.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace stockflow {
static const char* diskError="تعذّر حفظ بيانات المتجر. تأكّد من مساحة القرص وصلاحية الكتابة.";
static std::vector<std::string> split(const std::string& row) {
    std::vector<std::string> values;
    std::size_t p=0;
    while (true) {
        auto end=row.find('\t',p);
        values.push_back(row.substr(p,end==std::string::npos?end:end-p));
        if (end==std::string::npos) break;
        p=end+1;
    }
    return values;
}
static int number(const std::string& s,int m=std::numeric_limits<int>::max()) {
    return static_cast<int>(decimalInteger(s,m));
}
static void writeOrder(std::ostream& out,const Order& o) {
    out<<"O\t"<<o.id<<'\t'<<o.status<<'\t'<<o.created<<'\t'<<o.closed<<'\t'
       <<o.customer<<'\t'<<o.channel<<'\t'<<o.lines.size()<<'\n';
    for (const auto& l:o.lines)
        out<<"L\t"<<l.productId<<'\t'<<l.quantity<<'\t'<<l.unitPrice<<'\t'<<l.productName<<'\n';
}
std::string Store::encode() const {
    std::ostringstream out;
    out<<"STOCKFLOW\t1\t"<<nextProduct_<<'\t'<<nextOrder_<<'\t'<<revision<<'\n';
    for (const Product* p:catalog_.items())
        out<<"P\t"<<p->id<<'\t'<<p->name<<'\t'<<p->category<<'\t'<<p->price<<'\t'<<p->onHand<<'\n';
    for (int i=0;i<orders_.size();++i) writeOrder(out,*orders_.at(i));
    for (const auto& order:history_) writeOrder(out,order);
    out<<"END\n";
    return out.str();
}
void Store::restoreOrder(const Order& o) {
    if (o.status=="pending") {
        if (o.closed || !orders_.enqueue(o)) throw std::runtime_error("invalid saved queue");
        for (const auto& l:o.lines) {
            Product& p=productOrFail(l.productId);
            if (l.quantity>p.available()) throw std::runtime_error("invalid saved reservation");
            p.reserved+=l.quantity;
        }
    } else {
        if (!(o.status=="fulfilled" || o.status=="cancelled") || !o.closed)
            throw std::runtime_error("invalid saved receipt");
        history_.push_back(o);
    }
}
std::unique_ptr<Store> Store::decode(const std::string& text) {
    std::istringstream in(text);
    auto row=[&]() {
        std::string s;
        if (!std::getline(in,s)) throw std::runtime_error("incomplete store file");
        return split(s);
    };
    auto head=row();
    if (head.size()!=5 || head[0]!="STOCKFLOW" || head[1]!="1")
        throw std::runtime_error("unknown store format");
    std::unique_ptr<Store> s(new Store);
    int nextProduct=number(head[2],1000000),nextOrder=number(head[3]);
    s->revision=number(head[4]);
    std::set<int> orderIds;
    while (true) {
        auto data=row();
        if (data.size()==1 && data[0]=="END") break;
        if (data.size()==6 && data[0]=="P") {
            int id=number(data[1],999999);
            if (!id) throw std::runtime_error("invalid product id");
            s->add(id,data[2],data[3],decimalInteger(data[4],100000000),number(data[5],1000000));
        } else if (data.size()==8 && data[0]=="O") {
            Order o;
            o.id=number(data[1]);o.status=data[2];o.created=decimalInteger(data[3],99999999999LL);
            o.closed=decimalInteger(data[4],99999999999LL);o.customer=data[5];o.channel=data[6];
            int lines=number(data[7],MAX_LINES);
            if (!lines || !validChannel(o.channel) || o.customer.empty() || o.id<1001 ||
                o.id>=nextOrder || !orderIds.insert(o.id).second) throw std::runtime_error("invalid order");
            std::set<int> ids;
            for (int i=0;i<lines;++i) {
                auto l=row();
                if (l.size()!=5 || l[0]!="L") throw std::runtime_error("invalid order item");
                int id=number(l[1],999999),units=number(l[2],1000000);
                if (!id || !units || !ids.insert(id).second) throw std::runtime_error("invalid order line");
                o.lines.push_back({id,units,decimalInteger(l[3],100000000),l[4]});
            }
            s->restoreOrder(o);
        } else throw std::runtime_error("invalid store record");
    }
    if (in.peek()!=std::char_traits<char>::eof() || nextProduct<1 || nextOrder<1001)
        throw std::runtime_error("invalid store footer");
    s->nextProduct_=nextProduct;s->nextOrder_=nextOrder;
    return s;
}
struct Repository::FileLock {
#ifdef _WIN32
    HANDLE handle;
    explicit FileLock(const std::string& path) {
        handle=CreateFileA(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL,nullptr);
        if (handle==INVALID_HANDLE_VALUE) throw std::runtime_error("Store folder is busy or read-only. Close the other StockFlow window first.");
    }
    ~FileLock(){CloseHandle(handle);}
#else
    int fd;
    explicit FileLock(const std::string& path) {
        fd=open(path.c_str(),O_RDWR|O_CREAT,0600);
        if (fd<0) throw std::runtime_error(diskError);
        if (flock(fd,LOCK_EX|LOCK_NB)!=0) {close(fd);throw std::runtime_error("Store folder in use. Close the other StockFlow process first.");}
    }
    ~FileLock(){close(fd);}
#endif
};
static int makeDirectory(const std::string& path) {
#ifdef _WIN32
    return _mkdir(path.c_str());
#else
    return mkdir(path.c_str(), 0700);
#endif
}

static void ensureDirectory(const std::string& path) {
    if (makeDirectory(path) != 0 && errno != EEXIST) throw std::runtime_error(diskError);
}

std::string Repository::newPresentationDirectory(const std::string& parent) {
    ensureDirectory(parent);
    const auto prefix = parent + "/show-" + std::to_string(std::time(nullptr));
    for (unsigned attempt = 1; ; ++attempt) {
        const auto folder = attempt == 1 ? prefix : prefix + "-" + std::to_string(attempt);
        if (makeDirectory(folder) == 0) return folder;
        if (errno != EEXIST) throw std::runtime_error(diskError);
    }
}

Repository::Repository(const std::string& dir): directory_(dir) {
    ensureDirectory(dir);
    lock_.reset(new FileLock(dir+"/session.lock"));
    auto load=[&](const std::string& key)->std::unique_ptr<Store> {
        const std::string path=dir+"/"+key+".stock";
        errno=0;
        std::ifstream input(path.c_str(),std::ios::binary);
        if (input) {
            std::ostringstream buffer;buffer<<input.rdbuf();
            if (input.bad()) throw std::runtime_error("Cannot read store data.");
            return Store::decode(buffer.str());
        }
        if (errno!=ENOENT) throw std::runtime_error(diskError);
        auto initial=key=="demo" ? Store::sampleInventory() : std::unique_ptr<Store>(new Store);
        save(key,*initial);
        return initial;
    };
    real_=load("real");demo_=load("demo");
}
Repository::~Repository()=default;
const Store& Repository::read(const std::string& shop) const {
    if (shop=="real") return *real_;
    if (shop=="demo") return *demo_;
    throw RuleError("اختار متجرًا صالحًا.");
}
void Repository::save(const std::string& key,const Store& store) {
    const std::string path=directory_+"/"+key+".stock",temp=path+".tmp";
    std::ofstream output(temp.c_str(),std::ios::binary|std::ios::trunc);
    output<<store.encode();
    output.close();
    if (!output) {std::remove(temp.c_str());throw std::runtime_error(diskError);}
#ifdef _WIN32
    bool ok=MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    bool ok=std::rename(temp.c_str(),path.c_str())==0;
#endif
    if (!ok) {std::remove(temp.c_str());throw std::runtime_error(diskError);}
}
int Repository::update(const std::string& shop,int expected,const std::function<int(Store&)>& action) {
    read(shop);
    auto& current=shop=="real"?real_:demo_;
    if (expected!=current->revision) throw StaleView("المتجر اتحدّث في نافذة تانية. راجع البيانات الحالية وحاول مرة تانية.");
    const std::string before=current->encode();
    try {
        int result=action(*current);
        if (current->revision==std::numeric_limits<int>::max()) throw std::runtime_error("version limit");
        ++current->revision;
        save(shop,*current);
        return result;
    } catch (const RuleError&) {
        // Domain methods validate user input before changing any record.
        throw;
    } catch (...) {
        current=Store::decode(before);
        throw;
    }
}
}
