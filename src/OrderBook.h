#pragma once
#include <chrono>
#include <list>
#include <unordered_map>
#include <vector>
#include "Orders.h"

enum class Side {
    ask,
    bid
};

struct Fill {
    ID restingID{};
    Quantity quantity{};
    Price price{};
};


struct MatchResult {
    std::optional<ID> id{};
    std::vector<Fill> fills{};
};

struct OrderPos {
    Side side{};
    OrderIndex position;
};

class OrderBook {
private:
    Orders<std::less<> > m_asks;
    Orders<std::greater<> > m_bids;
    std::unordered_map<ID, OrderPos> m_pos;

    ID m_curr_id{1};

    ID addOrder(Price price, Quantity quantity, Side side);

public:
    bool cancelOrder(ID id);

    std::optional<BestOrder> bestAsk() const;

    std::optional<BestOrder> bestBid() const;

    std::optional<MatchResult> modifyOrder(ID id, Price newPrice, Quantity newQuantity);

    MatchResult buy(Price price, Quantity quantity);

    MatchResult sell(Price price, Quantity quantity);

    std::optional<Price> spread() const;

    std::optional<double> midPrice() const;

    Quantity volumeAt(Side side, Price price) const;

    const Order *getOrder(ID id) const;

    size_t size() const;

    size_t size(Side side) const;

    bool isEmpty() const;

    bool isEmpty(Side side) const;

    void printBook() const;
};
