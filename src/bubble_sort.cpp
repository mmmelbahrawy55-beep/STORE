#include "bubble_sort.h"

namespace stockflow {

void bubbleSortByPrice(std::vector<const Product*>& view) {
    int n = static_cast<int>(view.size());
    for (int i = 0; i < n-1; ++i) {
        bool swapped = false;
        for (int j = 0; j < n-i-1; ++j) {
            if (view[j]->price > view[j+1]->price) {
                const Product* temp = view[j];
                view[j] = view[j+1];
                view[j+1] = temp;
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

} // namespace stockflow
