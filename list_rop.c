#include "common.h"

#include <stdlib.h>

typedef struct {
    uint32_t next;
    uint32_t alt;
    uint64_t value;
} synthetic_node_t;

static uint64_t run_list_phase(size_t size, size_t rounds, uint64_t seed) {
    synthetic_node_t *nodes = synthetic_rop_xcalloc(size, sizeof(*nodes));
    uint64_t state = synthetic_rop_mix64(seed ^ (uint64_t)size ^ ((uint64_t)rounds << 3));
    for (size_t i = 0; i < size; ++i) {
        nodes[i].next = (uint32_t)((i * 17U + 29U) % size);
        nodes[i].alt = (uint32_t)((i * 131U + 7U) % size);
        nodes[i].value = synthetic_rop_next_u64(&state);
    }

    uint64_t checksum = synthetic_rop_mix64(seed + 0x3333333333333333ULL);
    for (size_t round = 0; round < rounds; ++round) {
        uint32_t index = (uint32_t)((round * 13U) % size);
        size_t steps = size / 2U + (round & 63U);
        for (size_t step = 0; step < steps; ++step) {
            synthetic_node_t *node = &nodes[index];
            checksum ^= synthetic_rop_mix64(node->value + (uint64_t)step + index);
            node->value = synthetic_rop_mix64(node->value + checksum + round);
            index = (step & 1U) == 0U ? node->next : node->alt;
        }
    }

    checksum ^= nodes[0].value ^ nodes[size / 3U].value ^ nodes[size - 1U].value;
    free(nodes);
    return checksum;
}

int main(int argc, char **argv) {
    synthetic_rop_options_t options = {
        .workload_name = "list_rop",
        .mode = SYNTHETIC_ROP_MODE_NORMAL,
        .problem_size = 32768,
        .benign_rounds = 384,
        .rop_rounds = 65536,
        .seed = 0x3141592653589793ULL,
    };
    synthetic_rop_parse_options(argc, argv, &options);

    size_t pre_rounds = options.benign_rounds * 3U / 5U;
    size_t post_rounds = options.benign_rounds - pre_rounds;

    uint64_t benign_checksum = run_list_phase(options.problem_size, pre_rounds, options.seed);
    uint64_t burst_checksum = options.mode == SYNTHETIC_ROP_MODE_ROP
                                  ? synthetic_rop_chain(options.rop_rounds)
                                  : synthetic_control_burst(options.rop_rounds);
    benign_checksum ^= run_list_phase(options.problem_size / 2U + 3U, post_rounds + 1U, options.seed ^ 0x5a5a5a5a5a5a5a5aULL);

    uint64_t final_checksum = synthetic_rop_mix64(benign_checksum ^ burst_checksum ^ 0x2122232425262728ULL);
    synthetic_rop_report(&options, benign_checksum, burst_checksum, final_checksum);
    return final_checksum == 0 ? 1 : 0;
}
