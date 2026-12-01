#include "correctness.h"
#include "benchmark.h"

int main(int argc, char* argv[]) {
    benchmark();
    test_correctness();
    return 0;
}
