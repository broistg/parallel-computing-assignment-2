// Chương trình kiểm thử độc lập của các list Section 2 (fine-grained và optimistic), Strategy design pattern.
//   ./ex2_list fine | optimistic | both     (không có tham số: hỏi lựa chọn qua stdin như bản đầu)
// Các kiểm tra: hành vi tuần tự so với std::set, warm-up đồng thời, từ chối khóa lính canh, và stress test tranh chấp cao
// (add / remove / contains lẫn lộn); sau đó kiểm tra cấu trúc (có thứ tự, không vòng, lính canh còn nguyên) và số phần tử.
// Mã thoát 0 = mọi kiểm tra đều đạt.
// Thực hiện kiểm tra tuần tự đơn luồng
// Thực hiện kiểm tra tính bất biến cấu trúc
// Thực hiện kiểm tra tính Deadlock Freedom
// Thực hiện kiểm tra 
#pragma once

#include "ConcurrentList.h"
#include "strategies/FineGrained.h"
#include "strategies/Optimistic.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

static std::unique_ptr<ConcurrentList> make_list(int mode) {
    if (mode == 1) return std::make_unique<ConcurrentList>(std::make_unique<FineGrainedStrategy>());
    return std::make_unique<ConcurrentList>(std::make_unique<OptimisticStrategy>());
}

static std::atomic<int> failures (0);
#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        if (!(cond)) {                                                    \
            failures.fetch_add(1, std::memory_order_relaxed);             \
            std::cout << "[FAIL] " << msg << "\n";                        \
        }                                                                 \
    } while (0)


// Kiểm tra trường hợp chạy tuần tự
bool test_correctness_sequential(int mode) {
    int previous_failures = failures.load(std::memory_order_relaxed);
    auto list = make_list(mode);
    std::set<int> ref;
    std::mt19937 rng(1);
    for (int i = 0; i < 20000; ++i) {
        int id = int(rng() % 100) + 1;
        switch (rng() % 3) {
            case 0: CHECK(list->add(id, "somename") == ref.insert(id).second, "add tuần tu " << id); break;
            case 1: CHECK(list->remove(id) == (ref.erase(id) > 0), "remove tuần tu " << id); break;
            default: CHECK(list->contains(id) == (ref.count(id) > 0), "contains tuần tu " << id); break;
        }
    }
    CHECK(list->validateStructure(int(ref.size())), "danh sách liên kết đảm bảo tính bất biến");
    CHECK(!list->remove(kKeyMin), "không được xóa Node head");
    CHECK(!list->remove(kKeyMax), "khong được xóa Node tail");
    CHECK(!list->add(kKeyMin, "somename"), "không được thêm Node id = head");
    CHECK(!list->add(kKeyMax, "somename"), "không được thêm Node id = tail");
    return (failures.load(std::memory_order_relaxed) - previous_failures > 0 ? false : true);
}

// Kiểm tra chống mất dữ liệu (Mỗi luồng một dải ID riêng)
bool test_correctness_disjoint(int mode) {
    int previous_failures = failures.load(std::memory_order_relaxed);
    auto list = make_list(mode);
    const int NUM_THREADS = 8;
    const int ITEMS_PER_THREAD = 500; // Tổng 4,000 phần tử
    std::vector<std::thread> threads;

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&list, t, ITEMS_PER_THREAD]() {
            for (int i = 1; i <= ITEMS_PER_THREAD; ++i) {
                int id = i * NUM_THREADS + t;
                bool ok = list->add(id, "User_" + std::to_string(id));
                CHECK(ok, "Lost Update: Thêm " << id << " duy nhat nhung that bai!");
            }
        });
    }
    for (auto& th : threads) th.join();
    threads.clear();

    // Xác minh đủ 4,000 phần tử đều tồn tại
    for (int t = 0; t < NUM_THREADS; ++t) {
        for (int i = 1; i <= ITEMS_PER_THREAD; ++i) {
            int id = i * NUM_THREADS + t;
            CHECK(list->contains(id), "Lost Update: Phần tử " << id << " bị mất!");
        }
    }

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&list, t, ITEMS_PER_THREAD]() {
            for (int i = 1; i <= ITEMS_PER_THREAD; ++i) {
                int id = i * NUM_THREADS + t;
                bool ok = list->remove(id);
                CHECK(ok, "Remove Update: Không xóa được phần tử " << id << " đang tồn tại!");
            }
        });
    }
    for (auto& th : threads) th.join();

    // Xác minh danh sách sạch hoàn toàn
    for (int t = 0; t < NUM_THREADS; ++t) {
        for (int i = 1; i <= ITEMS_PER_THREAD; ++i) {
            int id = i * NUM_THREADS + t;
            CHECK(!list->contains(id), "Phần tử "<< id << " vẫn tồn tại sau khi xóa!");
        }
    }
    CHECK(list->validateStructure(0), "danh sách liên kết đảm bảo tính bất biến");
    return (failures.load(std::memory_order_relaxed) - previous_failures > 0 ? false : true);
}

