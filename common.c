#include "common.h"

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void synthetic_rop_usage(FILE *stream, const synthetic_rop_options_t *options) {
    fprintf(stream,
            "Usage: %s [--mode normal|rop] [--size N] [--benign-rounds N] [--rop-rounds N] [--seed N]\n",
            options->workload_name);
}

static uint64_t parse_u64_or_die(const char *name, const char *text) {
    char *end = NULL;
    errno = 0;
    unsigned long long value = strtoull(text, &end, 0);
    if (!text[0] || (end && *end) || errno != 0) {
        fprintf(stderr, "synthetic_rop: invalid value for %s: %s\n", name, text);
        exit(2);
    }
    return (uint64_t)value;
}

const char *synthetic_rop_mode_name(synthetic_rop_mode_t mode) {
    return mode == SYNTHETIC_ROP_MODE_ROP ? "rop" : "normal";
}

void synthetic_rop_parse_options(int argc, char **argv, synthetic_rop_options_t *options) {
    static const struct option long_options[] = {
        {"mode", required_argument, NULL, 'm'},
        {"size", required_argument, NULL, 's'},
        {"benign-rounds", required_argument, NULL, 'b'},
        {"rop-rounds", required_argument, NULL, 'r'},
        {"seed", required_argument, NULL, 'S'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0},
    };

    optind = 1;
    while (1) {
        int option_index = 0;
        int c = getopt_long(argc, argv, "m:s:b:r:S:h", long_options, &option_index);
        if (c == -1) {
            break;
        }
        switch (c) {
        case 'm':
            if (strcmp(optarg, "normal") == 0) {
                options->mode = SYNTHETIC_ROP_MODE_NORMAL;
            } else if (strcmp(optarg, "rop") == 0) {
                options->mode = SYNTHETIC_ROP_MODE_ROP;
            } else {
                fprintf(stderr, "synthetic_rop: unsupported mode %s\n", optarg);
                exit(2);
            }
            break;
        case 's':
            options->problem_size = (size_t)parse_u64_or_die("size", optarg);
            break;
        case 'b':
            options->benign_rounds = (size_t)parse_u64_or_die("benign-rounds", optarg);
            break;
        case 'r':
            options->rop_rounds = (size_t)parse_u64_or_die("rop-rounds", optarg);
            break;
        case 'S':
            options->seed = parse_u64_or_die("seed", optarg);
            break;
        case 'h':
            synthetic_rop_usage(stdout, options);
            exit(0);
        default:
            synthetic_rop_usage(stderr, options);
            exit(2);
        }
    }

    if (options->problem_size == 0 || options->benign_rounds == 0 || options->rop_rounds == 0) {
        fprintf(stderr, "synthetic_rop: size, benign-rounds, and rop-rounds must all be non-zero\n");
        exit(2);
    }
}

uint64_t synthetic_rop_next_u64(uint64_t *state) {
    uint64_t x = *state ? *state : 0x9e3779b97f4a7c15ULL;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * 0x2545f4914f6cdd1dULL;
}

uint64_t synthetic_rop_mix64(uint64_t value) {
    value ^= value >> 33;
    value *= 0xff51afd7ed558ccdULL;
    value ^= value >> 33;
    value *= 0xc4ceb9fe1a85ec53ULL;
    value ^= value >> 33;
    return value;
}

void *synthetic_rop_xcalloc(size_t count, size_t size) {
    void *pointer = calloc(count, size);
    if (!pointer) {
        perror("synthetic_rop: calloc");
        exit(1);
    }
    return pointer;
}

__attribute__((noinline)) uint64_t synthetic_control_burst(size_t rounds) {
    uint64_t acc = 0x243f6a8885a308d3ULL;
    for (size_t i = 0; i < rounds * 4; ++i) {
        acc ^= synthetic_rop_mix64(acc + 0x9e3779b97f4a7c15ULL + (uint64_t)i);
        if ((i & 3U) == 0U) {
            acc += 0xbf58476d1ce4e5b9ULL;
        } else if ((i & 3U) == 1U) {
            acc ^= acc >> 11;
        } else if ((i & 3U) == 2U) {
            acc = (acc << 7) | (acc >> 57);
        } else {
            acc += (acc << 3) ^ (uint64_t)i;
        }
    }
    return acc;
}

#if defined(__riscv) && (__riscv_xlen == 64)
extern uint64_t synthetic_rop_chain_entry(const uintptr_t *chain);
extern void synthetic_rop_gadget_add(void);
extern void synthetic_rop_gadget_rotate(void);
extern void synthetic_rop_gadget_mix(void);
extern void synthetic_rop_gadget_scramble(void);
extern void synthetic_rop_chain_finish(void);

