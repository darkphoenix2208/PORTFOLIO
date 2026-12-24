#include <algorithm>
#include <chrono>
#include <iostream>
#include <queue>
#include <random>
#include <utility>
#include <vector>
#include "hnswlib/hnswlib.h"

using Clock = std::chrono::steady_clock;
using Vector = std::vector<float>;

int main() {
    constexpr int count = 12000, queries = 240, dimensions = 48, k = 10;
    std::mt19937 random(42);
    std::normal_distribution<float> normal;
    auto generate = [&] {
        Vector point(dimensions);
        for (float& value : point) value = normal(random);
        return point;
    };
    std::vector<Vector> points, probes;
    for (int i = 0; i < count; ++i) points.push_back(generate());
    for (int i = 0; i < queries; ++i) probes.push_back(generate());

    hnswlib::L2Space space(dimensions);
    hnswlib::HierarchicalNSW<float> index(&space, count, 16, 200, 42);
    for (int i = 0; i < count; ++i) index.addPoint(points[i].data(), i);

    std::vector<std::vector<int>> truth(queries);
    const auto exact_start = Clock::now();
    for (int q = 0; q < queries; ++q) {
        std::priority_queue<std::pair<float, int>> candidates;
        for (int i = 0; i < count; ++i) {
            float distance = 0;
            for (int d = 0; d < dimensions; ++d) {
                const float diff = probes[q][d] - points[i][d];
                distance += diff * diff;
            }
            candidates.emplace(distance, i);
            if (candidates.size() > k) candidates.pop();
        }
        while (!candidates.empty()) {
            truth[q].push_back(candidates.top().second);
            candidates.pop();
        }
    }
    const auto exact_time = std::chrono::duration<double, std::micro>(
        Clock::now() - exact_start).count() / queries;
    std::cout << "ef_search,recall_at_10,mean_query_us,exact_mean_query_us\n";
    for (int ef : {10, 20, 40, 80, 160, 320}) {
        index.setEf(ef);
        int hits = 0;
        double elapsed = 0;
        for (int q = 0; q < queries; ++q) {
            const auto start = Clock::now();
            auto results = index.searchKnn(probes[q].data(), k);
            elapsed += std::chrono::duration<double, std::micro>(Clock::now() - start).count();
            if (results.size() != k) return 1;
            while (!results.empty()) {
                const auto id = static_cast<int>(results.top().second);
                hits += std::find(truth[q].begin(), truth[q].end(), id) != truth[q].end();
                results.pop();
            }
        }
        std::cout << ef << ',' << static_cast<double>(hits)/(queries*k)
                  << ',' << elapsed/queries << ',' << exact_time << '\n';
    }
}
