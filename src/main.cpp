#include <chrono>
#include <iostream>

#include "OrderBook.h"

int main() {
    OrderBook ob = OrderBook();
    auto res1 = ob.sell(100, 10);
    auto res2 = ob.buy(110, 20);
    auto res3 = ob.sell(110, 5);
    auto res4 = ob.sell(120, 10);
    ob.printBook();

    return EXIT_SUCCESS;
}
