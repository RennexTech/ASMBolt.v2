#pragma once
#include <cstdint>

extern "C" {
    // Runs a Collatz stress test across [1..limit].
    uint64_t asm_heavy_collatz(uint64_t limit);
    // Reads the processor time-stamp counter.
    uint64_t asm_read_tsc(void);
}
