#include "Orders.h"
#include <iostream>

template<typename Compare>
bool Orders<Compare>::isEmpty() const {
    return m_orders.empty();
}

template<typename Compare>
size_t Orders<Compare>::size() const {
    size_t s{0};
    for (const auto &o: m_orders) {
        s += o.second.size();
    }
    return s;
}

template<typename Compare>
Quantity Orders<Compare>::volumeAt(const Price price) const {
    if (!m_price_quantities.contains(price))
        return 0;
    return m_price_quantities.at(price);
}

template<typename Compare>
const Order *Orders<Compare>::getFrontOrder(const Price price) {
    auto level{m_orders.find(price)};
    if (level == m_orders.end() || level->second.empty())
        return nullptr;
    return &level->second.front();
}

template<typename Compare>
void Orders<Compare>::removeOrder(const OrderIndex &idx) {
    const Price price{idx->price};

    m_price_quantities[price] -= idx->quantity;
    if (m_price_quantities[price] == 0)
        m_price_quantities.erase(price);

    m_orders[price].erase(idx);
    if (m_orders[price].empty())
        m_orders.erase(price);
}

template<typename Compare>
void Orders<Compare>::updateOrderQuantity(const OrderIndex &idx, const Quantity newQuantity) {
    m_price_quantities[idx->price] += newQuantity - idx->quantity;
    idx->quantity = newQuantity;
}

template<typename Compare>
OrderIndex Orders<Compare>::addOrder(const ID id, const Price price, const Quantity quantity) {
    m_price_quantities[price] += quantity;
    return m_orders[price].insert(m_orders[price].end(), {.id = id, .quantity = quantity, .price = price});
}

template<typename Compare>
void Orders<Compare>::printOrders() const {
    for (const auto &a: m_orders) {
        Price price = a.first;
        std::cout << "Price: " << price << ", Total quantity: " << m_price_quantities.at(price) << '\n';
        for (const Order &o: a.second) {
            std::cout << "ID: " << o.id << " Quantity: " << o.quantity << '\n';
        }
    }
}

template<typename Compare>
std::optional<BestOrder> Orders<Compare>::bestOrder() const {
    if (m_price_quantities.empty())
        return std::nullopt;
    const auto &best{*m_price_quantities.begin()};
    return BestOrder{.price = best.first, .quantity = best.second};
}

template class Orders<std::less<> >;
template class Orders<std::greater<> >;
