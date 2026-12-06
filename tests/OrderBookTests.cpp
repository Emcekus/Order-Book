#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <ostream>
#include <random>
#include <string>
#include <vector>
#include "OrderBook.h"

// ---------------------------------------------------------------------------
// Comparison and printing for the book's value types, so EXPECT_EQ can compare
// them directly and print readable values on failure. They live in the global
// namespace (next to the types) so argument-dependent lookup finds them.
// If Fill or BestOrder ever get their own operator==, delete these.
// ---------------------------------------------------------------------------

bool operator==(const Fill &a, const Fill &b) {
    return a.restingID == b.restingID && a.quantity == b.quantity && a.price == b.price;
}

bool operator==(const BestOrder &a, const BestOrder &b) {
    return a.price == b.price && a.quantity == b.quantity;
}

void PrintTo(const Fill &f, std::ostream *os) {
    *os << "Fill{restingID=" << f.restingID << ", quantity=" << f.quantity << ", price=" << f.price << '}';
}

void PrintTo(const BestOrder &b, std::ostream *os) {
    *os << "BestOrder{price=" << b.price << ", quantity=" << b.quantity << '}';
}

namespace {
    BestOrder level(const Price price, const Quantity quantity) {
        return {.price = price, .quantity = quantity};
    }

    Fill fillOf(const ID restingID, const Quantity quantity, const Price price) {
        return {.restingID = restingID, .quantity = quantity, .price = price};
    }

    const char *sideName(const Side side) {
        return side == Side::bid ? "bid" : "ask";
    }

    // Places a buy that is expected to rest without trading and returns its id.
    ID restBuy(OrderBook &ob, const Price price, const Quantity quantity) {
        const auto res{ob.buy(price, quantity)};
        EXPECT_TRUE(res.fills.empty()) << "buy " << quantity << " @ " << price << " was not expected to trade";
        EXPECT_TRUE(res.id.has_value()) << "buy " << quantity << " @ " << price << " was expected to rest";
        return res.id.value_or(-1);
    }

    // Places a sell that is expected to rest without trading and returns its id.
    ID restSell(OrderBook &ob, const Price price, const Quantity quantity) {
        const auto res{ob.sell(price, quantity)};
        EXPECT_TRUE(res.fills.empty()) << "sell " << quantity << " @ " << price << " was not expected to trade";
        EXPECT_TRUE(res.id.has_value()) << "sell " << quantity << " @ " << price << " was expected to rest";
        return res.id.value_or(-1);
    }
}

// ===========================================================================
// Empty book
// ===========================================================================

TEST(EmptyBook, HasNoOrders) {
    OrderBook ob;
    EXPECT_TRUE(ob.isEmpty());
    EXPECT_TRUE(ob.isEmpty(Side::bid));
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.size(), 0u);
    EXPECT_EQ(ob.size(Side::bid), 0u);
    EXPECT_EQ(ob.size(Side::ask), 0u);
}

TEST(EmptyBook, HasNoPrices) {
    OrderBook ob;
    EXPECT_FALSE(ob.bestBid().has_value());
    EXPECT_FALSE(ob.bestAsk().has_value());
    EXPECT_FALSE(ob.spread().has_value());
    EXPECT_FALSE(ob.midPrice().has_value());
    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 0);
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 0);
}

TEST(EmptyBook, OperationsOnUnknownIdsFail) {
    OrderBook ob;
    EXPECT_EQ(ob.getOrder(1), nullptr);
    EXPECT_FALSE(ob.cancelOrder(1));
    EXPECT_FALSE(ob.modifyOrder(1, 100, 10).has_value());
    EXPECT_TRUE(ob.isEmpty());
}

// ===========================================================================
// Resting (non-matching) orders
// ===========================================================================

TEST(RestingOrders, BuyOnEmptyBookRestsAsBid) {
    OrderBook ob;
    const auto res{ob.buy(100, 10)};
    ASSERT_TRUE(res.id.has_value());
    EXPECT_TRUE(res.fills.empty());

    EXPECT_FALSE(ob.isEmpty());
    EXPECT_FALSE(ob.isEmpty(Side::bid));
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.size(), 1u);
    EXPECT_EQ(ob.size(Side::bid), 1u);
    EXPECT_EQ(ob.size(Side::ask), 0u);
    EXPECT_EQ(ob.bestBid(), level(100, 10));
    EXPECT_FALSE(ob.bestAsk().has_value());

    const Order *order{ob.getOrder(*res.id)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->id, *res.id);
    EXPECT_EQ(order->price, 100);
    EXPECT_EQ(order->quantity, 10);
}

TEST(RestingOrders, SellOnEmptyBookRestsAsAsk) {
    OrderBook ob;
    const auto res{ob.sell(100, 10)};
    ASSERT_TRUE(res.id.has_value());
    EXPECT_TRUE(res.fills.empty());

    EXPECT_FALSE(ob.isEmpty());
    EXPECT_TRUE(ob.isEmpty(Side::bid));
    EXPECT_FALSE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.size(), 1u);
    EXPECT_EQ(ob.size(Side::bid), 0u);
    EXPECT_EQ(ob.size(Side::ask), 1u);
    EXPECT_EQ(ob.bestAsk(), level(100, 10));
    EXPECT_FALSE(ob.bestBid().has_value());

    const Order *order{ob.getOrder(*res.id)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->id, *res.id);
    EXPECT_EQ(order->price, 100);
    EXPECT_EQ(order->quantity, 10);
}

TEST(RestingOrders, NonCrossingBuyAndSellBothRest) {
    OrderBook ob;
    const ID bid{restBuy(ob, 99, 10)};
    const ID ask{restSell(ob, 101, 5)};

    EXPECT_NE(bid, ask);
    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.size(Side::bid), 1u);
    EXPECT_EQ(ob.size(Side::ask), 1u);
    EXPECT_EQ(ob.bestBid(), level(99, 10));
    EXPECT_EQ(ob.bestAsk(), level(101, 5));
}

TEST(RestingOrders, BestBidIsHighestPrice) {
    OrderBook ob;
    restBuy(ob, 98, 1);
    restBuy(ob, 100, 2);
    restBuy(ob, 99, 3);
    EXPECT_EQ(ob.bestBid(), level(100, 2));
}

