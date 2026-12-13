#pragma once
#include "models.h"

namespace stockflow {

// count_ distinguishes full and empty. Logical position i may wrap to slot zero.
class OrderQueue {
    Order slots_[QUEUE_CAPACITY];
    int head_ = 0, count_ = 0;
    int slot(int logical) const { return (head_ + logical) % QUEUE_CAPACITY; }
public:
    bool enqueue(const Order& order);
    bool dequeue(Order& removed);
    bool cancel(int id, Order& removed);
    const Order* at(int position) const;
    int size() const { return count_; }
    int frontSlot() const { return count_ ? head_ : -1; }
    int rearSlot() const { return count_ ? slot(count_-1) : -1; }
};

} // namespace stockflow
