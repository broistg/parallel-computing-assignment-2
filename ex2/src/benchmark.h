// Benchmark Section 2: Fine-Grained so với Optimistic trong nhiều kịch bản.
//   ./ex2_list bench [--platform <id>] [--out <file.csv>] [--reps N] [--threads 1,2,4,8] [--ops N]
// Mỗi cấu hình (kịch bản x chiến thuật) chạy 1 lần khởi động + N lần đo (mặc định N = 10), mỗi lần tạo list mới.
// Báo trung vị và khoảng tứ phân vị của thời gian; mỗi lần đo ghi một dòng CSV (dòng khởi động có warmup=1, khi phân tích bỏ qua).
// Sau mỗi lần đo (ngoài đoạn bấm giờ) kiểm tra cấu trúc list với số phần tử kỳ vọng; sai thì chương trình thoát với mã khác 0.
#pragma once
#include "ConcurrentList.h"
#include "strategies/FineGrained.h"
#include "strategies/Optimistic.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

struct StrategyEntry {
    std::string name;
    std::function<std::unique_ptr<IListStrategy>()> create;
};

inline std::unique_ptr<IListStrategy> makeFineGrained() { return std::make_unique<FineGrainedStrategy>(); }
inline std::unique_ptr<IListStrategy> makeOptimistic() { return std::make_unique<OptimisticStrategy>(); }

struct BenchmarkConfig {
    std::string scenario_name;
    int num_threads;
    int total_ops;
    int key_range;
    int read_percent;  // phần trăm contains; phần còn lại chia đôi cho add và remove
};

struct RunStats {
    int actual_ops = 0;
    double elapsed_ms = 0;
    double ops_per_sec = 0;
    double p99_us = 0;  // lấy mẫu 1 trên 8 thao tác để đồng hồ không làm lệch thông lượng
    int final_size = 0;
    bool valid = false;
};

struct BenchmarkOptions {
    std::string platform = "local";
    std::string out_path;           // rỗng = không ghi CSV
    int reps = 10;                  // số lần đo (chưa tính lần khởi động)
    std::vector<int> scaling_threads = {1, 2, 4, 8, 16};
    int total_ops = 80000;
};

inline RunStats executeSingleRun(const StrategyEntry& entry, const BenchmarkConfig& cfg) {
    ConcurrentList list(entry.create());

    // Nạp sẵn 50% không gian khóa (các số chẵn) để danh sách có độ dài thực tế
    int initial_size = 0;
    for (int k = 2; k <= cfg.key_range; k += 2) {
        if (list.add(k, "Init")) ++initial_size;
    }

    const int ops_per_thread = cfg.total_ops / cfg.num_threads;
    const int add_threshold = cfg.read_percent + (100 - cfg.read_percent) / 2;
    std::atomic<bool> start_flag{false};
    std::atomic<int> net_delta{0};
    std::vector<std::thread> threads;
    std::vector<std::vector<double>> latencies(cfg.num_threads);

    for (int t = 0; t < cfg.num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(2026 + t);
            std::uniform_int_distribution<int> key_dist(1, cfg.key_range);
            std::uniform_int_distribution<int> op_dist(1, 100);
            std::vector<double>& lat = latencies[t];
            lat.reserve(ops_per_thread / 8 + 1);
            int local_delta = 0;

            while (!start_flag.load(std::memory_order_acquire)) std::this_thread::yield();

            for (int i = 0; i < ops_per_thread; ++i) {
                const int key = key_dist(rng);
                const int op = op_dist(rng);
                const bool sample = (i & 7) == 0;
                std::chrono::steady_clock::time_point t0;
                if (sample) t0 = std::chrono::steady_clock::now();
                if (op <= cfg.read_percent) {
                    list.contains(key);
                } else if (op <= add_threshold) {
                    if (list.add(key, "User")) ++local_delta;
                } else {
                    if (list.remove(key)) --local_delta;
                }
                if (sample) lat.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
            }
            net_delta.fetch_add(local_delta, std::memory_order_relaxed);
        });
    }

    const auto t_start = std::chrono::steady_clock::now();
    start_flag.store(true, std::memory_order_release);
    for (auto& th : threads) th.join();
    const auto t_end = std::chrono::steady_clock::now();

    RunStats r;
    r.actual_ops = ops_per_thread * cfg.num_threads;
    r.elapsed_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    r.ops_per_sec = r.actual_ops / r.elapsed_ms * 1000.0;
    r.final_size = initial_size + net_delta.load();
    r.valid = list.validateStructure(r.final_size);  // ngoài đoạn bấm giờ, các luồng đã join

    std::vector<double> all;
    for (const auto& v : latencies) all.insert(all.end(), v.begin(), v.end());
    if (!all.empty()) {
        std::sort(all.begin(), all.end());
        size_t idx = std::min(all.size() - 1, static_cast<size_t>(all.size() * 0.99));
        r.p99_us = all[idx];
    }
    return r;
}

