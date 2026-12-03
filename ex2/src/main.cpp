// ex2_list: kiểm thử và benchmark các list Section 2 (fine-grained và optimistic).
//   ./ex2_list [fine | optimistic | both | test]   chỉ chạy kiểm thử đúng đắn (mặc định: both). Mã thoát 0 = mọi kiểm thử đạt.
//   ./ex2_list bench [--platform <id>] [--out <file.csv>] [--reps N] [--threads 1,2,4,8] [--ops N]   chỉ chạy benchmark
// `make test`, `run_tests.sh` và `make test-tsan` gọi `ex2_list both` nên chỉ chạy kiểm thử (không chạy benchmark).
#include "benchmark.h"
#include "correctness.h"
#include <iostream>
#include <string>

static int usage() {
    std::cout << "cach dung: ex2_list [fine | optimistic | both | test]\n"
                 "           ex2_list bench [--platform id] [--out file.csv] [--reps N] [--threads 1,2,4,8] [--ops N]\n";
    return 2;
}

int main(int argc, char* argv[]) {
    const std::string mode = argc > 1 ? argv[1] : "both";
    if (mode == "fine") return test_correctness(1) ? 0 : 1;
    if (mode == "optimistic") return test_correctness(2) ? 0 : 1;
    if (mode == "both" || mode == "test") return test_correctness(0) ? 0 : 1;
    if (mode == "bench") {
        BenchmarkOptions opt;
        for (int i = 2; i < argc; ++i) {
            const std::string a = argv[i];
            if (i + 1 >= argc) return usage();
            const std::string v = argv[++i];
            if (a == "--platform") opt.platform = v;
            else if (a == "--out") opt.out_path = v;
            else if (a == "--reps") opt.reps = std::max(1, std::atoi(v.c_str()));
            else if (a == "--threads") opt.scaling_threads = parseIntList(v);
            else if (a == "--ops") opt.total_ops = std::max(1000, std::atoi(v.c_str()));
            else return usage();
        }
        if (opt.scaling_threads.empty()) return usage();
        return benchmark(opt) ? 0 : 1;
    }
    return usage();
}
