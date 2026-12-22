#include "projective.hpp"
#include "software.hpp"

#include <chrono>

struct Packet {
    PgraphProjectiveDraw state;
    std::vector<PgraphProjectiveVertex> vertices;
    std::vector<BYTE> texture;
    std::vector<UINT> color, depth;
};

Packet readPacket(const char* path) {
    std::ifstream file(path, std::ios::binary);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    char magic[8];
    file.read(magic, 8);
    PgraphProjectiveDraw d{};
    static_assert(sizeof(d)==80 && sizeof(PgraphProjectiveVertex)==40);
    file.read(reinterpret_cast<char*>(&d),sizeof(d));
    if (memcmp(magic,"FGPU0001",8) || !d.width || !d.height || d.width>4096 || d.height>4096 ||
        d.left>=d.right || d.right>d.width || d.top>=d.bottom || d.bottom>d.height ||
        !d.vertex_count || d.vertex_count>1000000 || d.vertex_count%3 ||
        !d.texture_width || !d.texture_height || d.texture_width>4096 || d.texture_height>4096 ||
        d.texture_width%4 || d.texture_height%4 || d.texture_bytes!=d.texture_width*d.texture_height/2 ||
        d.mip_count!=1 || d.mip_first || d.mip_last || d.filter_linear || d.depth_func!=6 ||
        d.depth_write!=1 || d.alpha_func!=4 || d.alpha_ref>255 ||
        d.address_u<1 || d.address_u>3 || d.address_v<1 || d.address_v>3)
        throw std::runtime_error("unsupported packet");
    std::vector<PgraphProjectiveVertex> vertices(d.vertex_count);
    std::vector<BYTE> texture(d.texture_bytes);
    std::vector<UINT> color(d.width*d.height), depth(color.size());
    file.read(reinterpret_cast<char*>(vertices.data()),vertices.size()*sizeof(vertices[0]));
    file.read(reinterpret_cast<char*>(texture.data()),texture.size());
    file.read(reinterpret_cast<char*>(color.data()),color.size()*4);
    file.read(reinterpret_cast<char*>(depth.data()),depth.size()*4);
    for (const auto& vertex : vertices) {
        for (float value : vertex.position)
            if (!std::isfinite(value) || std::abs(value)>1e9f) throw std::runtime_error("invalid position");
        for (float value : vertex.uv)
            if (!std::isfinite(value) || std::abs(value)>1e8f) throw std::runtime_error("invalid texcoord");
        for (float value : vertex.diffuse)
            if (!std::isfinite(value)) throw std::runtime_error("invalid diffuse");
        if (vertex.position[3]<=0) throw std::runtime_error("invalid reciprocal W");
    }
    return {d, std::move(vertices), std::move(texture), std::move(color), std::move(depth)};
}

void emit(const std::vector<UINT>& plane) {
    std::cout.write(reinterpret_cast<const char*>(plane.data()),plane.size()*4);
}

void replay(Context& ctx, Packet packet, bool split) {
    auto& d = packet.state;
    auto color = packet.color;
    auto depth = packet.depth;
    software(d,packet.vertices.data(),packet.texture.data(),color.data(),depth.data());
    emit(color);
    emit(depth);
    std::vector<UINT> counts;
    const UINT chunk = split ? 192 : d.vertex_count;
    for (UINT i=0; i<d.vertex_count; i+=chunk)
        counts.push_back((std::min)(chunk,d.vertex_count-i));
    BatchResources resources(ctx,d);
    draw(ctx,resources,d,packet.vertices.data(),packet.texture.data(),packet.color.data(),packet.depth.data(),counts);
    emit(packet.color);
    emit(packet.depth);
}

using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
}

void benchmark(Context& ctx, int count, char** paths) {
    std::vector<Packet> packets;
    std::vector<PgraphProjectiveVertex> vertices;
    std::vector<UINT> counts;
    for (int i=0; i<count; ++i) {
        auto p = readPacket(paths[i]);
        auto state = p.state;
        if (i) {
            state.vertex_count = packets.front().state.vertex_count;
            if (memcmp(&state,&packets.front().state,sizeof(state)) || p.texture!=packets.front().texture)
                throw std::runtime_error("Batch requires the same draw state and texture");
        }
        if (vertices.size()+p.vertices.size()>1000000) throw std::runtime_error("Batch too large");
        vertices.insert(vertices.end(),p.vertices.begin(),p.vertices.end());
        counts.push_back(p.state.vertex_count);
        packets.push_back(std::move(p));
    }
    const auto& initial = packets.front();
    auto batch = initial.state;
    batch.vertex_count = UINT(vertices.size());
    // Only the first packet seeds the surfaces. Each draw sees all prior writes.
    BatchResources resources(ctx,batch);
    for (int trial=-3; trial<25; ++trial) {
        auto cpuColor = initial.color, cpuDepth = initial.depth;
        auto start = Clock::now();
        for (const auto& p : packets)
            software(p.state,p.vertices.data(),p.texture.data(),cpuColor.data(),cpuDepth.data());
        double cpu = elapsed(start);
        auto color = initial.color, depth = initial.depth;
        start = Clock::now();
        double gpu = draw(ctx,resources,batch,vertices.data(),initial.texture.data(),color.data(),depth.data(),counts);
        double resident = elapsed(start);
        auto controlColor = initial.color, controlDepth = initial.depth;
        start = Clock::now();
        for (const auto& p : packets)
            draw(ctx,resources,p.state,p.vertices.data(),p.texture.data(),controlColor.data(),controlDepth.data(),
                 {p.state.vertex_count});
        double control = elapsed(start);
        if (color!=controlColor || depth!=controlDepth)
            throw std::runtime_error("Resident and round-trip GPU outputs diverged");
        if (trial>=0) {
            std::cerr << "us " << cpu << " " << gpu << " " << resident << " " << control << "\n";
            if (!trial) {
                emit(cpuColor);
                emit(cpuDepth);
                emit(color);
                emit(depth);
            }
        }
    }
}

#include <fcntl.h>
#include <io.h>
int main(int argc, char** argv) try {
    if (argc<2) return 2;
    _setmode(_fileno(stdout),_O_BINARY);
    Context ctx;
    if (argc>2 && !strcmp(argv[1],"--batch")) {
        benchmark(ctx,argc-2,argv+2);
    } else {
        bool split = !strcmp(argv[1],"--split");
        for (int i=split ? 2 : 1; i<argc; ++i) replay(ctx,readPacket(argv[i]),split);
    }
    return std::cout ? 0 : 1;
} catch (HRESULT error) {
    std::cerr << "D3D12 HRESULT " << std::hex << error << "\n";
    return 1;
} catch (const std::exception& error) {
    std::cerr << error.what() << "\n";
    return 1;
}
