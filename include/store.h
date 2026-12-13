#pragma once
#include "linked_list.h"
#include "product_bst.h"
#include "order_queue.h"
#include <memory>
#include <stdexcept>
#include <utility>

namespace stockflow {
struct RuleError : std::runtime_error { using std::runtime_error::runtime_error; };
std::string trimmed(const std::string& text);
long long decimalInteger(const std::string& text, long long maxValue);
bool validChannel(const std::string& channel);

class Store {
    Catalog catalog_;
    ProductIndex index_;
    OrderQueue orders_;
    std::vector<Order> history_; // Closed receipts, in closing order.
    int nextProduct_ = 101, nextOrder_ = 1001;
    Product& productOrFail(int id);
    void restoreOrder(const Order& order);
public:
    int revision = 0;
    const Catalog& catalog() const { return catalog_; }
    const ProductIndex& index() const { return index_; }
    const OrderQueue& pending() const { return orders_; }
    const std::vector<Order>& history() const { return history_; }
    int add(int suggestedId, std::string name, std::string category, Money price, int stock);
    void edit(int id, std::string name, std::string category, Money price, int stock);
    void restock(int id, int units);
    void remove(int id);
    int place(std::string customer, const std::string& channel,
              const std::vector<std::pair<int,int>>& requested, std::int64_t now);
    int fulfill(int expectedId, std::int64_t now);
    int cancel(int id, std::int64_t now);
    std::vector<const Product*> products(const std::string& query,
                const std::string& sort, bool onlyLow) const;
    std::string encode() const;
    static std::unique_ptr<Store> decode(const std::string& text);
    static std::unique_ptr<Store> sampleInventory();
};
}
