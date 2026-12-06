#include <cstdlib>

#include "OrderBook.h"

int main() {
    OrderBook ob;

    // Bids (buy orders)
    ob.buy(99, 5);
    ob.buy(98, 10);
    ob.buy(98, 10);   // second order at 98, queued behind the first
    ob.buy(97, 250000);

    // Asks (sell orders)
    ob.sell(101, 3);
    ob.sell(101, 1);  // second order at 101
    ob.sell(102, 12);
    ob.sell(1050, 1);

    ob.printBook();

    return EXIT_SUCCESS;
}