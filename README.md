# Synthetic ROP Workloads

This directory contains a first handwritten Linux user-space corpus for
collecting `normal` vs `rop_like` PMU traces on Rocket FPGA targets.

The workloads are intentionally synthetic and deterministic. Each binary has:

- a long benign C workload
- a middle burst that is either:
  - a synthetic ROP-like gadget chain (`--mode rop`)
  - a non-ROP control burst with similar runtime (`--mode normal`)
- a short benign tail

The three workload families are:

- `array_rop`
- `string_rop`
- `list_rop`

## Build

Cross-build the RISC-V Linux target binaries:

```bash
make -C /Users/azho/Developer/thesis/fpga/vivado-risc-v/synthetic_rop target
```

Optional host smoke build:

```bash
make -C /Users/azho/Developer/thesis/fpga/vivado-risc-v/synthetic_rop host
```

Generate disassembly to inspect `ret` instructions:

```bash
make -C /Users/azho/Developer/thesis/fpga/vivado-risc-v/synthetic_rop disasm
```

## Deploy

Deploy the target binaries and a matching collector manifest to the Linux target:

```bash
make -C /Users/azho/Developer/thesis/fpga/vivado-risc-v/synthetic_rop deploy \
  TARGET_HOST=debian \
  TARGET_USER=debian \
  TARGET_DIR=/home/debian/synthetic_rop
```

## Run

Example benign and positive runs on the target:

```bash
/home/debian/synthetic_rop/array_rop --mode normal
/home/debian/synthetic_rop/array_rop --mode rop
```

Each binary accepts:

- `--mode normal|rop`
- `--size N`
- `--benign-rounds N`
- `--rop-rounds N`
- `--seed N`

## First Counter Check

Before collecting a full dataset, compare the return counter on the target:

```bash
perf stat -e r20000 -- /home/debian/synthetic_rop/array_rop --mode normal
perf stat -e r20000 -- /home/debian/synthetic_rop/array_rop --mode rop
```

The `rop` mode should show a substantial increase in `ret`.

## Dataset Collection

Generate a manifest locally if needed:

```bash
python3 /Users/azho/Developer/thesis/fpga/vivado-risc-v/scripts/generate_synthetic_rop_manifest.py \
  --target-dir /home/debian/synthetic_rop \
  --output /tmp/synthetic_rop_manifest.json
```

Then collect 1 ms windows from the host:

```bash
python3 /Users/azho/Developer/thesis/fpga/vivado-risc-v/scripts/hpm_collect_dataset.py \
  --manifest /tmp/synthetic_rop_manifest.json \
  --output-dir out/synthetic_rop_dataset \
  --host debian \
  --user debian \
  --repetitions 24 \
  --verbose
```

The resulting `windows.csv` and `runs.csv` are intended for binary
`normal` vs `rop_like` baselines.