TEST(RestingOrders, BestAskIsLowestPrice) {
    OrderBook ob;
    restSell(ob, 102, 1);
    restSell(ob, 100, 2);
    restSell(ob, 101, 3);
    EXPECT_EQ(ob.bestAsk(), level(100, 2));
}

TEST(RestingOrders, BestLevelQuantityIsTotalOfAllOrdersAtThatPrice) {
    OrderBook ob;
    restBuy(ob, 100, 4);
    restBuy(ob, 100, 6);
    restBuy(ob, 99, 50);
    restSell(ob, 105, 1);
    restSell(ob, 105, 2);
    restSell(ob, 106, 50);

    EXPECT_EQ(ob.bestBid(), level(100, 10));
    EXPECT_EQ(ob.bestAsk(), level(105, 3));
    EXPECT_EQ(ob.size(), 6u);
    EXPECT_EQ(ob.size(Side::bid), 3u);
    EXPECT_EQ(ob.size(Side::ask), 3u);
}

TEST(RestingOrders, NonPositiveQuantityIsIgnored) {
    OrderBook ob;
    for (const Quantity quantity: {Quantity{0}, Quantity{-5}}) {
        const auto buy{ob.buy(100, quantity)};
        EXPECT_FALSE(buy.id.has_value()) << "buy quantity " << quantity;
        EXPECT_TRUE(buy.fills.empty()) << "buy quantity " << quantity;

        const auto sell{ob.sell(100, quantity)};
        EXPECT_FALSE(sell.id.has_value()) << "sell quantity " << quantity;
        EXPECT_TRUE(sell.fills.empty()) << "sell quantity " << quantity;
    }
    EXPECT_TRUE(ob.isEmpty());
}

TEST(RestingOrders, NonPositiveQuantityDoesNotTradeAgainstCrossingOrders) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 10)};
    const ID bid{restBuy(ob, 90, 10)};

    EXPECT_TRUE(ob.buy(100, 0).fills.empty());
    EXPECT_TRUE(ob.sell(90, 0).fills.empty());

    EXPECT_EQ(ob.size(), 2u);
    ASSERT_NE(ob.getOrder(ask), nullptr);
    ASSERT_NE(ob.getOrder(bid), nullptr);
    EXPECT_EQ(ob.getOrder(ask)->quantity, 10);
    EXPECT_EQ(ob.getOrder(bid)->quantity, 10);
}

// ===========================================================================
// Order ids
// ===========================================================================

TEST(OrderIds, RestingOrdersGetDistinctIdsAcrossBothSides) {
    OrderBook ob;
    std::vector<ID> ids{restBuy(ob, 99, 1), restSell(ob, 101, 1), restBuy(ob, 98, 1), restSell(ob, 102, 1)};
    std::ranges::sort(ids);
    EXPECT_EQ(std::ranges::adjacent_find(ids), ids.end());
}

TEST(OrderIds, IdOfCancelledOrderIsNotReused) {
    OrderBook ob;
    const ID first{restBuy(ob, 100, 1)};
    ASSERT_TRUE(ob.cancelOrder(first));

    const ID second{restBuy(ob, 100, 1)};
    EXPECT_NE(first, second);
    EXPECT_EQ(ob.getOrder(first), nullptr);
}

TEST(OrderIds, IdOfFilledOrderIsNotReused) {
    OrderBook ob;
    const ID first{restSell(ob, 100, 1)};
    ASSERT_EQ(ob.buy(100, 1).fills.size(), 1u);

    const ID second{restSell(ob, 100, 1)};
    EXPECT_NE(first, second);
    EXPECT_EQ(ob.getOrder(first), nullptr);
}

// ===========================================================================
// Cancel
// ===========================================================================

TEST(Cancel, RemovesRestingBid) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};

    EXPECT_TRUE(ob.cancelOrder(id));
    EXPECT_EQ(ob.getOrder(id), nullptr);
    EXPECT_TRUE(ob.isEmpty());
    EXPECT_TRUE(ob.isEmpty(Side::bid));
    EXPECT_FALSE(ob.bestBid().has_value());
    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 0);
}

TEST(Cancel, RemovesRestingAsk) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 10)};

    EXPECT_TRUE(ob.cancelOrder(id));
    EXPECT_EQ(ob.getOrder(id), nullptr);
    EXPECT_TRUE(ob.isEmpty());
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_FALSE(ob.bestAsk().has_value());
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 0);
}

TEST(Cancel, SecondCancelOfSameOrderFails) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};
    EXPECT_TRUE(ob.cancelOrder(id));
    EXPECT_FALSE(ob.cancelOrder(id));
}

TEST(Cancel, UnknownIdFailsAndLeavesBookUntouched) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};

    EXPECT_FALSE(ob.cancelOrder(id + 1000));
    EXPECT_FALSE(ob.cancelOrder(0));
    EXPECT_FALSE(ob.cancelOrder(-1));

    EXPECT_EQ(ob.size(), 1u);
    EXPECT_EQ(ob.bestBid(), level(100, 10));
    EXPECT_NE(ob.getOrder(id), nullptr);
}

TEST(Cancel, OneOrderAtLevelLeavesTheOthers) {
    OrderBook ob;
    const ID a{restSell(ob, 100, 3)};
    const ID b{restSell(ob, 100, 4)};
    const ID c{restSell(ob, 100, 5)};

    EXPECT_TRUE(ob.cancelOrder(b));

    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 8);
    EXPECT_EQ(ob.bestAsk(), level(100, 8));
    EXPECT_NE(ob.getOrder(a), nullptr);
    EXPECT_EQ(ob.getOrder(b), nullptr);
    EXPECT_NE(ob.getOrder(c), nullptr);
}

TEST(Cancel, LastOrderAtBestLevelExposesNextLevel) {
    OrderBook ob;
    const ID best{restBuy(ob, 101, 5)};
    restBuy(ob, 100, 7);

    EXPECT_TRUE(ob.cancelOrder(best));

    EXPECT_EQ(ob.bestBid(), level(100, 7));
    EXPECT_EQ(ob.volumeAt(Side::bid, 101), 0);
}

TEST(Cancel, RemainingOrdersKeepTheirTimePriority) {
    OrderBook ob;
    const ID a{restSell(ob, 100, 1)};
    const ID b{restSell(ob, 100, 1)};
    const ID c{restSell(ob, 100, 1)};

    ASSERT_TRUE(ob.cancelOrder(b));

    const auto res{ob.buy(100, 2)};
    EXPECT_EQ(res.fills, (std::vector{fillOf(a, 1, 100), fillOf(c, 1, 100)}));
}

