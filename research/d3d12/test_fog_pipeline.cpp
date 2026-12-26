// Standalone D3D12 regression. No guest data or window required.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define TA_INTEGER_FOG 1
#include "depth_diff.hpp"
#include "forest_options.h"
#include "projective.hpp"

int main() {
    Context ctx;
    const auto serial = ctx.serial;
    FogPass::prepare(ctx);
    const auto program = ctx.fogPipeline;
    const auto signature = ctx.fogRoot;
    if (!program || !signature) return 1;

    FogPass first(ctx), second(ctx);
    FogPass::prepare(ctx);
    if (ctx.serial != serial || program.Get() != ctx.fogPipeline.Get() ||
        signature.Get() != ctx.fogRoot.Get()) return 2;
    if (first.gpu.Get() == second.gpu.Get() ||
        first.readback.Get() == second.readback.Get()) return 3;

    PgraphProjectiveVertex vertices[3]{};
    for (auto& v : vertices) {
        v.position[0] = v.position[1] = 48;
        v.position[2] = 512;
        v.position[3] = 1;
        for (auto& channel : v.diffuse) channel = 1;
    }
    vertices[1].position[0] = 112;
    vertices[2].position[1] = 112;
    constexpr unsigned inside = 64 * 640 + 64;
    constexpr unsigned outside = 105 * 640 + 105;
    auto checkDraw = [&](FogPass& pass, unsigned z, unsigned color, bool visible) {
        std::vector<UINT> rgba(FogPass::plane, color), depth(FogPass::plane, z);
        pass.run(ctx, vertices, {3}, nullptr, 0, nullptr, nullptr, rgba.data(),
                 depth.data(), 16, 0, nullptr, depth.data());
        return rgba[inside] == (visible ? 0xffffffffu : color) &&
               depth[inside] == (visible ? (512u << 8) | (z & 255u) : z) &&
               rgba[outside] == color && depth[outside] == z;
    };
    // Alternate owners and change the first owner's data on return.
    if (!checkDraw(first, 0x1005a, 0x10203040, true) ||
        !checkDraw(second, 0x30017, 0x80402010, false) ||
        !checkDraw(first, 0x30018, 0x12345678, false) ||
        !checkDraw(second, 0x20072, 0xab987654, true)) return 4;
    if (first.local.Get() == second.local.Get() ||
        first.upload.Get() == second.upload.Get()) return 5;
    puts("Shared fog pipeline, independent buffers and four color/depth/stencil checks passed");
}
