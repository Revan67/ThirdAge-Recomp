"""Adapt the pinned private kernel copies for the gameplay target only."""
from pathlib import Path
import sys


def once(source, anchor, replacement):
    if source.count(anchor) != 1:
        raise ValueError(f"Contiguous overlay anchor changed: {anchor[:80]}")
    return source.replace(anchor, replacement)


def stage(layout, bridge):
    inc = '#include "xbox_memory_layout.h"'
    both = inc + '\n#include "ta_contiguous.h"'
    layout = once(layout, inc, both)
    bridge = once(bridge, inc, both)
    # Retain the mapping accessor and the ordinary heap unchanged.
    start = layout.index("/* Bump allocator over the contiguous window")
    stop = layout.index("void *xbox_GetContiguousMemoryBase(", start)
    if "uint32_t xbox_ContiguousAlloc(" not in layout[start:stop]:
        raise ValueError("Missing pinned allocator")
    layout = layout[:start] + layout[stop:]
    layout = once(layout, """uint32_t xbox_ContiguousAllocatedBytes(void)
{
    return g_contig_next - XBOX_CONTIG_BASE;
}
""", "")
    if "g_contig_next" in layout:
        raise ValueError("Unexpected contiguous allocator dependency")
    # Track whether we got the file view or committed fallback. The fake
    # kernel header can share this window, so only release its own mapping.
    layout = once(layout, "if (g_kernel_memory) {\n        VirtualFree(g_kernel_memory,",
                  "if (g_kernel_memory) {\n        if (!g_contig_memory) VirtualFree(g_kernel_memory,")
    layout = once(layout, """        if (!g_contig_memory)
            g_contig_memory = VirtualAlloc(""", """        if (!g_contig_memory && g_contig_mapping) {
            CloseHandle(g_contig_mapping);
            g_contig_mapping = NULL;
        }
        if (!g_contig_memory)
            g_contig_memory = VirtualAlloc(""")
    layout = once(layout, """    if (g_contig_memory) {
        VirtualFree(g_contig_memory, 0, MEM_RELEASE);
        g_contig_memory = NULL;
    }""", """    if (g_contig_memory) {
        if (g_contig_mapping) UnmapViewOfFile(g_contig_memory);
        else VirtualFree(g_contig_memory, 0, MEM_RELEASE);
        g_contig_memory = NULL;
    }
    if (g_contig_mapping) {
        CloseHandle(g_contig_mapping);
        g_contig_mapping = NULL;
    }
    ta_contiguous_reset();""")
    # Constrained requests take the same ownership path as normal pages.
    start = bridge.index("    /*\n     * A caller that constrains the range")
    stop = bridge.index("    xbox_va = xbox_ContiguousAlloc(size, align);", start)
    bridge = bridge[:start] + bridge[stop:]
    bridge = once(bridge, "xbox_va = xbox_ContiguousAlloc(size, align);",
                  "xbox_va = ta_contiguous_alloc(size, low, high, align);")
    bridge = once(bridge, """static void bridge_MmFreeContiguousMemory(void)
{
    uint32_t addr = STACK_ARG(0);
    xbox_HeapFree(addr);""", """static void bridge_MmFreeContiguousMemory(void)
{
    uint32_t addr = STACK_ARG(0);
    ta_contiguous_free(addr);""")
    bridge = once(bridge, """static void bridge_MmQueryAllocationSize(void)
{
    g_eax = xbox_HeapBlockSize(STACK_ARG(0));""", """static void bridge_MmQueryAllocationSize(void)
{
    g_eax = ta_allocation_size(STACK_ARG(0));""")
    bridge = once(bridge, "g_eax = XBOX_CONTIG_BASE + XBOX_CONTIG_SIZE - bytes;",
                  "g_eax = ta_claim_gpu(bytes);")
    return layout, bridge


if __name__ == "__main__":
    x, b, dest = map(Path, sys.argv[1:])
    outputs = stage(x.read_text(encoding="utf-8"), b.read_text(encoding="utf-8"))
    dest.mkdir(parents=True, exist_ok=True)
    for path, text in zip((x, b), outputs):
        (dest / path.name).write_text(text, encoding="utf-8")
