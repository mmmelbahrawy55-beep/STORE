#include "interface.h"
#include <ctime>
#include <iostream>
#include <iomanip>
#include <sstream>

namespace stockflow {
struct EndInput {};
static std::string ask(const char* prompt) {
    std::cout<<prompt<<std::flush;std::string value;
    if(!std::getline(std::cin,value)) throw EndInput();
    return trimmed(value);
}
static int inputNumber(const char* prompt,int max){return static_cast<int>(decimalInteger(ask(prompt),max));}
static void showOrder(const Order& o) {
    std::cout<<"#"<<o.id<<" | "<<o.customer<<" | "<<o.status<<" | EGP "<<std::fixed<<std::setprecision(2)<<o.total()/100.0<<"\n";
    for(const auto& line:o.lines) std::cout<<"   "<<line.quantity<<" x "<<line.productName<<" @ EGP "<<line.unitPrice/100.0<<"\n";
}
static void inspect(const Store& s) {
    std::cout<<"LINKED LIST (next): ";
    for(auto p:s.catalog().items()) std::cout<<p->id<<" -> ";
    std::cout<<"null\nBST nodes (0 = no child):\n";
    for(const auto& n:s.index().structure()) std::cout<<n.id<<"  left "<<n.left<<"  right "<<n.right<<"\n";
    std::cout<<"FIFO front slot "<<s.pending().frontSlot()<<", rear slot "<<s.pending().rearSlot()<<"\n";
    for(int i=0;i<s.pending().size();++i) std::cout<<"#"<<s.pending().at(i)->id<<" ";
    std::cout<<"\n";
}
void console(Repository& repo,const std::string& shop) {
    std::cout<<"StockFlow | "<<shop<<" store\n";
    try {
        for(;;) {
            std::cout<<"\n1 Products/search  2 Add  3 Edit  4 Restock  5 Delete\n"
                     <<"6 Place order      7 Queue  8 Fulfill first  9 Cancel\n"
                     <<"10 Receipts  11 Inspect structures  0 Exit\n";
            try {
                int choice=inputNumber("> ",11); if(!choice) return;
                const Store& view=repo.read(shop);
                if(choice==1){
                    auto q=ask("Name or ID (blank = all): ");auto sort=ask("Order: catalog / id / price: ");
                    for(auto p:view.products(q,sort,false)) std::cout<<p->id<<" | "<<p->name<<" | EGP "
                        <<std::fixed<<std::setprecision(2)<<p->price/100.0<<" | stock "<<p->onHand
                        <<", reserved "<<p->reserved<<", available "<<p->available()<<"\n";
                } else if(choice==7){for(int i=0;i<view.pending().size();++i) showOrder(*view.pending().at(i));}
                else if(choice==10){for(const auto& o:view.history()) showOrder(o);}
                else if(choice==11){inspect(view);}
                else {
                    int result=repo.update(shop,view.revision,[&](Store& s)->int {
                        if(choice==6){
                            auto name=ask("Customer: ");auto channel=ask("shop / whatsapp / instagram / phone: ");
                            int count=inputNumber("Number of different products: ",MAX_LINES);
                            std::vector<std::pair<int,int>> lines;
                            for(int i=0;i<count;++i){
                                int id=inputNumber("Product ID: ",999999);
                                int qty=inputNumber("Quantity: ",1000000);lines.emplace_back(id,qty);
                            }
                            return s.place(name,channel,lines,std::time(nullptr));
                        }
                        if(choice==8){
                            auto first=s.pending().at(0);
                            if(!first) throw RuleError("Queue is empty.");
                            return s.fulfill(first->id,std::time(nullptr));
                        }
                        int id=inputNumber(choice==2?"Product ID (0 = automatic): ":"ID: ",2147483647);
                        if(choice==2 || choice==3){
                            auto name=ask("Product name: ");auto cat=ask("Category: ");
                            auto price=inputNumber("Price in piastres (100 = EGP 1): ",100000000);
                            auto stock=inputNumber("Current stock quantity: ",1000000);
                            if(choice==2) return s.add(id,name,cat,price,stock);
                            s.edit(id,name,cat,price,stock);
                        } else if(choice==4) s.restock(id,inputNumber("Units to add: ",1000000));
                        else if(choice==5) s.remove(id);
                        else if(choice==9) return s.cancel(id,std::time(nullptr));
                        return id;
                    });
                    std::cout<<"Saved #"<<result<<"\n";
                }
            } catch(const std::exception& e){std::cout<<e.what()<<"\n";}
        }
    } catch(const EndInput&) {}
}
}
