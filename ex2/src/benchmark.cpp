#include "ConcurrentList.h"
#include "FineGrained.h"
#include "Optimistic.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

struct BenchmarkResult {
    std::string strategy_name;
    int num_threads;
    double elapsed_ms;
    double throughput_ops_per_sec;
};

// Hàm chạy benchmark cho một cấu hình chiến thuật + số luồng
BenchmarkResult runScenario(
    const std::string& name,
    std::function<std::unique_ptr<IListStrategy>()> factory,
    int num_threads,
    int total_ops,
    int key_range,
    int read_ratio_percent // VD: 80 nghĩa là 80% contains, 10% add, 10% remove
) {
    ConcurrentList list(factory());

    // 1. Pre-populate: Nạp sẵn 50% không gian khóa để danh sách có độ dài thực tế
    for (int i = 2; i <= key_range; i += 2) {
        list.add(i, "Init_" + std::to_string(i));
    }

    int ops_per_thread = total_ops / num_threads;
    std::atomic<bool> start_flag{false}; // Rào chắn đồng bộ để các luồng xuất phát cùng lúc
    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(1000 + t);
            std::uniform_int_distribution<int> key_dist(1, key_range);
            std::uniform_int_distribution<int> op_dist(1, 100);

            // Chờ tín hiệu xuất phát đồng loạt
            while (!start_flag.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            int add_threshold = read_ratio_percent + (100 - read_ratio_percent) / 2;

            for (int i = 0; i < ops_per_thread; ++i) {
                int key = key_dist(rng);
                int op = op_dist(rng);

                if (op <= read_ratio_percent) {
                    list.contains(key);
                } else if (op <= add_threshold) {
                    list.add(key, "Val");
                } else {
                    list.remove(key);
                }
            }
        });
    }

    // 2. Bấm giờ và phát tín hiệu chạy
    auto t_start = std::chrono::high_resolution_clock::now();
    start_flag.store(true, std::memory_order_release);

    for (auto& th : threads) {
        th.join();
    }
    auto t_end = std::chrono::high_resolution_clock::now();

    double elapsed_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    double throughput = (static_cast<double>(total_ops) / elapsed_ms) * 1000.0;

    return {name, num_threads, elapsed_ms, throughput};
}

void printTable(const std::vector<BenchmarkResult>& results) {
    std::cout << "\n================================================================================\n";
    std::cout << std::left << std::setw(26) << "Strategy"
              << std::right << std::setw(10) << "Threads"
              << std::setw(18) << "Time (ms)"
              << std::setw(24) << "Throughput (Ops/sec)\n";
    std::cout << "--------------------------------------------------------------------------------\n";

    for (const auto& r : results) {
        std::cout << std::left << std::setw(26) << r.strategy_name
                  << std::right << std::setw(10) << r.num_threads
                  << std::setw(18) << std::fixed << std::setprecision(2) << r.elapsed_ms
                  << std::setw(23) << std::fixed << std::setprecision(0) << r.throughput_ops_per_sec << "\n";
    }
    std::cout << "================================================================================\n";
}

int main() {
    const int TOTAL_OPS = 100000;
    const int KEY_RANGE = 2000;
    const int READ_PERCENT = 80; // Kịch bản Read-Heavy (80% contains, 10% add, 10% remove)
    const std::vector<int> THREAD_COUNTS = {1, 2, 4, 8};

    std::vector<std::pair<std::string, std::function<std::unique_ptr<IListStrategy>()>>> strategies = {
        {"Fine-Grained",   []() { return std::make_unique<FineGrainedStrategy>(); }},
        {"Optimistic (+Backoff)", []() { return std::make_unique<OptimisticStrategy>(); }}
    };

    std::cout << "KICH BAN BENCHMARK: " << TOTAL_OPS << " ops | Key Range: [1.." << KEY_RANGE
              << "] | Mix: " << READ_PERCENT << "% Read / " << (100 - READ_PERCENT) << "% Write\n";

    std::vector<BenchmarkResult> all_results;

    for (int threads : THREAD_COUNTS) {
        for (const auto& strat : strategies) {
            all_results.push_back(
                runScenario(strat.first, strat.second, threads, TOTAL_OPS, KEY_RANGE, READ_PERCENT)
            );
        }
    }

    printTable(all_results);
    return 0;
}