inline double quantile(std::vector<double> v, double q) {
    std::sort(v.begin(), v.end());
    if (v.empty()) return 0;
    double pos = q * (v.size() - 1);
    size_t lo = static_cast<size_t>(pos);
    size_t hi = std::min(v.size() - 1, lo + 1);
    return v[lo] + (v[hi] - v[lo]) * (pos - lo);
}

inline std::vector<int> parseIntList(const std::string& text) {
    std::vector<int> out;
    std::stringstream ss(text);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (!item.empty()) out.push_back(std::atoi(item.c_str()));
    }
    return out;
}

// Trả về false nếu có lần đo nào làm list sai cấu trúc.
inline bool benchmark(const BenchmarkOptions& opt) {
    std::vector<StrategyEntry> strategies = {{"Fine-Grained", makeFineGrained}, {"Optimistic", makeOptimistic}};
    const int ops = opt.total_ops;

    std::vector<BenchmarkConfig> scenarios;
    scenarios.push_back({"1. Read-Heavy (90/10)", 8, ops, 1000, 90});
    scenarios.push_back({"2. Write-Heavy (40/60)", 8, ops, 1000, 40});
    scenarios.push_back({"3a. High Contention", 8, ops, 40, 70});
    scenarios.push_back({"3b. Low Contention", 8, ops, 4000, 70});
    for (int t : opt.scaling_threads) scenarios.push_back({"4. Scaling (" + std::to_string(t) + "T)", t, ops, 1000, 80});

    std::ofstream csv;
    if (!opt.out_path.empty()) {
        csv.open(opt.out_path);
        if (!csv) {
            std::cerr << "không mở được file CSV: " << opt.out_path << "\n";
            return false;
        }
        csv << "schema_ver,platform,scenario,strategy,threads,key_range,read_pct,total_ops,rep,warmup,elapsed_ms,ops_per_sec,p99_us,final_size,valid\n";
    }

    std::cout << "Benchmark Section 2: " << opt.reps << " lần đo + 1 lần khởi động mỗi cấu hình, nền tảng '" << opt.platform << "'\n";
    std::cout << std::left << std::setw(24) << "Scenario" << std::setw(14) << "Strategy" << std::right << std::setw(8) << "Threads"
              << std::setw(8) << "Keys" << std::setw(12) << "Med ms" << std::setw(10) << "Q1 ms" << std::setw(10) << "Q3 ms"
              << std::setw(12) << "Ops/s" << std::setw(10) << "P99 us\n";
    bool all_valid = true;
    for (const BenchmarkConfig& cfg : scenarios) {
        for (const StrategyEntry& strat : strategies) {
            std::vector<double> ms, ops_s, p99;
            for (int rep = 0; rep <= opt.reps; ++rep) {  // rep 0 = khởi động
                RunStats r = executeSingleRun(strat, cfg);
                if (!r.valid) {
                    all_valid = false;
                    std::cerr << "[FAIL] cấu trúc list sai sau lần đo: " << cfg.scenario_name << " / " << strat.name << " rep " << rep << "\n";
                }
                if (csv.is_open()) {
                    csv << "1," << opt.platform << ",\"" << cfg.scenario_name << "\"," << strat.name << "," << cfg.num_threads << "," << cfg.key_range
                        << "," << cfg.read_percent << "," << r.actual_ops << "," << rep << "," << (rep == 0 ? 1 : 0) << "," << r.elapsed_ms << ","
                        << r.ops_per_sec << "," << r.p99_us << "," << r.final_size << "," << (r.valid ? 1 : 0) << "\n";
                }
                if (rep > 0) {
                    ms.push_back(r.elapsed_ms);
                    ops_s.push_back(r.ops_per_sec);
                    p99.push_back(r.p99_us);
                }
            }
            std::cout << std::left << std::setw(24) << cfg.scenario_name << std::setw(14) << strat.name << std::right << std::setw(8) << cfg.num_threads
                      << std::setw(8) << cfg.key_range << std::fixed << std::setprecision(2) << std::setw(12) << quantile(ms, 0.5)
                      << std::setw(10) << quantile(ms, 0.25) << std::setw(10) << quantile(ms, 0.75) << std::setprecision(0) << std::setw(12)
                      << quantile(ops_s, 0.5) << std::setprecision(2) << std::setw(10) << quantile(p99, 0.5) << std::endl;
        }
    }
    if (csv.is_open()) std::cout << "-> đã ghi " << opt.out_path << "\n";
    return all_valid;
}
