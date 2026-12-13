#include "order_queue.h"
#include <utility>

namespace stockflow {

bool OrderQueue::enqueue(const Order& order) {
    if (count_ == QUEUE_CAPACITY) return false;
    slots_[slot(count_)] = order;
    ++count_;
    return true;
}

bool OrderQueue::dequeue(Order& removed) {
    if (!count_) return false;
    removed = std::move(slots_[head_]);
    head_ = (head_ + 1) % QUEUE_CAPACITY;
    if (--count_ == 0) head_ = 0;
    return true;
}

const Order* OrderQueue::at(int position) const {
    return (position >= 0 && position < count_) ? &slots_[slot(position)] : nullptr;
}

bool OrderQueue::cancel(int id, Order& removed) {
    int pos = 0;
    while (pos < count_ && at(pos)->id != id) ++pos;
    if (pos == count_) return false;
    if (pos == 0) return dequeue(removed);
    // Slide later orders forward to preserve their service order.
    removed = std::move(slots_[slot(pos)]);
    for (int i = pos; i + 1 < count_; ++i)
        slots_[slot(i)] = std::move(slots_[slot(i+1)]);
    slots_[slot(count_-1)] = Order();
    --count_;
    return true;
}

} // namespace stockflow