// Kiểm tra tranh chấp cao
bool test_correctness_high_contention(int mode) {
    int previous_failures = failures.load(std::memory_order_relaxed);
    auto list = make_list(mode);
    const int NUM_THREADS = 8;
    const int OPS_PER_THREAD = 25000;
    const int MAX_KEY = 30; // Không gian khóa siêu nhỏ (1..30) để tối đa hóa xung đột

    std::atomic<int> net_inserted{0};
    std::vector<std::thread> threads;

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&list, &net_inserted, t]() {
            std::mt19937 rng(100 + t);
            std::uniform_int_distribution<int> key_dist(1, MAX_KEY);
            std::uniform_int_distribution<int> op_dist(0, 99);

            int local_delta = 0;
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = key_dist(rng);
                int op = op_dist(rng);

                if (op < 40) { // 40% add
                    if (list->add(key, "somename")) local_delta++;
                } else if (op < 80) { // 40% remove
                    if (list->remove(key)) local_delta--;
                } else { // 20% contains
                    list->contains(key);
                }
            }
            net_inserted.fetch_add(local_delta, std::memory_order_relaxed);
        });
    }

    for (auto& th : threads) th.join();

    CHECK(list->validateStructure(net_inserted.load()), "danh sách liên kết đảm bảo tính bất biến");
    return (failures.load(std::memory_order_relaxed) - previous_failures > 0 ? false : true);
}

static std::atomic<bool> has_deadlocked_threads{false};

// Kiểm tra Deadlock freedom
bool test_correctness_deadlock(int mode) {
    std::shared_ptr<ConcurrentList> list = make_list(mode);
    list->add(5, "User_5");

    std::promise<void> done_promise;
    std::future<void> done_future = done_promise.get_future();

    // Tách luồng điều phối bằng std::thread + detach() thay vì std::async
    std::thread coordinator([list, p = std::move(done_promise)]() mutable {
        const int ITERS = 50000;
        std::thread t1([&]() {
            for (int i = 0; i < ITERS; ++i) { list->add(2, "User_2"); list->remove(2); }
        });
        std::thread t2([&]() {
            for (int i = 0; i < ITERS; ++i) { list->add(3, "User_3"); list->remove(3); }
        });
        std::thread t3([&]() {
            for (int i = 0; i < ITERS; ++i) { list->add(4, "User_4"); list->remove(4); }
        });
        std::thread t4([&]() {
            for (int i = 0; i < ITERS; ++i) { list->contains(3); list->contains(4); list->contains(5); }
        });

        t1.join(); t2.join(); t3.join(); t4.join();
        p.set_value();
    });
    coordinator.detach();

    if (done_future.wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
        failures.fetch_add(1, std::memory_order_relaxed);
        has_deadlocked_threads.store(true, std::memory_order_relaxed);
        return false;
    }
    // Không treo: danh sách phải còn nguyên vẹn (chỉ còn phần tử 5; các luồng đã kết thúc nên được phép duyệt không khóa).
    int before = failures.load(std::memory_order_relaxed);
    CHECK(list->validateStructure(1), "cấu trúc sau test deadlock (còn đúng 1 phần tử)");
    return failures.load(std::memory_order_relaxed) == before;
}

// only = 0: cả hai list; 1: chỉ fine-grained; 2: chỉ optimistic
bool test_correctness(int only = 0) {
    for (int mode = 1; mode <= 2; mode++) {
        if (only != 0 && only != mode) continue;
        int previous_failures = failures.load(std::memory_order_relaxed);
        std::cout << (mode == 1 ? "===Fine-grained Test Correctness===\n" : "===Optimistic Test Correctness===\n");
        std::cout << (test_correctness_sequential(mode) ? "[PASS]" : "[FAIL]");
        std::cout << " Test 1: Kiểm tra tính bất biến và chống trùng lặp khi chạy đơn luồng\n";
        std::cout << (test_correctness_disjoint(mode) ? "[PASS]" : "[FAIL]");
        std::cout << " Test 2: Kiểm tra chống mất dữ liệu với 4,000 thao tác đồng thời\n";
        std::cout << (test_correctness_high_contention(mode) ? "[PASS]" : "[FAIL]");
        std::cout << " Test 3: Kiểm tra ước lượng 200,000 thao tác dồng thời, tranh chấp cao\n";
        std::cout << (test_correctness_deadlock(mode) ? "[PASS]" : "[FAIL]");
        std::cout << " Test 4: Kiểm tra Deadlock Freedom trên các Node liền kề\n";
        if (mode == 1) {
            std::cout << (failures.load(std::memory_order_relaxed) - previous_failures == 0 ? "ALL FINE-GRAINED STRATEGY TEST PASSED\n" : "");
        } else {
            std::cout << (failures.load(std::memory_order_relaxed) - previous_failures == 0 ? "ALL OPTIMISTIC STRATEGY TEST PASSED\n" : "");
        }
    }
    if (failures.load(std::memory_order_relaxed) == 0) {
        std::cout << "ALL EX2 CHECKS PASSED\n";
        return true;
    }
    std::cout << "EX2 CHECKS FAILED\n";
    if (has_deadlocked_threads.load(std::memory_order_relaxed)) {
        std::cout.flush();
        std::_Exit(1);
    }
    return false;
}
