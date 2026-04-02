#include "common.h"

#include <stdlib.h>

static uint64_t run_string_phase(size_t size, size_t rounds, uint64_t seed) {
    unsigned char *buf_a = synthetic_rop_xcalloc(size + 1U, sizeof(*buf_a));
    unsigned char *buf_b = synthetic_rop_xcalloc(size + 1U, sizeof(*buf_b));
    uint32_t *histogram = synthetic_rop_xcalloc(256U, sizeof(*histogram));
    uint64_t state = synthetic_rop_mix64(seed ^ (uint64_t)size ^ ((uint64_t)rounds << 2));
    for (size_t i = 0; i < size; ++i) {
        buf_a[i] = (unsigned char)(32U + (synthetic_rop_next_u64(&state) % 95U));
    }

    uint64_t checksum = synthetic_rop_mix64(seed + 0x2222222222222222ULL);
    for (size_t round = 0; round < rounds; ++round) {
        size_t vowel_hits = 0;
        uint64_t round_key = synthetic_rop_mix64(seed + (uint64_t)round * 0xbf58476d1ce4e5b9ULL);
        for (size_t i = 0; i < size; ++i) {
            unsigned char current = buf_a[i];
            unsigned char transformed = (unsigned char)(32U + ((current + round_key + i) % 95U));
            size_t out_idx = size - 1U - i;
            buf_b[out_idx] = transformed;
            histogram[transformed] += 1U;
            if (transformed == 'a' || transformed == 'e' || transformed == 'i' || transformed == 'o' || transformed == 'u') {
                vowel_hits += 1U;
            }
            checksum ^= synthetic_rop_mix64((uint64_t)transformed + histogram[(unsigned char)(current ^ (unsigned char)round)]);
        }
        checksum ^= synthetic_rop_mix64((uint64_t)vowel_hits + round_key + round);
        unsigned char *tmp = buf_a;
        buf_a = buf_b;
        buf_b = tmp;
    }

    checksum ^= buf_a[0] ^ buf_a[size / 2U] ^ buf_a[size - 1U];
    free(buf_a);
    free(buf_b);
    free(histogram);
    return checksum;
}

int main(int argc, char **argv) {
    synthetic_rop_options_t options = {
        .workload_name = "string_rop",
        .mode = SYNTHETIC_ROP_MODE_NORMAL,
        .problem_size = 131072,
        .benign_rounds = 96,
        .rop_rounds = 65536,
        .seed = 0x0fedcba987654321ULL,
    };
    synthetic_rop_parse_options(argc, argv, &options);

    size_t pre_rounds = options.benign_rounds * 2U / 3U;
    size_t post_rounds = options.benign_rounds - pre_rounds;

    uint64_t benign_checksum = run_string_phase(options.problem_size, pre_rounds, options.seed);
    uint64_t burst_checksum = options.mode == SYNTHETIC_ROP_MODE_ROP
                                  ? synthetic_rop_chain(options.rop_rounds)
                                  : synthetic_control_burst(options.rop_rounds);
    benign_checksum ^= run_string_phase(options.problem_size / 2U + 17U, post_rounds + 1U, options.seed ^ 0x55aa55aa55aa55aaULL);

    uint64_t final_checksum = synthetic_rop_mix64(benign_checksum ^ burst_checksum ^ 0x1112131415161718ULL);
    synthetic_rop_report(&options, benign_checksum, burst_checksum, final_checksum);
    return final_checksum == 0 ? 1 : 0;
}
