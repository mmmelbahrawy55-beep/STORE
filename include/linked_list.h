#pragma once
#include "models.h"

namespace stockflow {

// The singly linked catalog owns the Product in each node.
class Catalog {
    struct Node { Product product; Node* next; };
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    int size_ = 0;
public:
    Catalog() = default;
    ~Catalog();
    Catalog(const Catalog&) = delete;
    Catalog& operator=(const Catalog&) = delete;
    Product* append(const Product& product);
    bool erase(int id);
    std::vector<const Product*> items() const;
    int size() const { return size_; }
};

} // namespace stockflow
