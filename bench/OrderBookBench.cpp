#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "OrderBook.h"
#include "Stats.h"

using Clock = std::chrono::steady_clock;

enum class OpType { buy, sell, cancel };

struct Op {
    OpType type{};
    Price price{};
    Quantity quantity{};
    std::uint64_t pick{};
};

// Generates the whole order flow up front, so the timed loop does no random-number work.
std::vector<Op> generateFlow(const std::size_t count, const std::uint64_t seed) {
    std::mt19937_64 rng{seed};
    std::normal_distribution<double> priceDist{10'000.0, 10.0}; // prices cluster around a mid of 10000 ticks
    std::uniform_int_distribution<Quantity> qtyDist{1, 100};
    std::uniform_int_distribution<int> typeDist{0, 99};

    std::vector<Op> ops;
    ops.reserve(count);
    for (std::size_t i{0}; i < count; ++i) {
        const int roll{typeDist(rng)};
        const OpType type{roll < 35 ? OpType::buy : roll < 70 ? OpType::sell : OpType::cancel};
        ops.push_back({.type = type,
                       .price = static_cast<Price>(priceDist(rng)),
                       .quantity = qtyDist(rng),
                       .pick = rng()});
    }
    return ops;
}

int main() {
    constexpr std::size_t warmupOps{100'000};
    constexpr std::size_t measuredOps{1'000'000};

    const auto warmup{generateFlow(warmupOps, 1)};
    const auto ops{generateFlow(measuredOps, 42)};

    OrderBook book;
    std::vector<ID> live;               // ids we may cancel
    live.reserve(warmupOps + measuredOps);

    std::vector<std::int64_t> addLat, cancelLat;
    addLat.reserve(measuredOps);
    cancelLat.reserve(measuredOps);

    std::uint64_t checksum{0};          // uses the results so the optimiser can't drop the work

    const auto run = [&](const Op &op, const bool measure) {
        if (op.type == OpType::cancel) {
            if (live.empty())
                return;
            const std::size_t k{op.pick % live.size()};
            const ID id{live[k]};
            live[k] = live.back();      // O(1) removal from the live list
            live.pop_back();

            const auto t0{Clock::now()};
            const bool ok{book.cancelOrder(id)}; // may be false: the order could already be filled
            const auto t1{Clock::now()};

            checksum += ok;
            if (measure)
                cancelLat.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
            return;
        }

        const auto t0{Clock::now()};
        const MatchResult r{op.type == OpType::buy ? book.buy(op.price, op.quantity)
                                                   : book.sell(op.price, op.quantity)};
        const auto t1{Clock::now()};

        checksum += r.fills.size();
        if (r.id)
            live.push_back(*r.id);
        if (measure)
            addLat.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    };

    for (const auto &op: warmup)
        run(op, false);

    const auto start{Clock::now()};
    for (const auto &op: ops)
        run(op, true);
    const auto end{Clock::now()};

    const double seconds{std::chrono::duration<double>(end - start).count()};
    std::printf("ops=%zu  time=%.3f s  throughput=%.2f M ops/s  resting=%zu  checksum=%llu\n",
                measuredOps, seconds, static_cast<double>(measuredOps) / seconds / 1e6,
                book.size(), static_cast<unsigned long long>(checksum));

    writeCsv("add_latency.csv", addLat);
    writeCsv("cancel_latency.csv", cancelLat);
    report("buy/sell", addLat);
    report("cancel", cancelLat);
}