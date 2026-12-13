#include "linked_list.h"

namespace stockflow {

Catalog::~Catalog() {
    while (head_) {
        Node* old = head_;
        head_ = head_->next;
        delete old;
    }
}

Product* Catalog::append(const Product& product) {
    Node* node = new Node{product, nullptr};
    if (tail_) tail_->next = node;
    else head_ = node;
    tail_ = node;
    ++size_;
    return &node->product;
}

bool Catalog::erase(int id) {
    Node* previous = nullptr;
    Node* current = head_;
    while (current && current->product.id != id) {
        previous = current;
        current = current->next;
    }
    if (!current) return false;
    if (previous) previous->next = current->next;
    else head_ = current->next;
    if (current == tail_) tail_ = previous;
    delete current;
    --size_;
    return true;
}

std::vector<const Product*> Catalog::items() const {
    std::vector<const Product*> result;
    for (Node* node = head_; node; node = node->next) result.push_back(&node->product);
    return result;
}

} // namespace stockflow
