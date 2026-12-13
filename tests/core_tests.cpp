#include "store.h"
#include <functional>
#include <iostream>
#include <stdexcept>
using namespace stockflow;
static int checks=0;
static void check(bool condition,const char* name) {
    if(!condition) throw std::runtime_error(name);
    ++checks;
}
static void rejects(const std::function<void()>& f,const char* name) {
    try {f();} catch(const RuleError&){check(true,name);return;}
    throw std::runtime_error(name);
}
int main() {
    try {
        Store s;
        check(s.catalog().size()==0 && s.pending().at(0)==nullptr,"empty store");
        rejects([&](){s.fulfill(1001,12);},"empty queue");
        for(int id:{40,20,60,10,30,50,70}) s.add(id,"Product "+std::to_string(id),"Items",100*id,8);
        auto keys=s.index().sorted();
        for(unsigned i=1;i<keys.size();++i) check(keys[i-1]->id<keys[i]->id,"inorder traversal");
        check(s.products("#30","id",false)[0]->id==30,"BST lookup");
        check(s.products("product 3","catalog",false).size()==1,"name search");
        check(s.products("9999999999999999999","catalog",false).empty(),"long unknown id");
        rejects([&](){s.add(40,"Duplicate","Items",1,1);},"duplicate product");
        rejects([&](){s.add(51," ","Items",1,1);},"empty product name");
        auto snapshot=s.encode();
        rejects([&](){s.place("A","shop",{{40,2},{60,9}},15);},"reject oversell on final line");
        check(s.encode()==snapshot && s.index().find(40)->reserved==0,"atomic rejection");
        rejects([&](){s.place("A","shop",{{40,1},{40,1}},15);},"duplicate order line");
        int first=s.place("A","whatsapp",{{40,2},{20,1}},20);
        int second=s.place("B","shop",{{40,1}},21);
        int third=s.place("C","phone",{{60,3}},22);
        check(s.index().find(40)->available()==5 && s.index().find(40)->onHand==8,"reserve only");
        rejects([&](){s.remove(40);},"cannot delete reserved product");
        rejects([&](){s.fulfill(third,23);},"FIFO enforcement");
        rejects([&](){s.edit(40,"Renamed","Items",200,1);},"stock covers reservations");
        s.cancel(second,24);
        check(s.pending().at(0)->id==first && s.pending().at(1)->id==third,"cancel middle preserves order");
        check(s.index().find(40)->available()==6 && s.index().find(40)->onHand==8,"release reservation");
        s.edit(40,"Renamed","Items",100,9);
        check(s.pending().at(0)->lines[0].productName=="Product 40" && s.pending().at(0)->total()==10000,"price and name snapshot");
        auto restored=Store::decode(s.encode());
        check(restored->encode()==s.encode() && restored->index().find(40)->reserved==2,"save and restore");
        s.fulfill(first,25);
        check(s.index().find(40)->onHand==7 && s.index().find(40)->reserved==0,"fulfill deducts once");
        check(s.history().back().status=="fulfilled" && s.history().back().total()==10000,"closed receipt");
        s.cancel(third,26);
        s.remove(10);check(!s.index().find(10),"BST leaf");
        s.remove(20);check(!s.index().find(20) && s.index().find(30),"BST one child");
        s.remove(40);check(!s.index().find(40) && s.index().find(50),"BST root with two children");
        for(auto p:s.catalog().items())check(s.index().find(p->id)==p,"index points into live catalog");
        s.remove(70); s.add(80,"Tail","Items",3000,3);
        check(s.catalog().items().back()->id==80,"tail after deletion");
        auto prices=s.products("","price",false);
        for(unsigned i=1;i<prices.size();++i)check(prices[i-1]->price<=prices[i]->price,"bubble price order");
        check(prices[0]->id==30 && prices[1]->id==80,"stable equal price ordering");
        check(s.products("","id",true).size()==1,"low available filter");
        s.restock(80,2);check(s.products("","id",true).empty(),"restock clears warning");
        OrderQueue q;Order o,out;
        for(int id=0;id<QUEUE_CAPACITY;++id){o.id=id;check(q.enqueue(o),"fill circular buffer");}
        check(!q.enqueue(o),"full queue");
        for(int id=0;id<60;++id) check(q.dequeue(out) && out.id==id,"FIFO dequeue");
        for(int id=100;id<160;++id){o.id=id;check(q.enqueue(o),"wrap enqueue");}
        check(q.frontSlot()==60 && q.rearSlot()==59,"wrapped positions");
        check(q.cancel(125,out)&&out.id==125,"middle cancel across wrap");
        for(int id=60;id<160;++id) if(id!=125)check(q.dequeue(out)&&out.id==id,"FIFO after cancel");
        check(!q.dequeue(out) && q.frontSlot()==-1 && q.rearSlot()==-1,"queue reset");
        std::cout<<"PASS "<<checks<<" core assertions\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
