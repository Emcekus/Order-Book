#include "OrderBook.h"

#include <format>
#include <iostream>
#include <ranges>

bool OrderBook::isEmpty() const {
    return m_pos.empty();
}

bool OrderBook::isEmpty(const Side side) const {
    return side == Side::bid ? m_bids.isEmpty() : m_asks.isEmpty();
}

size_t OrderBook::size() const {
    return m_pos.size();
}

size_t OrderBook::size(const Side side) const {
    return side == Side::bid ? m_bids.size() : m_asks.size();
}

const Order *OrderBook::getOrder(const ID id) const {
    const auto it{m_pos.find(id)};
    return it != m_pos.end() ? &*it->second.position : nullptr;
}

Quantity OrderBook::volumeAt(const Side side, const Price price) const {
    return side == Side::bid ? m_bids.volumeAt(price) : m_asks.volumeAt(price);
}

std::optional<Price> OrderBook::spread() const {
    const auto bestAsk = m_asks.bestOrder();
    const auto bestBid = m_bids.bestOrder();
    if (!bestAsk || !bestBid)
        return std::nullopt;
    return bestAsk->price - bestBid->price;
}

std::optional<double> OrderBook::midPrice() const {
    const auto bestAsk = m_asks.bestOrder();
    const auto bestBid = m_bids.bestOrder();
    if (!bestAsk || !bestBid)
        return std::nullopt;
    return (static_cast<double>(bestAsk->price) + static_cast<double>(bestBid->price)) / 2;
}

MatchResult OrderBook::buy(const Price price, Quantity quantity) {
    std::vector<Fill> fills{};

    const auto bestAsk{m_asks.bestOrder()};

    auto currPrice{bestAsk ? bestAsk->price : 0};

    while (bestAsk && quantity > 0 && currPrice <= price) {
        auto currOrder = m_asks.getFrontOrder(currPrice);
        if (!currOrder)
            break;
        if (currOrder->quantity <= quantity) {
            //fills partly/exactly, remove currOrder
            quantity -= currOrder->quantity;
            fills.push_back({.restingID = currOrder->id, .quantity = currOrder->quantity, .price = currPrice});
            cancelOrder(currOrder->id);
        } else {
            //fills completely, update currOrder
            fills.push_back({.restingID = currOrder->id, .quantity = quantity, .price = currPrice});
            m_asks.updateOrderQuantity(m_pos[currOrder->id].position, currOrder->quantity - quantity);
            quantity = 0;
        }

        const auto bestOrder{m_asks.bestOrder()};
        if (!bestOrder)
            break;
        if (bestOrder->price > currPrice) {
            currPrice = bestOrder->price;
        }
    }

    if (quantity > 0)
        return {.id = addOrder(price, quantity, Side::bid), .fills = fills};

    return {.id = std::nullopt, .fills = fills};
}

MatchResult OrderBook::sell(const Price price, Quantity quantity) {
    std::vector<Fill> fills{};

    const auto bestBid{m_bids.bestOrder()};

    auto currPrice{bestBid ? bestBid->price : 0};

    while (quantity > 0 && currPrice >= price) {
        const auto currOrder = m_bids.getFrontOrder(currPrice);
        if (!currOrder)
            break;
        if (currOrder->quantity <= quantity) {
            //fills partly/exactly, remove currOrder
            quantity -= currOrder->quantity;
            fills.push_back({.restingID = currOrder->id, .quantity = currOrder->quantity, .price = currPrice});
            cancelOrder(currOrder->id);
        } else {
            //fills completely, update currOrder
            fills.push_back({.restingID = currOrder->id, .quantity = quantity, .price = currPrice});
            m_bids.updateOrderQuantity(m_pos[currOrder->id].position, currOrder->quantity - quantity);
            quantity = 0;
        }

        const auto bestOrder{m_bids.bestOrder()};
        if (!bestOrder)
            break;
        if (bestOrder->price < currPrice) {
            currPrice = bestOrder->price;
        }
    }

    if (quantity > 0)
        return {.id = addOrder(price, quantity, Side::ask), .fills = fills};

    return {.id = std::nullopt, .fills = fills};
}

ID OrderBook::addOrder(const Price price, const Quantity quantity, const Side side) {
    const ID id{m_curr_id++};
    if (side == Side::ask) {
        const auto idx{m_asks.addOrder(id, price, quantity)};
        m_pos[id] = {.side = side, .position = idx};
    } else {
        const auto idx{m_bids.addOrder(id, price, quantity)};
        m_pos[id] = {.side = side, .position = idx};
    }

    return id;
}

bool OrderBook::cancelOrder(const ID id) {
    const auto &iter{m_pos.find(id)};

    if (iter == m_pos.end())
        return false;


    const auto &pos{iter->second};

    if (pos.side == Side::ask) {
        m_asks.removeOrder(pos.position);
        m_pos.erase(id);
    } else {
        m_bids.removeOrder(pos.position);
        m_pos.erase(id);
    }
    return true;
}

std::optional<MatchResult> OrderBook::modifyOrder(const ID id, const Price newPrice, const Quantity newQuantity) {
    const auto iter{m_pos.find(id)};
    if (iter == m_pos.end() || newQuantity <= 0)
        return std::nullopt;

    const OrderPos pos{iter->second};
    const Order &order{*pos.position};

    if (newPrice == order.price && newQuantity <= order.quantity) {
        if (pos.side == Side::ask)
            m_asks.updateOrderQuantity(pos.position, newQuantity);
        else
            m_bids.updateOrderQuantity(pos.position, newQuantity);
        return MatchResult{.id = id, .fills = {}};
    }

    cancelOrder(id);
    return pos.side == Side::ask
               ? sell(newPrice, newQuantity)
               : buy(newPrice, newQuantity);
}

std::optional<BestOrder> OrderBook::bestAsk() const {
    return m_asks.bestOrder();
}

std::optional<BestOrder> OrderBook::bestBid() const {
    return m_bids.bestOrder();
}

namespace {
    void printLevel(const PriceLevel &level) {
        std::cout << std::format("{:>8} x {}\n", level.price, level.quantity);
    }
}

void OrderBook::printBook() const {
    std::cout << "ASKS\n";
    for (const PriceLevel &level: m_asks.levels() | std::views::reverse)
        printLevel(level);
    std::cout << "BIDS\n";
    for (const PriceLevel &level: m_bids.levels())
        printLevel(level);
}