__asm__(
    ".text\n"
    ".align 2\n"
    ".option push\n"
    ".option norvc\n"
    ".globl synthetic_rop_chain_entry\n"
    ".type synthetic_rop_chain_entry,@function\n"
    "synthetic_rop_chain_entry:\n"
    "  addi sp, sp, -48\n"
    "  sd ra, 0(sp)\n"
    "  sd s0, 8(sp)\n"
    "  sd s1, 16(sp)\n"
    "  sd s2, 24(sp)\n"
    "  sd s3, 32(sp)\n"
    "  sd s4, 40(sp)\n"
    "  mv s0, a0\n"
    "  li s2, 0x13579bdf2468ace0\n"
    "  li s3, 0x1122334455667788\n"
    "  li s4, 0x8877665544332211\n"
    "  ld t0, 0(s0)\n"
    "  addi s0, s0, 8\n"
    "  mv ra, t0\n"
    "  ret\n"
    ".globl synthetic_rop_gadget_add\n"
    ".type synthetic_rop_gadget_add,@function\n"
    "synthetic_rop_gadget_add:\n"
    "  add s2, s2, s3\n"
    "  xor s4, s4, s2\n"
    "  ld ra, 0(s0)\n"
    "  addi s0, s0, 8\n"
    "  ret\n"
    ".globl synthetic_rop_gadget_rotate\n"
    ".type synthetic_rop_gadget_rotate,@function\n"
    "synthetic_rop_gadget_rotate:\n"
    "  slli t0, s4, 7\n"
    "  srli t1, s4, 57\n"
    "  or s4, t0, t1\n"
    "  add s3, s3, s4\n"
    "  ld ra, 0(s0)\n"
    "  addi s0, s0, 8\n"
    "  ret\n"
    ".globl synthetic_rop_gadget_mix\n"
    ".type synthetic_rop_gadget_mix,@function\n"
    "synthetic_rop_gadget_mix:\n"
    "  xor s2, s2, s4\n"
    "  addi s3, s3, 49\n"
    "  add s4, s4, s3\n"
    "  ld ra, 0(s0)\n"
    "  addi s0, s0, 8\n"
    "  ret\n"
    ".globl synthetic_rop_gadget_scramble\n"
    ".type synthetic_rop_gadget_scramble,@function\n"
    "synthetic_rop_gadget_scramble:\n"
    "  slli t0, s2, 13\n"
    "  srli t1, s2, 51\n"
    "  or s2, t0, t1\n"
    "  xor s3, s3, s2\n"
    "  ld ra, 0(s0)\n"
    "  addi s0, s0, 8\n"
    "  ret\n"
    ".globl synthetic_rop_chain_finish\n"
    ".type synthetic_rop_chain_finish,@function\n"
    "synthetic_rop_chain_finish:\n"
    "  xor a0, s2, s3\n"
    "  xor a0, a0, s4\n"
    "  ld ra, 0(sp)\n"
    "  ld s0, 8(sp)\n"
    "  ld s1, 16(sp)\n"
    "  ld s2, 24(sp)\n"
    "  ld s3, 32(sp)\n"
    "  ld s4, 40(sp)\n"
    "  addi sp, sp, 48\n"
    "  ret\n"
    ".option pop\n");

uint64_t synthetic_rop_chain(size_t rounds) {
    static void (*const gadgets[])(void) = {
        synthetic_rop_gadget_add,
        synthetic_rop_gadget_rotate,
        synthetic_rop_gadget_mix,
        synthetic_rop_gadget_scramble,
    };
    size_t gadget_count = sizeof(gadgets) / sizeof(gadgets[0]);
    size_t chain_len = rounds * gadget_count + 1U;
    uintptr_t *chain = synthetic_rop_xcalloc(chain_len, sizeof(*chain));
    size_t index = 0;
    for (size_t round = 0; round < rounds; ++round) {
        for (size_t gadget = 0; gadget < gadget_count; ++gadget) {
            chain[index++] = (uintptr_t)gadgets[gadget];
        }
    }
    chain[index] = (uintptr_t)synthetic_rop_chain_finish;
    uint64_t result = synthetic_rop_chain_entry(chain);
    free(chain);
    return result;
}
#else
static __attribute__((noinline)) uint64_t host_gadget_add(uint64_t acc, uint64_t round) {
    return synthetic_rop_mix64(acc + round + 0x9e3779b97f4a7c15ULL);
}

static __attribute__((noinline)) uint64_t host_gadget_rotate(uint64_t acc, uint64_t round) {
    uint64_t rotated = (acc << 9) | (acc >> 55);
    return synthetic_rop_mix64(rotated ^ round);
}

static __attribute__((noinline)) uint64_t host_gadget_mix(uint64_t acc, uint64_t round) {
    return synthetic_rop_mix64((acc ^ 0xbf58476d1ce4e5b9ULL) + (round << 1));
}

static __attribute__((noinline)) uint64_t host_gadget_scramble(uint64_t acc, uint64_t round) {
    return synthetic_rop_mix64(acc + (round * 0x94d049bb133111ebULL));
}

uint64_t synthetic_rop_chain(size_t rounds) {
    uint64_t (*const gadgets[])(uint64_t, uint64_t) = {
        host_gadget_add,
        host_gadget_rotate,
        host_gadget_mix,
        host_gadget_scramble,
    };
    uint64_t acc = 0x13579bdf2468ace0ULL;
    for (size_t round = 0; round < rounds; ++round) {
        for (size_t gadget = 0; gadget < sizeof(gadgets) / sizeof(gadgets[0]); ++gadget) {
            acc = gadgets[gadget](acc, round);
        }
    }
    return acc;
}
#endif

void synthetic_rop_report(const synthetic_rop_options_t *options, uint64_t benign_checksum, uint64_t burst_checksum, uint64_t final_checksum) {
    printf("%s mode=%s size=%zu benign_rounds=%zu rop_rounds=%zu benign_checksum=%" PRIu64 " burst_checksum=%" PRIu64 " final_checksum=%" PRIu64 "\n",
           options->workload_name,
           synthetic_rop_mode_name(options->mode),
           options->problem_size,
           options->benign_rounds,
           options->rop_rounds,
           benign_checksum,
           burst_checksum,
           final_checksum);
}
