#include "benchmark.h"
#include "correctness.h"
#include <iostream>

int main(int argc, char* argv[]) {
    if (test_correctness()) {
        benchmark();
    } else {
        std::cout << "Kiểm tra correctness đã FAIL, không thể tiếp tục benchmark\n";
    }
    
    return 0;
}
