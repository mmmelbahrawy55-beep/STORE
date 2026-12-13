#include "models.h"

namespace stockflow {

Money Order::total() const {
    Money sum = 0;
    for (const OrderLine& line : lines) sum += line.unitPrice * line.quantity;
    return sum;
}

} // namespace stockflow
