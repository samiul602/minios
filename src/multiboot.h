/* multiboot.h - the part of the Multiboot info structure we use. */
#ifndef MULTIBOOT_H
#define MULTIBOOT_H
#include <stdint.h>
#define MULTIBOOT_MAGIC 0x2BADB002
typedef struct {
    uint32_t flags;
    uint32_t mem_lower;    /* KB of memory below 1 MB                 */
    uint32_t mem_upper;    /* KB of memory above 1 MB (bit 0 of flags) */
    /* ... more fields we do not need ... */
} multiboot_info_t;
#endif
