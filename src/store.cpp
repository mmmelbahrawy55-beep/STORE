#include "store.h"
#include "bubble_sort.h"
#include <cctype>
#include <limits>

namespace stockflow {
std::string trimmed(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\n\r");
    return first == std::string::npos ? "" : s.substr(first, s.find_last_not_of(" \t\n\r") - first + 1);
}
long long decimalInteger(const std::string& s, long long maxValue) {
    if (s.empty()) throw RuleError("اكتب رقمًا صحيحًا في الحقل المطلوب.");
    long long value = 0;
    for (char c : s) {
        int digit = c - '0';
        if (digit < 0 || digit > 9 || digit > maxValue || value > (maxValue-digit)/10)
            throw RuleError("الرقم خارج النطاق المسموح.");
        value = value * 10 + digit;
    }
    return value;
}
static void label(const std::string& value, unsigned maxChars, const char* message) {
    unsigned chars = 0;
    if (value.empty() || value.size() > 4 * maxChars) throw RuleError(message);
    for (unsigned char c : value) {
        if (c < 32 || c == 127) throw RuleError(message);
        if ((c & 0xc0) != 0x80) ++chars;
    }
    if (!chars || chars > maxChars) throw RuleError(message);
}
static void checkProduct(const std::string& name, const std::string& category, Money price, int stock) {
    label(name,60,"اكتب اسم المنتج في حدود ٦٠ حرفًا.");
    label(category,30,"اختر فئة للمنتج.");
    if (price < 0 || price > 100000000) throw RuleError("السعر المسموح من صفر لمليون جنيه.");
    if (stock < 0 || stock > 1000000) throw RuleError("الكمية المسموحة من صفر لمليون قطعة.");
}
bool validChannel(const std::string& c) {
    return c=="shop" || c=="whatsapp" || c=="instagram" || c=="phone";
}
Product& Store::productOrFail(int id) {
    Product* p=index_.find(id);
    if (!p) throw RuleError("كود المنتج غير موجود في المخزون.");
    return *p;
}
int Store::add(int id, std::string name, std::string category, Money price, int stock) {
    name=trimmed(name); category=trimmed(category);
    checkProduct(name,category,price,stock);
    if (catalog_.size() >= MAX_PRODUCTS) throw RuleError("اكتملت سعة قائمة المنتجات.");
    if (id == 0) {
        id = nextProduct_ <= 999999 ? nextProduct_ : 1;
        while (index_.find(id)) id = id == 999999 ? 1 : id + 1;
    }
    if (id < 1 || id > 999999) throw RuleError("اكتب كودًا من ١ إلى ٩٩٩٩٩٩.");
    if (index_.find(id)) throw RuleError("الكود ده مستخدم لمنتج تاني.");
    Product* p=catalog_.append({id,name,category,price,stock,0});
    try { index_.insert(p); }
    catch (...) { catalog_.erase(id); throw; }
    if (id >= nextProduct_) nextProduct_=id+1;
    return id;
}
void Store::edit(int id, std::string name, std::string category, Money price, int stock) {
    name=trimmed(name); category=trimmed(category);
    checkProduct(name,category,price,stock);
    Product& p=productOrFail(id);
    if (stock < p.reserved) throw RuleError("المخزون الحالي لازم يغطي الكمية المحجوزة.");
    p.name=name; p.category=category; p.price=price; p.onHand=stock;
}
void Store::restock(int id, int units) {
    Product& p=productOrFail(id);
    if (units <= 0 || units > 1000000-p.onHand) throw RuleError("راجع كمية التوريد. لازم تكون موجبة وفي حدود سعة المخزون.");
    p.onHand+=units;
}
void Store::remove(int id) {
    if (productOrFail(id).reserved) throw RuleError("المنتج محجوز لطلب منتظر. نفّذ الطلب أو الغِه الأول.");
    index_.remove(id);
    catalog_.erase(id);
}
int Store::place(std::string customer, const std::string& channel,
                 const std::vector<std::pair<int,int>>& requested, std::int64_t now) {
    customer=trimmed(customer);
    label(customer,60,"اكتب اسم العميل في حدود ٦٠ حرفًا.");
    if (!validChannel(channel)) throw RuleError("اختر مصدر الطلب.");
    if (requested.empty() || requested.size()>MAX_LINES) throw RuleError("اختر من منتج واحد إلى ٢٠ منتجًا في الطلب.");
    if (orders_.size()==QUEUE_CAPACITY) throw RuleError("طابور الطلبات ممتلئ. جهّز أقدم طلب الأول.");
    if (nextOrder_ >= std::numeric_limits<int>::max()) throw RuleError("وصل عدّاد الطلبات للحد الأقصى.");
    Order order;
    order.id=nextOrder_; order.created=now; order.customer=customer;
    order.channel=channel; order.status="pending";
    for (const auto& item : requested) {
        Product& p=productOrFail(item.first);
        if (item.second<1 || item.second>p.available())
            throw RuleError("الكمية المطلوبة من «"+p.name+"» أكبر من المتاح أو أقل من قطعة.");
        for (const auto& prior : order.lines)
            if (prior.productId==p.id) throw RuleError("المنتج متكرر. اجمع الكمية في سطر واحد.");
        order.lines.push_back({p.id,item.second,p.price,p.name});
    }
    // Every line has passed validation before any available quantity is reserved.
    if (!orders_.enqueue(order)) throw RuleError("طابور الطلبات ممتلئ.");
    for (const auto& line : order.lines) productOrFail(line.productId).reserved+=line.quantity;
    ++nextOrder_;
    return order.id;
}
int Store::fulfill(int expectedId, std::int64_t now) {
    const Order* first=orders_.at(0);
    if (!first) throw RuleError("مفيش طلبات مستنية التجهيز.");
    if (first->id!=expectedId) throw RuleError("الدور على أقدم طلب. حدّث قائمة الطلبات.");
    for (const auto& line : first->lines) {
        const Product& p=productOrFail(line.productId);
        if (p.reserved<line.quantity || p.onHand<line.quantity)
            throw std::logic_error("inconsistent reservation");
    }
    Order closed = *first;
    closed.status="fulfilled"; closed.closed=now;
    history_.push_back(closed);
    Order removed;
    orders_.dequeue(removed);
    for (const auto& line : removed.lines) {
        Product& p=productOrFail(line.productId);
        p.onHand-=line.quantity;
        p.reserved-=line.quantity;
    }
    return removed.id;
}
int Store::cancel(int id, std::int64_t now) {
    const Order* selected=nullptr;
    for (int i=0; i<orders_.size(); ++i)
        if (orders_.at(i)->id==id) { selected=orders_.at(i); break; }
    if (!selected) throw RuleError("الطلب مش موجود في قائمة الانتظار.");
    Order closed=*selected;
    closed.status="cancelled"; closed.closed=now;
    history_.push_back(closed);
    Order removed;
    orders_.cancel(id,removed);
    for (const auto& line : removed.lines) productOrFail(line.productId).reserved-=line.quantity;
    return id;
}
static std::string lowerAscii(std::string value) {
    for (char& c:value) if (c>='A' && c<='Z') c=static_cast<char>(c+('a'-'A'));
    return value;
}
std::vector<const Product*> Store::products(const std::string& query,
                                            const std::string& sort,bool onlyLow) const {
    const std::string text=lowerAscii(trimmed(query));
    const std::string digits=!text.empty() && text[0]=='#' ? text.substr(1) : text;
    std::vector<const Product*> view;
    if (!digits.empty() && digits.find_first_not_of("0123456789")==std::string::npos) {
        if (digits.size()<=6) {
            Product* p=index_.find(static_cast<int>(decimalInteger(digits,999999)));
            if (p && (!onlyLow || p->available()<=3)) view.push_back(p);
        }
        return view;
    }
    const auto candidates=sort=="id" ? index_.sorted() : catalog_.items();
    for (const Product* p:candidates) {
        if (onlyLow && p->available()>3) continue;
        if (text.empty() || lowerAscii(p->name).find(text)!=std::string::npos) view.push_back(p);
    }
    if (sort=="price") bubbleSortByPrice(view);
    return view;
}
std::unique_ptr<Store> Store::sampleInventory() {
    std::unique_ptr<Store> s(new Store);
    s->add(104,"شاحن سريع 25 وات","شواحن",35000,8);
    s->add(102,"سماعة بلوتوث","صوتيات",89500,6);
    s->add(106,"كابل شحن USB-C","كابلات",15000,19);
    s->add(101,"حامل موبايل مكتبي","حوامل",28500,3);
    s->add(103,"ماوس لاسلكي","كمبيوتر",42500,12);
    s->add(105,"باور بانك 10000","طاقة",115000,3);
    s->add(107,"كابل شحن سريع 2 متر","كابلات",19500,9);
    return s;
}
}
