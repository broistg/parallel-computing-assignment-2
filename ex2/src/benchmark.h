#include "ConcurrentList.h"
#include "strategies/FineGrained.h"
#include "strategies/Optimistic.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

struct StrategyEntry {
    std::string name;
    std::function<std::unique_ptr<IListStrategy>()> create;
};

// Các hàm khởi tạo strategies
std::unique_ptr<IListStrategy> makeFineGrained() {
    return std::make_unique<FineGrainedStrategy>();
}

std::unique_ptr<IListStrategy> makeOptimistic() {
    return std::make_unique<OptimisticStrategy>();
}

// Cấu trúc của 1 kịch bản
struct BenchmarkConfig {
    std::string scenario_name;
    int num_threads;
    int total_ops;
    int key_range;
    int read_percent; // Phần trăm contains; phần còn lại chia đôi cho add và remove
};

// Cấu trúc của kết quả trả về
struct BenchmarkResult {
    std::string scenario_name;
    std::string strategy_name;
    int num_threads;
    int key_range;
    int read_percent;
    double elapsed_ms;
    double throughput_ops_sec;
    double p99_latency_us; // Độ trễ đuôi P99 tính theo micro-giây (us)
};

BenchmarkResult executeSingleRun(const StrategyEntry& strategy_entry, const BenchmarkConfig& cfg) {
    ConcurrentList list(strategy_entry.create());

    // Nạp sẵn 50% không gian khóa (các số chẵn) để danh sách có độ dài thực tế
    for (int k = 2; k <= cfg.key_range; k += 2) {
        list.add(k, "Init_" + std::to_string(k));
    }

    int ops_per_thread = cfg.total_ops / cfg.num_threads;
    std::atomic<bool> start_flag{false};
    std::vector<std::thread> threads;

    // Mỗi luồng tự lưu mảng độ trễ cục bộ để không gây tranh chấp khi ghi log
    std::vector<std::vector<double>> thread_latencies(cfg.num_threads);

    for (int t = 0; t < cfg.num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(2026 + t);
            std::uniform_int_distribution<int> key_dist(1, cfg.key_range);
            std::uniform_int_distribution<int> op_dist(1, 100);

            std::vector<double>& local_lat = thread_latencies[t];
            local_lat.reserve(ops_per_thread);

            int add_threshold = cfg.read_percent + (100 - cfg.read_percent) / 2;

            // Đứng chờ tại rào chắn để xuất phát đồng loạt
            while (!start_flag.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            for (int i = 0; i < ops_per_thread; ++i) {
                int key = key_dist(rng);
                int op = op_dist(rng);

                auto op_start = std::chrono::high_resolution_clock::now();
                if (op <= cfg.read_percent) {
                    list.contains(key);
                } else if (op <= add_threshold) {
                    list.add(key, "User");
                } else {
                    list.remove(key);
                }
                auto op_end = std::chrono::high_resolution_clock::now();

                double us = std::chrono::duration<double, std::micro>(op_end - op_start).count();
                local_lat.push_back(us);
            }
        });
    }

    auto t_start = std::chrono::high_resolution_clock::now();
    start_flag.store(true, std::memory_order_release);

    for (auto& th : threads) {
        th.join();
    }
    auto t_end = std::chrono::high_resolution_clock::now();

    double elapsed_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    int actual_total_ops = ops_per_thread * cfg.num_threads;
    double throughput = (static_cast<double>(actual_total_ops) / elapsed_ms) * 1000.0;

    // Tổng hợp độ trễ từ các luồng để tính P99
    std::vector<double> all_latencies;
    all_latencies.reserve(actual_total_ops);
    for (const auto& vec : thread_latencies) {
        all_latencies.insert(all_latencies.end(), vec.begin(), vec.end());
    }
    std::sort(all_latencies.begin(), all_latencies.end());
    size_t p99_idx = static_cast<size_t>(all_latencies.size() * 0.99);
    if (p99_idx >= all_latencies.size()) p99_idx = all_latencies.size() - 1;

    return {
        cfg.scenario_name,
        strategy_entry.name,
        cfg.num_threads,
        cfg.key_range,
        cfg.read_percent,
        elapsed_ms,
        throughput,
        all_latencies[p99_idx]
    };
}

