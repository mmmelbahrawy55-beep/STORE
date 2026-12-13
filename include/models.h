#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace stockflow {
using Money = std::int64_t; // Egyptian piastres. 1999 means EGP 19.99.
const int MAX_PRODUCTS = 1000;
const int QUEUE_CAPACITY = 100;
const int MAX_LINES = 20;
struct Product {
    int id;
    std::string name, category;
    Money price;
    int onHand, reserved;
    int available() const { return onHand - reserved; }
};
struct OrderLine {
    int productId, quantity;
    Money unitPrice;
    std::string productName;
};
struct Order {
    int id = 0;
    std::int64_t created = 0, closed = 0;
    std::string customer, channel, status;
    std::vector<OrderLine> lines;
    Money total() const;
};
}