TEST(Cancel, DoesNotAffectOtherSide) {
    OrderBook ob;
    const ID bid{restBuy(ob, 99, 5)};
    const ID ask{restSell(ob, 101, 5)};

    EXPECT_TRUE(ob.cancelOrder(bid));

    EXPECT_EQ(ob.size(Side::ask), 1u);
    EXPECT_EQ(ob.bestAsk(), level(101, 5));
    EXPECT_NE(ob.getOrder(ask), nullptr);
}

TEST(Cancel, FilledOrderCannotBeCancelled) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 5)};
    ASSERT_EQ(ob.buy(100, 5).fills.size(), 1u);

    EXPECT_FALSE(ob.cancelOrder(ask));
}

// ===========================================================================
// Matching
// ===========================================================================

TEST(Matching, RestingOrderFullyFilledIsRemoved) {
    OrderBook ob;
    const auto bid{ob.buy(100, 10)};
    ASSERT_TRUE(bid.id);

    const auto res{ob.sell(100, 10)};

    ASSERT_EQ(res.fills.size(), 1);
    EXPECT_EQ(res.fills[0].restingID, *bid.id);
    EXPECT_EQ(res.fills[0].quantity, 10);
    EXPECT_FALSE(res.id);
    EXPECT_EQ(ob.size(), 0);
    EXPECT_EQ(ob.getOrder(*bid.id), nullptr);
}

TEST(Matching, IncomingBuyFullyFillsRestingAsk) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 10)};

    const auto res{ob.buy(100, 10)};

    EXPECT_EQ(res.fills, std::vector{fillOf(ask, 10, 100)});
    EXPECT_FALSE(res.id.has_value());
    EXPECT_TRUE(ob.isEmpty());
    EXPECT_EQ(ob.getOrder(ask), nullptr);
}

TEST(Matching, BuyBelowBestAskDoesNotTrade) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 10)};

    const auto res{ob.buy(99, 10)};

    EXPECT_TRUE(res.fills.empty());
    EXPECT_TRUE(res.id.has_value());
    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.bestBid(), level(99, 10));
    EXPECT_EQ(ob.bestAsk(), level(100, 10));
    ASSERT_NE(ob.getOrder(ask), nullptr);
    EXPECT_EQ(ob.getOrder(ask)->quantity, 10);
}

TEST(Matching, SellAboveBestBidDoesNotTrade) {
    OrderBook ob;
    const ID bid{restBuy(ob, 100, 10)};

    const auto res{ob.sell(101, 10)};

    EXPECT_TRUE(res.fills.empty());
    EXPECT_TRUE(res.id.has_value());
    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.bestBid(), level(100, 10));
    EXPECT_EQ(ob.bestAsk(), level(101, 10));
    ASSERT_NE(ob.getOrder(bid), nullptr);
    EXPECT_EQ(ob.getOrder(bid)->quantity, 10);
}

TEST(Matching, BuyTradesAtRestingAskPrice) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 5)};

    const auto res{ob.buy(105, 5)};

    EXPECT_EQ(res.fills, std::vector{fillOf(ask, 5, 100)});
    EXPECT_FALSE(res.id.has_value());
}

TEST(Matching, SellTradesAtRestingBidPrice) {
    OrderBook ob;
    const ID bid{restBuy(ob, 100, 5)};

    const auto res{ob.sell(95, 5)};

    EXPECT_EQ(res.fills, std::vector{fillOf(bid, 5, 100)});
    EXPECT_FALSE(res.id.has_value());
}

TEST(Matching, UnfilledRemainderOfBuyRestsAtItsLimitPrice) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 5)};

    const auto res{ob.buy(102, 8)};

    EXPECT_EQ(res.fills, std::vector{fillOf(ask, 5, 100)});
    ASSERT_TRUE(res.id.has_value());
    EXPECT_NE(*res.id, ask);

    const Order *rest{ob.getOrder(*res.id)};
    ASSERT_NE(rest, nullptr);
    EXPECT_EQ(rest->price, 102);
    EXPECT_EQ(rest->quantity, 3);

    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.bestBid(), level(102, 3));
    EXPECT_EQ(ob.size(), 1u);
}

TEST(Matching, UnfilledRemainderOfSellRestsAtItsLimitPrice) {
    OrderBook ob;
    const ID bid{restBuy(ob, 100, 5)};

    const auto res{ob.sell(98, 8)};

    EXPECT_EQ(res.fills, std::vector{fillOf(bid, 5, 100)});
    ASSERT_TRUE(res.id.has_value());
    EXPECT_NE(*res.id, bid);

    const Order *rest{ob.getOrder(*res.id)};
    ASSERT_NE(rest, nullptr);
    EXPECT_EQ(rest->price, 98);
    EXPECT_EQ(rest->quantity, 3);

    EXPECT_TRUE(ob.isEmpty(Side::bid));
    EXPECT_EQ(ob.bestAsk(), level(98, 3));
    EXPECT_EQ(ob.size(), 1u);
}

TEST(Matching, RestingAskPartiallyFilledKeepsRemainder) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 10)};

    const auto res{ob.buy(100, 4)};

    EXPECT_EQ(res.fills, std::vector{fillOf(ask, 4, 100)});
    EXPECT_FALSE(res.id.has_value());

    ASSERT_NE(ob.getOrder(ask), nullptr);
    EXPECT_EQ(ob.getOrder(ask)->quantity, 6);
    EXPECT_EQ(ob.bestAsk(), level(100, 6));
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 6);
    EXPECT_EQ(ob.size(), 1u);
    EXPECT_TRUE(ob.isEmpty(Side::bid));
}

TEST(Matching, RestingBidPartiallyFilledKeepsRemainder) {
    OrderBook ob;
    const ID bid{restBuy(ob, 100, 10)};

    const auto res{ob.sell(100, 4)};

    EXPECT_EQ(res.fills, std::vector{fillOf(bid, 4, 100)});
    EXPECT_FALSE(res.id.has_value());

    ASSERT_NE(ob.getOrder(bid), nullptr);
    EXPECT_EQ(ob.getOrder(bid)->quantity, 6);
    EXPECT_EQ(ob.bestBid(), level(100, 6));
    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 6);
    EXPECT_EQ(ob.size(), 1u);
    EXPECT_TRUE(ob.isEmpty(Side::ask));
}