// 4. Hàm in bảng kết quả và xuất ra file CSV
void reportResults(const std::vector<BenchmarkResult>& results) {
    std::cout << "\n========================================================================================================\n";
    std::cout << std::left << std::setw(24) << "Scenario"
              << std::setw(24) << "Strategy"
              << std::right << std::setw(8) << "Threads"
              << std::setw(10) << "Keys"
              << std::setw(14) << "Time (ms)"
              << std::setw(14) << "Ops/sec"
              << std::setw(10) << "P99 (us)\n";
    std::cout << "--------------------------------------------------------------------------------------------------------\n";

    /*
    std::ofstream csv("benchmark_results.csv");
    csv << "Scenario,Strategy,Threads,KeyRange,ReadPercent,Time_ms,Throughput_OpsPerSec,P99_Latency_us\n";

    for (const auto& r : results) {
        std::cout << std::left << std::setw(24) << r.scenario_name
                  << std::setw(24) << r.strategy_name
                  << std::right << std::setw(8) << r.num_threads
                  << std::setw(10) << r.key_range
                  << std::setw(14) << std::fixed << std::setprecision(2) << r.elapsed_ms
                  << std::setw(14) << std::fixed << std::setprecision(0) << r.throughput_ops_sec
                  << std::setw(10) << std::fixed << std::setprecision(2) << r.p99_latency_us << "\n";

        csv << r.scenario_name << ","
            << r.strategy_name << ","
            << r.num_threads << ","
            << r.key_range << ","
            << r.read_percent << ","
            << r.elapsed_ms << ","
            << r.throughput_ops_sec << ","
            << r.p99_latency_us << "\n";
    }
    std::cout << "========================================================================================================\n";
    std::cout << "-> Da xuat du lieu chi tiet ra file: benchmark_results.csv\n";
    */
}

void benchmark() {
    // Khai báo rõ ràng 4 đối tượng chiến thuật
    std::vector<StrategyEntry> strategies;
    strategies.push_back({"Fine-Grained", makeFineGrained});
    strategies.push_back({"Optimistic", makeOptimistic});

    // Xây dựng danh sách 4 kịch bản đánh giá
    std::vector<BenchmarkConfig> scenarios;

    // KỊCH BẢN 1: Thiên về đọc (Read-Heavy: 90% contains, 5% add, 5% remove)
    scenarios.push_back({"1. Read-Heavy (90/10)", 8, 80000, 1000, 90});

    // KỊCH BẢN 2: Thiên về ghi (Write-Heavy: 40% contains, 30% add, 30% remove)
    scenarios.push_back({"2. Write-Heavy (40/60)", 8, 80000, 1000, 40});

    // KỊCH BẢN 3: Không gian khóa hẹp (xung đột cực cao) vs Không gian khóa rộng
    scenarios.push_back({"3a. High Contention", 8, 80000, 40, 70});
    scenarios.push_back({"3b. Low Contention",  8, 80000, 4000, 70});

    // KỊCH BẢN 4: Khả năng mở rộng theo số luồng (Thread Scaling: 1 -> 2 -> 4 -> 8 -> 16 luồng)
    std::vector<int> thread_counts = {1, 2, 4, 8, 16};
    for (int t : thread_counts) {
        scenarios.push_back({"4. Scaling (" + std::to_string(t) + "T)", t, 80000, 1000, 80});
    }

    std::cout << "Đang chạy đánh giá 4 kịch bản trên Fine-Grained và Optimistic\n";

    // Chạy làm nóng CPU Cache (Warm-up)
    executeSingleRun(strategies[0], {"Warmup", 4, 10000, 500, 80});

    std::vector<BenchmarkResult> all_results;
    for (const BenchmarkConfig& cfg : scenarios) {
        std::cout << "-> Dang chay: " << cfg.scenario_name << "...\n";
        for (const StrategyEntry& strat : strategies) {
            BenchmarkResult res = executeSingleRun(strat, cfg);
            all_results.push_back(res);
        }
    }

    reportResults(all_results);
}