/* SPDX-License-Identifier: MIT
 * ML6 Core — Plain-Text `.g6s` to Bytecode (`G6SC v1`) Compiler.
 *
 * Pure C11 with zero external dependencies — compiles inside both the PS5 loader ELFs
 * (so users drop `.g6s` scripts onto USB or `/data/gta6_mods/scripts/` with NO compiler!)
 * and Linux host test binaries.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <gta6/script_vm.h>

typedef struct {
    char     name[32];
    uint32_t total_bytes;
    uint8_t  bytes[G6S_MAX_PROG_BYTES];
} g6s_compiled_t;

/* Compile a NUL-terminated (or length-bounded) `.g6s` plain-text script into verified G6SC v1
 * bytecode. Returns 0 on success, -1 on syntax/bounds error (writing reason to `err`). */
int g6s_compile_text(const char *src, size_t src_len, g6s_compiled_t *out, char *err, size_t err_sz);
