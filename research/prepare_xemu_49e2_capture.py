"""Generate the private Third Age 49E2 readback overlay for xemu v0.8.136."""
import argparse
import hashlib
from pathlib import Path

SOURCE_SHA256 = "cc1d3db0a7f821cae61184a35295c6cea5ce15e9d129ce15d3329adc5029f8e1"
SITE = b"                s->scratch_rw(s->rw_opaque, scratch_buf, scratch_addr, transfer_size, 1);\n"
HOOK = rb"""                /* Observe at most one discriminating Third Age transfer. */
                if (addr == 0x1e && next_block == 0x401e && control == 0x49e2 &&
                    count == 0x280 && dsp_offset == 0x1560 &&
                    scratch_offset == 0xb000 && scratch_base == 0 &&
                    scratch_size == 0xb001 && transfer_size == 2560) {
                    static bool captured, observed;
                    static unsigned matches, zeros;
                    if (!observed && getenv("XEMU_THIRDAGE_49E2_TRACE")) {
                        observed = true;
                        fprintf(stderr, "[THIRDAGE-49E2-SEEN] descriptor matched before nonzero filter\n");
                        fflush(stderr);
                    }
                    if (!captured && getenv("XEMU_THIRDAGE_49E2_TRACE")) {
                        uint32_t words[640];
                        bool informative = false;
                        for (unsigned i = 0; i < 640; ++i) {
                            words[i] = dsp56k_read_memory(s->core, mem_space,
                                                         mem_address + i) & 0xffffff;
                            informative |= words[i] != 0;
                        }
                        ++matches;
                        if (!informative) {
                            ++zeros;
                            /* Inspect only a bounded sample of repeated zero copies. */
                            if (zeros <= 3 || (zeros <= 8192 && zeros % 256 == 0)) {
                                uint8_t bytes[2560];
                                memset(bytes, 0xa5, sizeof(bytes));
                                s->scratch_rw(s->rw_opaque, bytes, scratch_addr,
                                              sizeof(bytes), 0);
                                unsigned nonzero = 0;
                                for (unsigned i = 0; i < sizeof(bytes); ++i)
                                    nonzero += bytes[i] != 0;
                                fprintf(stderr, "[THIRDAGE-49E2-ZERO] match=%u zero=%u destination_nonzero=%u monotonic_us=%" PRId64 "\n",
                                        matches, zeros, nonzero, g_get_monotonic_time());
                                fflush(stderr);
                            }
                        }
                        if (informative) {
                            uint8_t bytes[2560] = {0};
                            s->scratch_rw(s->rw_opaque, bytes, scratch_addr,
                                          sizeof(bytes), 0);
                            captured = true;
                            fprintf(stderr, "[THIRDAGE-49E2] x=%04x scratch=%04x count=%u\n",
                                    (unsigned)dsp_offset, (unsigned)scratch_offset,
                                    (unsigned)count);
                            for (unsigned i = 0; i < 640; ++i) {
                                const uint8_t *p = bytes + i * 4;
                                fprintf(stderr, "[THIRDAGE-49E2] %03u %06x %02x%02x%02x%02x\n",
                                        i, (unsigned)words[i], (unsigned)p[0],
                                        (unsigned)p[1], (unsigned)p[2], (unsigned)p[3]);
                            }
                            fflush(stderr);
                        }
                    }
                }
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    raw = args.source.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256 or raw.count(SITE) != 1:
        parser.error("expected the exact tagged xemu DMA source and one write site")
    with args.output.open("xb") as out:
        out.write(raw.replace(SITE, SITE + HOOK))


if __name__ == "__main__":
    main()
