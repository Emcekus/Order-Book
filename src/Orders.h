#pragma once
#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>

using ID = std::int64_t;
using Price = std::int64_t;
using Quantity = std::int64_t;

struct Order {
    ID id{};
    Quantity quantity{};
    Price price{};
};

struct BestOrder {
    Price price{};
    Quantity quantity{};
};

using OrderIndex = std::list<Order>::iterator;

using OrdersType = std::unordered_map<Price, std::list<Order> >;

template<typename Compare>

class Orders {
private:
    OrdersType m_orders{};
    std::map<Price, Quantity, Compare> m_price_quantities{};

public:
    OrderIndex addOrder(ID id, Price price, Quantity quantity);

    void updateOrderQuantity(const OrderIndex &idx, Quantity newQuantity);

    void removeOrder(const OrderIndex &idx);

    const Order *getFrontOrder(Price price);

    std::optional<BestOrder> bestOrder() const;

    void printOrders() const;

    size_t size() const;

    bool isEmpty() const;

    Quantity volumeAt(Price price) const;
};
