ROOT_DIR := $(realpath $(dir $(lastword $(MAKEFILE_LIST))))
SCRIPT_DIR := $(ROOT_DIR)/../scripts

PROGRAMS := array_rop string_rop list_rop

BUILD_DIR := $(ROOT_DIR)/build
HOST_BUILD_DIR := $(BUILD_DIR)/host
TARGET_BUILD_DIR := $(BUILD_DIR)/target

HOST_CC ?= cc
TARGET_PREFIX ?= riscv64-linux-gnu-
TARGET_CC ?= $(TARGET_PREFIX)gcc
TARGET_OBJDUMP ?= $(TARGET_PREFIX)objdump
TARGET_STRIP ?= $(TARGET_PREFIX)strip

COMMON_CFLAGS := -O2 -std=c11 -Wall -Wextra -Wpedantic -fno-omit-frame-pointer -fno-optimize-sibling-calls
HOST_CFLAGS := $(COMMON_CFLAGS)
TARGET_CFLAGS := $(COMMON_CFLAGS) -D_GNU_SOURCE
TARGET_LDFLAGS :=

TARGET_HOST ?= debian
TARGET_USER ?= debian
TARGET_PORT ?= 22
TARGET_DIR ?= /home/debian/synthetic_rop

PYTHON ?= python3

.PHONY: all host target clean manifest deploy disasm

all: target

host: $(addprefix $(HOST_BUILD_DIR)/,$(PROGRAMS))

target: $(addprefix $(TARGET_BUILD_DIR)/,$(PROGRAMS))

$(HOST_BUILD_DIR) $(TARGET_BUILD_DIR) $(BUILD_DIR):
	mkdir -p $@

$(HOST_BUILD_DIR)/%: $(ROOT_DIR)/%.c $(ROOT_DIR)/common.c $(ROOT_DIR)/common.h | $(HOST_BUILD_DIR)
	$(HOST_CC) $(HOST_CFLAGS) -I$(ROOT_DIR) -o $@ $(ROOT_DIR)/$*.c $(ROOT_DIR)/common.c

$(TARGET_BUILD_DIR)/%: $(ROOT_DIR)/%.c $(ROOT_DIR)/common.c $(ROOT_DIR)/common.h | $(TARGET_BUILD_DIR)
	$(TARGET_CC) $(TARGET_CFLAGS) -I$(ROOT_DIR) -o $@ $(ROOT_DIR)/$*.c $(ROOT_DIR)/common.c $(TARGET_LDFLAGS)
	$(TARGET_STRIP) $@

manifest: target | $(BUILD_DIR)
	$(PYTHON) $(SCRIPT_DIR)/generate_synthetic_rop_manifest.py \
		--target-dir $(TARGET_DIR) \
		--output $(BUILD_DIR)/synthetic_rop_manifest.json

deploy: target manifest
	ssh -p $(TARGET_PORT) $(TARGET_USER)@$(TARGET_HOST) "mkdir -p $(TARGET_DIR)"
	scp -P $(TARGET_PORT) $(addprefix $(TARGET_BUILD_DIR)/,$(PROGRAMS)) $(TARGET_USER)@$(TARGET_HOST):$(TARGET_DIR)/
	scp -P $(TARGET_PORT) $(BUILD_DIR)/synthetic_rop_manifest.json $(TARGET_USER)@$(TARGET_HOST):$(TARGET_DIR)/

disasm: target | $(BUILD_DIR)
	for prog in $(PROGRAMS); do \
		$(TARGET_OBJDUMP) -d "$(TARGET_BUILD_DIR)/$$prog" >"$(BUILD_DIR)/$$prog.disasm"; \
	done

clean:
	rm -rf $(BUILD_DIR)