TEST(Matching, PartiallyFilledOrderCanBeFilledAgain) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 10)};

    EXPECT_EQ(ob.buy(100, 4).fills, std::vector{fillOf(ask, 4, 100)});

    const auto second{ob.buy(100, 6)};
    EXPECT_EQ(second.fills, std::vector{fillOf(ask, 6, 100)});
    EXPECT_FALSE(second.id.has_value());
    EXPECT_TRUE(ob.isEmpty());
    EXPECT_EQ(ob.getOrder(ask), nullptr);
}

TEST(Matching, RestedRemainderTradesAtItsOwnPrice) {
    OrderBook ob;
    restSell(ob, 100, 5);
    const auto aggressor{ob.buy(102, 8)};
    ASSERT_TRUE(aggressor.id.has_value());

    const auto res{ob.sell(101, 3)};

    EXPECT_EQ(res.fills, std::vector{fillOf(*aggressor.id, 3, 102)});
    EXPECT_FALSE(res.id.has_value());
    EXPECT_TRUE(ob.isEmpty());
}

TEST(Matching, BuySweepsLevelsUpToItsLimitThenRestsRemainder) {
    OrderBook ob;
    const ID a100{restSell(ob, 100, 5)};
    const ID a101{restSell(ob, 101, 5)};
    const ID a102{restSell(ob, 102, 5)};

    const auto res{ob.buy(101, 20)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a100, 5, 100), fillOf(a101, 5, 101)}));
    ASSERT_TRUE(res.id.has_value());
    EXPECT_EQ(ob.bestBid(), level(101, 10));
    EXPECT_EQ(ob.bestAsk(), level(102, 5));
    ASSERT_NE(ob.getOrder(a102), nullptr);
    EXPECT_EQ(ob.getOrder(a102)->quantity, 5);
    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.spread(), Price{1});
}

TEST(Matching, SellSweepsLevelsDownToItsLimitThenRestsRemainder) {
    OrderBook ob;
    const ID b100{restBuy(ob, 100, 5)};
    const ID b99{restBuy(ob, 99, 5)};
    const ID b98{restBuy(ob, 98, 5)};

    const auto res{ob.sell(99, 20)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(b100, 5, 100), fillOf(b99, 5, 99)}));
    ASSERT_TRUE(res.id.has_value());
    EXPECT_EQ(ob.bestAsk(), level(99, 10));
    EXPECT_EQ(ob.bestBid(), level(98, 5));
    ASSERT_NE(ob.getOrder(b98), nullptr);
    EXPECT_EQ(ob.getOrder(b98)->quantity, 5);
    EXPECT_EQ(ob.size(), 2u);
    EXPECT_EQ(ob.spread(), Price{1});
}

TEST(Matching, ExactFillStopsWithoutTouchingNextLevel) {
    OrderBook ob;
    const ID a100{restSell(ob, 100, 5)};
    const ID a101{restSell(ob, 101, 5)};

    const auto res{ob.buy(101, 5)};

    EXPECT_EQ(res.fills, std::vector{fillOf(a100, 5, 100)});
    EXPECT_FALSE(res.id.has_value());
    EXPECT_EQ(ob.bestAsk(), level(101, 5));
    ASSERT_NE(ob.getOrder(a101), nullptr);
    EXPECT_EQ(ob.getOrder(a101)->quantity, 5);
}

TEST(Matching, BuyCanEmptyTheWholeAskSide) {
    OrderBook ob;
    const ID a{restSell(ob, 100, 2)};
    const ID b{restSell(ob, 101, 3)};
    const ID c{restSell(ob, 103, 4)};

    const auto res{ob.buy(200, 9)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a, 2, 100), fillOf(b, 3, 101), fillOf(c, 4, 103)}));
    EXPECT_FALSE(res.id.has_value());
    EXPECT_TRUE(ob.isEmpty());
}

TEST(Matching, BuyLargerThanAskSideRestsTheRest) {
    OrderBook ob;
    const ID a{restSell(ob, 100, 2)};
    const ID b{restSell(ob, 101, 3)};

    const auto res{ob.buy(105, 10)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a, 2, 100), fillOf(b, 3, 101)}));
    ASSERT_TRUE(res.id.has_value());
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.bestBid(), level(105, 5));
}

TEST(Matching, SellCanEmptyTheWholeBidSide) {
    OrderBook ob;
    const ID a{restBuy(ob, 100, 2)};
    const ID b{restBuy(ob, 99, 3)};
    const ID c{restBuy(ob, 97, 4)};

    const auto res{ob.sell(1, 9)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a, 2, 100), fillOf(b, 3, 99), fillOf(c, 4, 97)}));
    EXPECT_FALSE(res.id.has_value());
    EXPECT_TRUE(ob.isEmpty());
}

TEST(Matching, TradeLeavesSameSideOrdersUntouched) {
    OrderBook ob;
    const ID bid{restBuy(ob, 98, 7)};
    restSell(ob, 100, 5);

    ASSERT_EQ(ob.buy(100, 5).fills.size(), 1u);

    EXPECT_EQ(ob.bestBid(), level(98, 7));
    ASSERT_NE(ob.getOrder(bid), nullptr);
    EXPECT_EQ(ob.getOrder(bid)->quantity, 7);
}

// ===========================================================================
// Price-time priority
// ===========================================================================

TEST(PriceTimePriority, EarlierAskAtSamePriceFillsFirst) {
    OrderBook ob;
    const ID first{restSell(ob, 100, 5)};
    const ID second{restSell(ob, 100, 5)};

    EXPECT_EQ(ob.buy(100, 5).fills, std::vector{fillOf(first, 5, 100)});
    EXPECT_EQ(ob.getOrder(first), nullptr);
    ASSERT_NE(ob.getOrder(second), nullptr);
    EXPECT_EQ(ob.getOrder(second)->quantity, 5);
}

TEST(PriceTimePriority, EarlierBidAtSamePriceFillsFirst) {
    OrderBook ob;
    const ID first{restBuy(ob, 100, 5)};
    const ID second{restBuy(ob, 100, 5)};

    EXPECT_EQ(ob.sell(100, 5).fills, std::vector{fillOf(first, 5, 100)});
    EXPECT_EQ(ob.getOrder(first), nullptr);
    ASSERT_NE(ob.getOrder(second), nullptr);
    EXPECT_EQ(ob.getOrder(second)->quantity, 5);
}

