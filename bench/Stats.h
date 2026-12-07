#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>

inline void report(const std::string &name, std::vector<std::int64_t> &samples) {
    if (samples.empty())
        return;
    std::sort(samples.begin(), samples.end());

    const auto percentile = [&](const double p) {
        return samples[static_cast<std::size_t>(p * static_cast<double>(samples.size() - 1))];
    };
    const double mean{static_cast<double>(std::accumulate(samples.begin(), samples.end(), std::int64_t{0}))
                      / static_cast<double>(samples.size())};

    std::printf("%-10s n=%-9zu mean=%7.1f  p50=%6lld  p90=%6lld  p99=%6lld  p99.9=%7lld  max=%8lld  (ns)\n",
                name.c_str(), samples.size(), mean,
                static_cast<long long>(percentile(0.50)), static_cast<long long>(percentile(0.90)),
                static_cast<long long>(percentile(0.99)), static_cast<long long>(percentile(0.999)),
                static_cast<long long>(samples.back()));
}

inline void writeCsv(const std::string &path, const std::vector<std::int64_t> &samples) {
    std::ofstream out{path};
    out << "ns\n";
    for (const auto s: samples)
        out << s << '\n';
}