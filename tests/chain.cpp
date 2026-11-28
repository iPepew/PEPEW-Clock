#include "../PEPEWMiner/check.h"
#include <cstdio>
int main() {
    if (!chainCheck()) return 1;
    std::puts("PEPEW chain vector OK");
}