TEST(PriceTimePriority, FillsWalkTheQueueInArrivalOrder) {
    OrderBook ob;
    const ID a{restSell(ob, 100, 3)};
    const ID b{restSell(ob, 100, 4)};
    const ID c{restSell(ob, 100, 5)};

    const auto res{ob.buy(100, 8)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a, 3, 100), fillOf(b, 4, 100), fillOf(c, 1, 100)}));
    ASSERT_NE(ob.getOrder(c), nullptr);
    EXPECT_EQ(ob.getOrder(c)->quantity, 4);
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 4);
    EXPECT_EQ(ob.size(), 1u);
}

TEST(PriceTimePriority, BetterPricedAskFillsFirstRegardlessOfArrival) {
    OrderBook ob;
    const ID a102{restSell(ob, 102, 1)};
    const ID a100{restSell(ob, 100, 1)};
    const ID a101{restSell(ob, 101, 1)};

    const auto res{ob.buy(102, 3)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(a100, 1, 100), fillOf(a101, 1, 101), fillOf(a102, 1, 102)}));
    EXPECT_TRUE(ob.isEmpty());
}

TEST(PriceTimePriority, BetterPricedBidFillsFirstRegardlessOfArrival) {
    OrderBook ob;
    const ID b98{restBuy(ob, 98, 1)};
    const ID b100{restBuy(ob, 100, 1)};
    const ID b99{restBuy(ob, 99, 1)};

    const auto res{ob.sell(98, 3)};

    EXPECT_EQ(res.fills, (std::vector{fillOf(b100, 1, 100), fillOf(b99, 1, 99), fillOf(b98, 1, 98)}));
    EXPECT_TRUE(ob.isEmpty());
}

TEST(PriceTimePriority, PriceComesBeforeTimeAcrossQueuedLevels) {
    OrderBook ob;
    const ID x1{restSell(ob, 101, 2)};
    const ID y1{restSell(ob, 100, 2)};
    const ID x2{restSell(ob, 101, 2)};
    const ID y2{restSell(ob, 100, 2)};

    const auto res{ob.buy(101, 7)};

    EXPECT_EQ(res.fills, (std::vector{
                  fillOf(y1, 2, 100), fillOf(y2, 2, 100), fillOf(x1, 2, 101), fillOf(x2, 1, 101)}));
    ASSERT_NE(ob.getOrder(x2), nullptr);
    EXPECT_EQ(ob.getOrder(x2)->quantity, 1);
    EXPECT_EQ(ob.bestAsk(), level(101, 1));
}

TEST(PriceTimePriority, PartiallyFilledOrderKeepsItsPlaceAtTheFront) {
    OrderBook ob;
    const ID first{restSell(ob, 100, 10)};
    const ID second{restSell(ob, 100, 10)};

    ASSERT_EQ(ob.buy(100, 4).fills, std::vector{fillOf(first, 4, 100)});

    const auto res{ob.buy(100, 8)};
    EXPECT_EQ(res.fills, (std::vector{fillOf(first, 6, 100), fillOf(second, 2, 100)}));
    EXPECT_FALSE(res.id.has_value());
    EXPECT_EQ(ob.bestAsk(), level(100, 8));
}

// ===========================================================================
// Modify
// ===========================================================================

TEST(Modify, UnknownIdReturnsNullopt) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};

    EXPECT_FALSE(ob.modifyOrder(id + 1000, 100, 5).has_value());
    EXPECT_EQ(ob.size(), 1u);
    EXPECT_EQ(ob.bestBid(), level(100, 10));
}

TEST(Modify, CancelledOrderCannotBeModified) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};
    ASSERT_TRUE(ob.cancelOrder(id));

    EXPECT_FALSE(ob.modifyOrder(id, 100, 5).has_value());
    EXPECT_TRUE(ob.isEmpty());
}

TEST(Modify, FilledOrderCannotBeModified) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 5)};
    ASSERT_EQ(ob.buy(100, 5).fills.size(), 1u);

    EXPECT_FALSE(ob.modifyOrder(id, 100, 5).has_value());
    EXPECT_TRUE(ob.isEmpty());
}

TEST(Modify, NonPositiveQuantityIsRejectedAndOrderIsUnchanged) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 10)};

    EXPECT_FALSE(ob.modifyOrder(id, 100, 0).has_value());
    EXPECT_FALSE(ob.modifyOrder(id, 101, -1).has_value());

    const Order *order{ob.getOrder(id)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->price, 100);
    EXPECT_EQ(order->quantity, 10);
    EXPECT_EQ(ob.bestAsk(), level(100, 10));
}

TEST(Modify, ReducingQuantityAtSamePriceKeepsIdAndUpdatesBook) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 10)};

    const auto res{ob.modifyOrder(id, 100, 4)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->id, std::optional<ID>{id});
    EXPECT_TRUE(res->fills.empty());
    ASSERT_NE(ob.getOrder(id), nullptr);
    EXPECT_EQ(ob.getOrder(id)->quantity, 4);
    EXPECT_EQ(ob.bestAsk(), level(100, 4));
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 4);
    EXPECT_EQ(ob.size(), 1u);
}

TEST(Modify, ReducingQuantityOfBidAtSamePriceUpdatesBook) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};
    restBuy(ob, 100, 5);

    const auto res{ob.modifyOrder(id, 100, 2)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->id, std::optional<ID>{id});
    EXPECT_EQ(ob.bestBid(), level(100, 7));
    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 7);
}

TEST(Modify, ReducingQuantityKeepsTimePriority) {
    OrderBook ob;
    const ID first{restBuy(ob, 100, 10)};
    restBuy(ob, 100, 10);

    ASSERT_TRUE(ob.modifyOrder(first, 100, 5).has_value());

    EXPECT_EQ(ob.sell(100, 5).fills, std::vector{fillOf(first, 5, 100)});
}

TEST(Modify, SamePriceAndQuantityChangesNothing) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 10)};

    const auto res{ob.modifyOrder(id, 100, 10)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->id, std::optional<ID>{id});
    EXPECT_TRUE(res->fills.empty());
    ASSERT_NE(ob.getOrder(id), nullptr);
    EXPECT_EQ(ob.getOrder(id)->quantity, 10);
    EXPECT_EQ(ob.bestAsk(), level(100, 10));
    EXPECT_EQ(ob.size(), 1u);
}

