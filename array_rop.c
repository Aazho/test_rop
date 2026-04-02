#include "common.h"

#include <stdlib.h>

static uint64_t run_array_phase(size_t size, size_t rounds, uint64_t seed) {
    uint64_t *buf_a = synthetic_rop_xcalloc(size, sizeof(*buf_a));
    uint64_t *buf_b = synthetic_rop_xcalloc(size, sizeof(*buf_b));
    uint64_t *buf_c = synthetic_rop_xcalloc(size, sizeof(*buf_c));
    uint64_t state = synthetic_rop_mix64(seed ^ (uint64_t)size ^ ((uint64_t)rounds << 1));
    for (size_t i = 0; i < size; ++i) {
        buf_a[i] = synthetic_rop_next_u64(&state);
        buf_b[i] = synthetic_rop_next_u64(&state);
    }

    uint64_t checksum = synthetic_rop_mix64(seed + 0x1111111111111111ULL);
    for (size_t round = 0; round < rounds; ++round) {
        size_t stride = (round % 29U) + 1U;
        uint64_t round_key = synthetic_rop_mix64(seed + (uint64_t)round * 0x9e3779b97f4a7c15ULL);
        for (size_t i = 0; i < size; ++i) {
            size_t idx = (i * stride + round) % size;
            uint64_t mixed = synthetic_rop_mix64(buf_a[idx] + (buf_b[i] ^ round_key) + checksum + idx);
            buf_c[idx] = mixed;
            buf_a[idx] = mixed ^ (checksum >> (i & 7U));
            buf_b[i] = (buf_b[i] << 1) ^ (mixed >> 3) ^ round_key;
            checksum ^= buf_a[idx] + buf_b[i] + (uint64_t)idx;
        }
        if ((round & 7U) == 0U) {
            uint64_t *tmp = buf_a;
            buf_a = buf_b;
            buf_b = buf_c;
            buf_c = tmp;
        }
    }

    checksum ^= buf_a[0] ^ buf_b[size / 2U] ^ buf_c[size - 1U];
    free(buf_a);
    free(buf_b);
    free(buf_c);
    return checksum;
}

int main(int argc, char **argv) {
    synthetic_rop_options_t options = {
        .workload_name = "array_rop",
        .mode = SYNTHETIC_ROP_MODE_NORMAL,
        .problem_size = 65536,
        .benign_rounds = 192,
        .rop_rounds = 65536,
        .seed = 0x123456789abcdef0ULL,
    };
    synthetic_rop_parse_options(argc, argv, &options);

    size_t pre_rounds = options.benign_rounds * 3U / 4U;
    size_t post_rounds = options.benign_rounds - pre_rounds;

    uint64_t benign_checksum = run_array_phase(options.problem_size, pre_rounds, options.seed);
    uint64_t burst_checksum = options.mode == SYNTHETIC_ROP_MODE_ROP
                                  ? synthetic_rop_chain(options.rop_rounds)
                                  : synthetic_control_burst(options.rop_rounds);
    benign_checksum ^= run_array_phase(options.problem_size / 2U + 1U, post_rounds + 1U, options.seed ^ 0xa5a5a5a5a5a5a5a5ULL);

    uint64_t final_checksum = synthetic_rop_mix64(benign_checksum ^ burst_checksum ^ 0x0102030405060708ULL);
    synthetic_rop_report(&options, benign_checksum, burst_checksum, final_checksum);
    return final_checksum == 0 ? 1 : 0;
}
