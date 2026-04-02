#ifndef SYNTHETIC_ROP_COMMON_H
#define SYNTHETIC_ROP_COMMON_H

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SYNTHETIC_ROP_MODE_NORMAL = 0,
    SYNTHETIC_ROP_MODE_ROP = 1,
} synthetic_rop_mode_t;

typedef struct {
    const char *workload_name;
    synthetic_rop_mode_t mode;
    size_t problem_size;
    size_t benign_rounds;
    size_t rop_rounds;
    uint64_t seed;
} synthetic_rop_options_t;

void synthetic_rop_parse_options(int argc, char **argv, synthetic_rop_options_t *options);
uint64_t synthetic_rop_next_u64(uint64_t *state);
uint64_t synthetic_rop_mix64(uint64_t value);
void *synthetic_rop_xcalloc(size_t count, size_t size);
uint64_t synthetic_control_burst(size_t rounds);
uint64_t synthetic_rop_chain(size_t rounds);
void synthetic_rop_report(const synthetic_rop_options_t *options, uint64_t benign_checksum, uint64_t burst_checksum, uint64_t final_checksum);
const char *synthetic_rop_mode_name(synthetic_rop_mode_t mode);

#endif