TEST(Modify, ReducingPartiallyFilledOrderUpdatesBook) {
    OrderBook ob;
    const ID id{restSell(ob, 100, 10)};
    ASSERT_EQ(ob.buy(100, 4).fills.size(), 1u);

    const auto res{ob.modifyOrder(id, 100, 3)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->id, std::optional<ID>{id});
    ASSERT_NE(ob.getOrder(id), nullptr);
    EXPECT_EQ(ob.getOrder(id)->quantity, 3);
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 3);
    EXPECT_EQ(ob.bestAsk(), level(100, 3));
}

// Growing an order, or moving it to another price, replaces it: the order
// goes to the back of the queue under the id returned in the MatchResult.
TEST(Modify, IncreasingQuantityReplacesOrderAtBackOfQueue) {
    OrderBook ob;
    const ID first{restSell(ob, 100, 5)};
    const ID second{restSell(ob, 100, 5)};

    const auto res{ob.modifyOrder(first, 100, 8)};

    ASSERT_TRUE(res.has_value());
    EXPECT_TRUE(res->fills.empty());
    ASSERT_TRUE(res->id.has_value());
    const ID replaced{*res->id};
    EXPECT_NE(replaced, first);
    EXPECT_NE(replaced, second);
    EXPECT_EQ(ob.getOrder(first), nullptr);
    EXPECT_FALSE(ob.cancelOrder(first));

    const Order *order{ob.getOrder(replaced)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->price, 100);
    EXPECT_EQ(order->quantity, 8);
    EXPECT_EQ(ob.bestAsk(), level(100, 13));
    EXPECT_EQ(ob.size(), 2u);

    EXPECT_EQ(ob.buy(100, 6).fills, (std::vector{fillOf(second, 5, 100), fillOf(replaced, 1, 100)}));
}

TEST(Modify, ChangingPriceMovesOrderToNewLevel) {
    OrderBook ob;
    const ID id{restBuy(ob, 100, 10)};
    restBuy(ob, 99, 5);

    const auto res{ob.modifyOrder(id, 98, 10)};

    ASSERT_TRUE(res.has_value());
    EXPECT_TRUE(res->fills.empty());
    ASSERT_TRUE(res->id.has_value());
    const Order *order{ob.getOrder(*res->id)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->price, 98);
    EXPECT_EQ(order->quantity, 10);

    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 0);
    EXPECT_EQ(ob.volumeAt(Side::bid, 98), 10);
    EXPECT_EQ(ob.bestBid(), level(99, 5));
    EXPECT_EQ(ob.size(), 2u);
}

TEST(Modify, ChangingPriceLosesTimePriority) {
    OrderBook ob;
    const ID moved{restSell(ob, 101, 5)};
    const ID waiting{restSell(ob, 100, 5)};

    const auto res{ob.modifyOrder(moved, 100, 5)};
    ASSERT_TRUE(res.has_value());
    ASSERT_TRUE(res->id.has_value());

    EXPECT_EQ(ob.buy(100, 7).fills, (std::vector{fillOf(waiting, 5, 100), fillOf(*res->id, 2, 100)}));
}

TEST(Modify, RepricingBidAcrossTheSpreadTrades) {
    OrderBook ob;
    const ID ask{restSell(ob, 100, 3)};
    const ID bid{restBuy(ob, 99, 5)};

    const auto res{ob.modifyOrder(bid, 100, 5)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->fills, std::vector{fillOf(ask, 3, 100)});
    ASSERT_TRUE(res->id.has_value());
    const Order *order{ob.getOrder(*res->id)};
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->price, 100);
    EXPECT_EQ(order->quantity, 2);
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    EXPECT_EQ(ob.bestBid(), level(100, 2));
}

TEST(Modify, RepricingAskAcrossTheSpreadCanFillCompletely) {
    OrderBook ob;
    const ID bid{restBuy(ob, 100, 10)};
    const ID ask{restSell(ob, 101, 4)};

    const auto res{ob.modifyOrder(ask, 100, 4)};

    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(res->fills, std::vector{fillOf(bid, 4, 100)});
    EXPECT_FALSE(res->id.has_value());
    EXPECT_EQ(ob.getOrder(ask), nullptr);
    EXPECT_TRUE(ob.isEmpty(Side::ask));
    ASSERT_NE(ob.getOrder(bid), nullptr);
    EXPECT_EQ(ob.getOrder(bid)->quantity, 6);
    EXPECT_EQ(ob.bestBid(), level(100, 6));
    EXPECT_EQ(ob.size(), 1u);
}

// ===========================================================================
// Spread and mid price
// ===========================================================================

TEST(SpreadAndMid, UndefinedWithOnlyBids) {
    OrderBook ob;
    restBuy(ob, 100, 1);
    EXPECT_FALSE(ob.spread().has_value());
    EXPECT_FALSE(ob.midPrice().has_value());
}

TEST(SpreadAndMid, UndefinedWithOnlyAsks) {
    OrderBook ob;
    restSell(ob, 100, 1);
    EXPECT_FALSE(ob.spread().has_value());
    EXPECT_FALSE(ob.midPrice().has_value());
}

TEST(SpreadAndMid, ComputedFromBestPrices) {
    OrderBook ob;
    restBuy(ob, 98, 1);
    restBuy(ob, 99, 1);
    restSell(ob, 103, 1);
    restSell(ob, 101, 1);

    EXPECT_EQ(ob.spread(), Price{2});
    ASSERT_TRUE(ob.midPrice().has_value());
    EXPECT_DOUBLE_EQ(*ob.midPrice(), 100.0);
}

TEST(SpreadAndMid, MidPriceCanBeFractional) {
    OrderBook ob;
    restBuy(ob, 99, 1);
    restSell(ob, 100, 1);

    EXPECT_EQ(ob.spread(), Price{1});
    ASSERT_TRUE(ob.midPrice().has_value());
    EXPECT_DOUBLE_EQ(*ob.midPrice(), 99.5);
}

TEST(SpreadAndMid, UpdateWhenBestLevelIsCancelled) {
    OrderBook ob;
    const ID bestBid{restBuy(ob, 99, 1)};
    restBuy(ob, 97, 1);
    restSell(ob, 101, 1);
    ASSERT_EQ(ob.spread(), Price{2});

    ASSERT_TRUE(ob.cancelOrder(bestBid));

    EXPECT_EQ(ob.spread(), Price{4});
    ASSERT_TRUE(ob.midPrice().has_value());
    EXPECT_DOUBLE_EQ(*ob.midPrice(), 99.0);
}

TEST(SpreadAndMid, UpdateWhenBestLevelTrades) {
    OrderBook ob;
    restBuy(ob, 99, 1);
    restSell(ob, 100, 1);
    restSell(ob, 102, 1);

    ASSERT_EQ(ob.buy(100, 1).fills.size(), 1u);

    EXPECT_EQ(ob.spread(), Price{3});
    ASSERT_TRUE(ob.midPrice().has_value());
    EXPECT_DOUBLE_EQ(*ob.midPrice(), 100.5);
}

// ===========================================================================
// volumeAt
// ===========================================================================

TEST(VolumeAt, SumsAllOrdersAtPricePerSide) {
    OrderBook ob;
    restBuy(ob, 100, 3);
    restBuy(ob, 100, 4);
    restBuy(ob, 99, 10);
    restSell(ob, 101, 6);
    restSell(ob, 101, 1);

    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 7);
    EXPECT_EQ(ob.volumeAt(Side::bid, 99), 10);
    EXPECT_EQ(ob.volumeAt(Side::ask, 101), 7);
}

TEST(VolumeAt, ZeroWhereThereAreNoOrders) {
    OrderBook ob;
    restBuy(ob, 100, 3);
    restSell(ob, 101, 6);

    EXPECT_EQ(ob.volumeAt(Side::bid, 101), 0);
    EXPECT_EQ(ob.volumeAt(Side::ask, 100), 0);
    EXPECT_EQ(ob.volumeAt(Side::bid, 50), 0);
    EXPECT_EQ(ob.volumeAt(Side::ask, 500), 0);
}

TEST(VolumeAt, ReflectsCancel) {
    OrderBook ob;
    const ID a{restBuy(ob, 100, 3)};
    restBuy(ob, 100, 4);

    ASSERT_TRUE(ob.cancelOrder(a));

    EXPECT_EQ(ob.volumeAt(Side::bid, 100), 4);
}

// ===========================================================================
// printBook
// ===========================================================================

TEST(PrintBook, ListsAsksThenBidsWithTheirOrders) {
    OrderBook ob;
    const ID bid{restBuy(ob, 99, 7)};
    const ID ask{restSell(ob, 101, 3)};

    testing::internal::CaptureStdout();
    ob.printBook();
    const std::string out{testing::internal::GetCapturedStdout()};

    const auto asks{out.find("Asks:")};
    const auto bids{out.find("Bids:")};
    ASSERT_NE(asks, std::string::npos);
    ASSERT_NE(bids, std::string::npos);
    ASSERT_LT(asks, bids);

    const auto askLevel{out.find("Price: 101, Total quantity: 3")};
    const auto askOrder{out.find("ID: " + std::to_string(ask) + " Quantity: 3")};
    EXPECT_TRUE(askLevel > asks && askLevel < bids) << out;
    EXPECT_TRUE(askOrder > asks && askOrder < bids) << out;

    const auto bidLevel{out.find("Price: 99, Total quantity: 7")};
    const auto bidOrder{out.find("ID: " + std::to_string(bid) + " Quantity: 7")};
    EXPECT_TRUE(bidLevel != std::string::npos && bidLevel > bids) << out;
    EXPECT_TRUE(bidOrder != std::string::npos && bidOrder > bids) << out;
}

// ===========================================================================
// Randomised comparison against a reference model
// ===========================================================================

namespace {
    // A deliberately naive order book used as an oracle: a flat vector of orders,
    // kept in arrival order and searched linearly. Far too slow for real use, but
    // simple enough to trust.
    class ReferenceBook {
    public:
        struct Entry {
            ID id{};
            Side side{};
            Price price{};
            Quantity quantity{};
        };

        // Trades an incoming order against the opposite side. Returns the fills in
        // execution order and leaves the unfilled part in `quantity`.
        std::vector<Fill> match(const Side side, const Price limit, Quantity &quantity) {
            std::vector<Fill> fills;
            while (quantity > 0) {
                const auto resting{bestCrossing(side == Side::bid ? Side::ask : Side::bid, limit)};
                if (resting == m_entries.end())
                    break;
                const Quantity traded{std::min(quantity, resting->quantity)};
                fills.push_back(fillOf(resting->id, traded, resting->price));
                quantity -= traded;
                resting->quantity -= traded;
                if (resting->quantity == 0)
                    m_entries.erase(resting);
            }
            return fills;
        }

        void rest(const ID id, const Side side, const Price price, const Quantity quantity) {
            m_entries.push_back({.id = id, .side = side, .price = price, .quantity = quantity});
        }

        bool cancel(const ID id) {
            const auto it{std::ranges::find(m_entries, id, &Entry::id)};
            if (it == m_entries.end())
                return false;
            m_entries.erase(it);
            return true;
        }

        void setQuantity(const ID id, const Quantity quantity) {
            std::ranges::find(m_entries, id, &Entry::id)->quantity = quantity;
        }

        std::optional<Entry> find(const ID id) const {
            const auto it{std::ranges::find(m_entries, id, &Entry::id)};
            if (it == m_entries.end())
                return std::nullopt;
            return *it;
        }

        std::optional<BestOrder> best(const Side side) const {
            std::optional<Price> bestPrice;
            for (const auto &e: m_entries)
                if (e.side == side && (!bestPrice || better(side, e.price, *bestPrice)))
                    bestPrice = e.price;
            if (!bestPrice)
                return std::nullopt;
            return level(*bestPrice, volumeAt(side, *bestPrice));
        }

        Quantity volumeAt(const Side side, const Price price) const {
            Quantity total{0};
            for (const auto &e: m_entries)
                if (e.side == side && e.price == price)
                    total += e.quantity;
            return total;
        }

        std::size_t size() const { return m_entries.size(); }

        std::size_t size(const Side side) const {
            return static_cast<std::size_t>(std::ranges::count(m_entries, side, &Entry::side));
        }

        const std::vector<Entry> &entries() const { return m_entries; }

    private:
        // Whether price `a` beats price `b` for an order resting on `side`.
        static bool better(const Side side, const Price a, const Price b) {
            return side == Side::bid ? a > b : a < b;
        }

        // The order on `side` an incoming order limited at `limit` should trade with
        // next. Only a strictly better price replaces the current pick, so within a
        // price the earliest arrival wins.
        std::vector<Entry>::iterator bestCrossing(const Side side, const Price limit) {
            auto best{m_entries.end()};
            for (auto it{m_entries.begin()}; it != m_entries.end(); ++it) {
                const bool crosses{side == Side::ask ? it->price <= limit : it->price >= limit};
                if (it->side == side && crosses && (best == m_entries.end() || better(side, it->price, best->price)))
                    best = it;
            }
            return best;
        }

        std::vector<Entry> m_entries;
    };

    // Checks every observable property of `ob` against the reference model.
    void expectSameAsReference(const OrderBook &ob, const ReferenceBook &ref, const Price low, const Price high) {
        ASSERT_EQ(ob.size(), ref.size());
        ASSERT_EQ(ob.isEmpty(), ref.size() == 0);
        for (const Side side: {Side::bid, Side::ask}) {
            SCOPED_TRACE(sideName(side));
            ASSERT_EQ(ob.size(side), ref.size(side));
            ASSERT_EQ(ob.isEmpty(side), ref.size(side) == 0);
            for (Price price{low}; price <= high; ++price)
                ASSERT_EQ(ob.volumeAt(side, price), ref.volumeAt(side, price)) << "volume at " << price;
        }

        const auto bestBid{ref.best(Side::bid)};
        const auto bestAsk{ref.best(Side::ask)};
        ASSERT_EQ(ob.bestBid(), bestBid);
        ASSERT_EQ(ob.bestAsk(), bestAsk);
        if (bestBid && bestAsk) {
            ASSERT_LT(bestBid->price, bestAsk->price) << "book is crossed";
            ASSERT_EQ(ob.spread(), bestAsk->price - bestBid->price);
            ASSERT_TRUE(ob.midPrice().has_value());
            ASSERT_DOUBLE_EQ(*ob.midPrice(), static_cast<double>(bestAsk->price + bestBid->price) / 2.0);
        } else {
            ASSERT_FALSE(ob.spread().has_value());
            ASSERT_FALSE(ob.midPrice().has_value());
        }

        for (const auto &entry: ref.entries()) {
            const Order *order{ob.getOrder(entry.id)};
            ASSERT_NE(order, nullptr) << "order " << entry.id << " is missing";
            ASSERT_EQ(order->id, entry.id);
            ASSERT_EQ(order->price, entry.price) << "order " << entry.id;
            ASSERT_EQ(order->quantity, entry.quantity) << "order " << entry.id;
        }
    }
}

// Runs a long, reproducible sequence of random buys, sells, cancels and modifies
// on a narrow price band (so orders cross often) and checks after every step
// that the book agrees with the reference model.
TEST(ReferenceModel, RandomOperationsMatchNaiveBook) {
    constexpr Price kLow{95};
    constexpr Price kHigh{105};
    constexpr int kSteps{10'000};

    std::mt19937_64 rng{20261206}; // fixed seed: any failure reproduces exactly
    const auto below{[&rng](const std::uint64_t n) { return static_cast<std::int64_t>(rng() % n); }};
    const auto randomPrice{[&] { return kLow + below(kHigh - kLow + 1); }};

    OrderBook ob;
    ReferenceBook ref;
    std::vector<ID> issued; // every id the book has handed out, live or not

    // Usually a live order; sometimes a cancelled or filled one, or one never issued.
    const auto pickId{
        [&]() -> ID {
            const auto roll{below(10)};
            if (roll < 7 && ref.size() > 0)
                return ref.entries()[below(ref.size())].id;
            if (roll < 9 && !issued.empty())
                return issued[below(issued.size())];
            return 0;
        }
    };

    for (int step{0}; step < kSteps; ++step) {
        SCOPED_TRACE("step " + std::to_string(step));
        const auto roll{below(10)};

        if (roll < 5) {
            const Side side{below(2) == 0 ? Side::bid : Side::ask};
            const Price price{randomPrice()};
            const Quantity quantity{1 + below(10)};
            const MatchResult actual{side == Side::bid ? ob.buy(price, quantity) : ob.sell(price, quantity)};

            Quantity remaining{quantity};
            const auto expectedFills{ref.match(side, price, remaining)};
            ASSERT_EQ(actual.fills, expectedFills) << (side == Side::bid ? "buy " : "sell ") << quantity << " @ " << price;
            ASSERT_EQ(actual.id.has_value(), remaining > 0);
            if (actual.id) {
                ASSERT_FALSE(ref.find(*actual.id).has_value()) << "id " << *actual.id << " is already in use";
                ref.rest(*actual.id, side, price, remaining);
                issued.push_back(*actual.id);
            }
        } else if (roll < 7) {
            const ID id{pickId()};
            ASSERT_EQ(ob.cancelOrder(id), ref.cancel(id)) << "cancel " << id;
        } else {
            const ID id{pickId()};
            const auto before{ref.find(id)};
            Price price{randomPrice()};
            Quantity quantity{below(11)}; // 0 exercises the rejection path
            if (before && below(2) == 0) {
                // Steer half of the live modifies onto the in-place path.
                price = before->price;
                quantity = 1 + below(before->quantity);
            }

            const auto actual{ob.modifyOrder(id, price, quantity)};
            if (!before || quantity <= 0) {
                ASSERT_FALSE(actual.has_value()) << "modify " << id;
            } else if (price == before->price && quantity <= before->quantity) {
                ASSERT_TRUE(actual.has_value()) << "modify " << id;
                ASSERT_EQ(actual->id, std::optional<ID>{id});
                ASSERT_TRUE(actual->fills.empty());
                ref.setQuantity(id, quantity);
            } else {
                ASSERT_TRUE(actual.has_value()) << "modify " << id;
                ref.cancel(id);
                Quantity remaining{quantity};
                const auto expectedFills{ref.match(before->side, price, remaining)};
                ASSERT_EQ(actual->fills, expectedFills) << "modify " << id << " to " << quantity << " @ " << price;
                ASSERT_EQ(actual->id.has_value(), remaining > 0);
                if (actual->id) {
                    ASSERT_FALSE(ref.find(*actual->id).has_value()) << "id " << *actual->id << " is already in use";
                    ref.rest(*actual->id, before->side, price, remaining);
                    issued.push_back(*actual->id);
                }
            }
        }

        ASSERT_NO_FATAL_FAILURE(expectSameAsReference(ob, ref, kLow - 1, kHigh + 1));
    }
}
