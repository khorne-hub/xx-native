// Derived from Azahar src/video_core/pica/vertex_loader.cpp, vertex_loader.h, regs_pipeline.h,
// regs_shader.h, shader_unit.cpp, pica_core.cpp, src/video_core/rasterizer_accelerated.cpp,
// src/video_core/renderer_vulkan/vk_instance.cpp, vk_rasterizer.cpp and vk_graphics_pipeline.cpp at
// 5f3306d13cab40bbd5cf38f2cf3ae8b6e6eedca6 (GPL-3.0-or-later: vk_rasterizer.cpp and
// vk_graphics_pipeline.cpp say "GPLv3 or any later version"; every other source named here says
// "GPLv2 or any later version"): the attribute loaders' layout rules (alignment, padding
// components, which register an attribute feeds), the vertex range of a draw
// (AnalyzeVertexArray), the repacking of a loader's data to an aligned stride, the fixed and
// default attribute buffer, the index buffer set-up and the base-vertex rule of the draw.
// Copyright 2023 Citra Emulator Project (vertex_loader.cpp, vertex_loader.h)
// Copyright 2017-2025 Citra Emulator Project / Azahar Emulator Project (regs_pipeline.h,
//   regs_shader.h)
// Copyright 2023-2026 Citra Emulator Project / Azahar Emulator Project (shader_unit.cpp, pica_core.cpp,
//   rasterizer_accelerated.cpp, vk_instance.cpp, vk_rasterizer.cpp, vk_graphics_pipeline.cpp)
//
// Where the interpreter's VertexLoader and the hardware renderers differ, this follows the
// VertexLoader (what the interpreter feeds the vertex shader is the reference): a default
// attribute wins over a loader that also provides it, a later attribute that maps to the same
// register wins, and only the attributes up to the vertex shader's last input (and below the
// number of attributes) are described.
#include "gpu/vertex/vertex_loader.h"
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstring>

#include "gpu/pica/regs.h"
#include "gpu/pica/state.h"
#include "mh4n/log.h"
#include "mh4n/render2.h"

namespace mh4n::gpu::vertex {
namespace {

using pica::BitsOf;

constexpr const char* kLog = "Vertex";
constexpr u32 kTailPadding = kVertexTailPadding;
constexpr u32 kNumLocations = 16;
constexpr u32 kNumLoaders = 12;
constexpr u32 kNumAttributes = 12;
// A draw of more vertices than this is not a draw (the largest an index can name is 65536).
constexpr u32 kMaxArraysVertices = 1u << 24;

// PipelineRegs::VertexAttributeFormat.
constexpr u32 kFmtByte = 0;
constexpr u32 kFmtUByte = 1;
constexpr u32 kFmtShort = 2;
constexpr u32 kFmtFloat = 3;

constexpr u32 kRegAttributeFormats = 0x201; // formats and sizes of attributes 0-7, 4 bits each
constexpr u32 kRegAttributeConfig = 0x202;  // 8-11, mask bits 16-27, max_attribute_index 28-31
constexpr u32 kRegLoaders = 0x203;          // 12 loaders, 3 words each
constexpr u32 kShaderInputMapLow = 0x0B;
constexpr u32 kShaderInputMapHigh = 0x0C;

constexpr u32 AlignUp(u32 value, u32 alignment) {
    return alignment <= 1 ? value : (value + alignment - 1) / alignment * alignment;
}

constexpr u32 ElementSize(u32 format) {
    return format == kFmtFloat ? 4 : (format == kFmtShort ? 2 : 1);
}

// MakeAttributeFormat's integer table (attrib_formats_int), with the 3-component integer cases
// aliased to the 4-component format (needs_emulation in Azahar), returned with the alias flag.
VertexFormat MakeFormat(u32 pica_format, u32 count, bool& alias_w) {
    alias_w = false;
    if (pica_format == kFmtFloat) {
        switch (count) {
        case 1: return VertexFormat::R32_FLOAT;
        case 2: return VertexFormat::R32G32_FLOAT;
        case 3: return VertexFormat::R32G32B32_FLOAT;
        default: return VertexFormat::R32G32B32A32_FLOAT;
        }
    }
    if (count == 3) {
        alias_w = true;
        count = 4;
    }
    const u32 count_index = count == 4 ? 2 : count - 1; // 1, 2, 4 -> 0, 1, 2
    switch (pica_format) {
    case kFmtByte:
        return static_cast<VertexFormat>(static_cast<u32>(VertexFormat::R8_SINT) + count_index);
    case kFmtUByte:
        return static_cast<VertexFormat>(static_cast<u32>(VertexFormat::R8_UINT) + count_index);
    default:
        return static_cast<VertexFormat>(static_cast<u32>(VertexFormat::R16_SINT) + count_index);
    }
}

Conversion ConversionFor(u32 pica_format) {
    // MakeAttribLoadFlag
    switch (pica_format) {
    case kFmtByte:
    case kFmtShort:
        return Conversion::FromSint;
    case kFmtUByte:
        return Conversion::FromUint;
    default:
        return Conversion::None;
    }
}

struct Attr {
    u32 format = 0;
    u32 elements = 0; // GetNumElements
    bool is_default = false;
    bool has_source = false;
    u32 loader = 0;
    u32 offset = 0; // inside the loader's vertex
};

struct Loader {
    u32 data_offset = 0;
    u32 byte_count = 0;
    u32 component_count = 0;
    std::array<u32, 12> components{};
};

enum class LocKind : u8 { Unset, Loader, Fixed };
struct Location {
    LocKind kind = LocKind::Unset;
    u32 attr = 0;
    const pica::Vec4f* value = nullptr;
    u32 fixed_offset = 0;
};

u32 RegisterFor(const pica::PicaState& s, u32 attr) {
    const u64 map = (static_cast<u64>(s.regs[pica::reg::kVs + kShaderInputMapHigh]) << 32) |
                    s.regs[pica::reg::kVs + kShaderInputMapLow];
    return static_cast<u32>((map >> (attr * 4)) & 0xF);
}

u32 ReadU16(const u8* p) {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8);
}

} // namespace

FormatInfo GetFormatInfo(VertexFormat format) {
    switch (format) {
    case VertexFormat::R8_SINT: return {ComponentKind::S8, 1, 1};
    case VertexFormat::R8G8_SINT: return {ComponentKind::S8, 2, 2};
    case VertexFormat::R8G8B8A8_SINT: return {ComponentKind::S8, 4, 4};
    case VertexFormat::R8_UINT: return {ComponentKind::U8, 1, 1};
    case VertexFormat::R8G8_UINT: return {ComponentKind::U8, 2, 2};
    case VertexFormat::R8G8B8A8_UINT: return {ComponentKind::U8, 4, 4};
    case VertexFormat::R16_SINT: return {ComponentKind::S16, 1, 2};
    case VertexFormat::R16G16_SINT: return {ComponentKind::S16, 2, 4};
    case VertexFormat::R16G16B16A16_SINT: return {ComponentKind::S16, 4, 8};
    case VertexFormat::R32_FLOAT: return {ComponentKind::F32, 1, 4};
    case VertexFormat::R32G32_FLOAT: return {ComponentKind::F32, 2, 8};
    case VertexFormat::R32G32B32_FLOAT: return {ComponentKind::F32, 3, 12};
    case VertexFormat::R32G32B32A32_FLOAT: return {ComponentKind::F32, 4, 16};
    }
    return {ComponentKind::F32, 4, 16};
}

const char* ToString(LoadStatus status) {
    switch (status) {
    case LoadStatus::Ok: return "ok";
    case LoadStatus::NoVertices: return "no vertices";
    case LoadStatus::Unmapped: return "vertex or index data outside guest memory";
    case LoadStatus::TooLarge: return "more vertices than any draw has";
    }
    return "?";
}

LoadedDraw VertexLoader::Load(gpu::Host& host, const pica::DrawCall& draw) {
    LoadedDraw out;
    LoadInto(host, draw, out);
    return out;
}

void VertexBuffer::CopyTo(u8* out) const {
    if (source == nullptr) {
        std::memcpy(out, data.data(), data.size());
        return;
    }
    const size_t packed = static_cast<size_t>(source_stride) * vertex_count;
    if (stride == source_stride) {
        std::memcpy(out, source, packed);
    } else {
        // each vertex, then the padding of the aligned stride
        for (u32 v = 0; v < vertex_count; ++v) {
            u8* at = out + static_cast<size_t>(v) * stride;
            std::memcpy(at, source + static_cast<size_t>(v) * source_stride, source_stride);
            std::memset(at + source_stride, 0, stride - source_stride);
        }
    }
    std::memset(out + static_cast<size_t>(stride) * vertex_count, 0, kTailPadding);
}

void VertexLoader::LoadInto(gpu::Host& host, const pica::DrawCall& draw, LoadedDraw& out, bool copy_vertices,
                            bool defer_indices) {
    // `out` starts again as a LoadedDraw{}, its buffers' and index list's storage kept for this draw
    size_t buffers_used = 0;
    out.status = LoadStatus::Ok;
    out.topology = Topology::TriangleList;
    out.attributes = {};
    out.index_type = IndexType::None;
    out.index_data.clear();
    out.count = 0;
    out.base_vertex = 0;
    out.first_vertex = 0;
    out.fan_converted = out.indices_widened_u8 = out.restart_widened = false;
    out.indices_deferred = false;
    out.list = {};
    out.list_low = out.list_high = 0;
    out.index_source = nullptr;
    out.index_source_paddr = 0;
    out.index_source_u16 = false;
    const u8* index_source = nullptr;
    u32 index_source_paddr = 0;
    const auto next_buffer = [&]() -> VertexBuffer& {
        if (buffers_used == out.buffers.size()) {
            out.buffers.emplace_back();
        }
        VertexBuffer& b = out.buffers[buffers_used++];
        b.stride = 0;  // (its data is resized by the caller: a resize to the same size touches nothing)
        b.per_instance = false;
        b.vertex_count = 0;
        b.source = nullptr;
        b.source_stride = 0;
        return b;
    };
    const auto finish = [&]() { out.buffers.resize(buffers_used); };
    const pica::PicaState& s = *draw.state;
    const auto& regs = s.regs;
    const u32 align = std::max<u32>(caps_.stride_alignment, 1);
    const bool native_u8 = caps_.index_uint8 && !caps_.apple;
    const bool native_fans = caps_.triangle_fans && !caps_.apple;

    switch (BitsOf(regs[pica::reg::kTriangleTopology], 8, 2)) {
    case pica::kTopologyList: out.topology = Topology::TriangleList; break;
    case pica::kTopologyStrip: out.topology = Topology::TriangleStrip; break;
    case pica::kTopologyFan: out.topology = Topology::TriangleFan; break;
    default: out.topology = Topology::Shader; break;
    }
    const bool convert_fan = out.topology == Topology::TriangleFan && !native_fans;
    // (SetSourceIndices: an indexed draw's values left in guest memory; only for a caller that defers the list)
    const bool source_only = source_indices_ && defer_indices && !convert_fan && draw.kind == pica::DrawKind::Indexed;
    out.list_from_source = false;

    const bool immediate = draw.kind == pica::DrawKind::Immediate;
    const u32 vs_max = BitsOf(regs[pica::reg::kVs + pica::reg::kShaderInputBufferConfig], 0, 4);

    // ---- the attributes and the loaders (VertexLoader's constructor) -------------------------------
    std::array<Attr, kNumLocations> attrs{};
    std::array<Loader, kNumLoaders> loaders{};
    const u32 num_total = BitsOf(regs[kRegAttributeConfig], 28, 4) + 1;
    const u32 default_mask = BitsOf(regs[kRegAttributeConfig], 16, 12);
    if (!immediate) {
        for (u32 i = 0; i < kNumAttributes; ++i) {
            const u32 word = regs[i < 8 ? kRegAttributeFormats : kRegAttributeConfig];
            const u32 shift = (i % 8) * 4;
            attrs[i].format = BitsOf(word, shift, 2);
            attrs[i].elements = BitsOf(word, shift + 2, 2) + 1;
        }
        for (u32 i = 0; i < kNumLocations; ++i) {
            attrs[i].is_default = i >= kNumAttributes || ((default_mask >> i) & 1u) != 0;
        }
        for (u32 l = 0; l < kNumLoaders; ++l) {
            const u32 base = kRegLoaders + 3 * l;
            Loader& loader = loaders[l];
            loader.data_offset = BitsOf(regs[base], 0, 28);
            loader.byte_count = BitsOf(regs[base + 2], 16, 8);
            loader.component_count = BitsOf(regs[base + 2], 28, 4);
            for (u32 c = 0; c < 8; ++c) {
                loader.components[c] = BitsOf(regs[base + 1], 4 * c, 4);
            }
            for (u32 c = 0; c < 4; ++c) {
                loader.components[8 + c] = BitsOf(regs[base + 2], 4 * c, 4);
            }
            // A loader without data or without a stride provides nothing (the accelerated
            // renderers skip it).
            if (loader.component_count == 0 || loader.byte_count == 0) {
                continue;
            }
            u32 offset = 0;
            for (u32 c = 0; c < loader.component_count; ++c) {
                if (c >= 12) {
                    MH4N_LOG(Error, kLog, "loader {} has more than 12 components", l);
                    break;
                }
                const u32 a = loader.components[c];
                if (a < kNumAttributes) {
                    offset = AlignUp(offset, ElementSize(attrs[a].format));
                    attrs[a].has_source = true; // a later loader overwrites an earlier one
                    attrs[a].loader = l;
                    attrs[a].offset = offset;
                    offset += attrs[a].elements * ElementSize(attrs[a].format);
                } else {
                    // Attribute ids 12-15 are paddings of 4, 8, 12 and 16 bytes.
                    offset = AlignUp(offset, 4) + (a - 11) * 4;
                }
            }
        }
    }

    // ---- which attribute feeds which input register (ShaderUnit::LoadInput) --------------------------
    std::array<Location, kNumLocations> locs{};
    for (u32 a = 0; a <= vs_max; ++a) {
        const u32 reg = RegisterFor(s, a);
        Location loc;
        if (immediate) {
            loc.kind = LocKind::Fixed;
            loc.value = &s.immediate.input_vertex[a];
        } else if (a >= num_total) {
            // not loaded: stays the constant (0, 0, 0, 1)
        } else if (attrs[a].is_default) {
            loc.kind = LocKind::Fixed;
            loc.value = &s.default_attributes[a];
        } else if (attrs[a].has_source) {
            loc.kind = LocKind::Loader;
        }
        loc.attr = a;
        locs[reg] = loc; // a later attribute overwrites an earlier one
    }

    // ---- the range of vertices ---------------------------------------------------------------------------
    u32 vertex_min = 0;
    u32 vertex_num = 0;
    std::vector<u32>& indices = indices_; // Indexed draws: the index values
    indices.clear();
    bool source_u16 = false;
    if (draw.kind == pica::DrawKind::Arrays) {
        vertex_min = draw.vertex_offset;
        vertex_num = draw.num_vertices;
        if (vertex_num == 0) {
            out.status = LoadStatus::NoVertices;
        } else if (vertex_num > kMaxArraysVertices) {
            MH4N_LOG(Warning, kLog, "an Arrays draw of {} vertices is dropped", vertex_num);
            out.status = LoadStatus::TooLarge;
        }
    } else if (draw.kind == pica::DrawKind::Indexed) {
        source_u16 = draw.index_u16;
        const u32 index_size = source_u16 ? 2 : 1;
        const u64 bytes = static_cast<u64>(draw.num_vertices) * index_size;
        if (draw.num_vertices == 0) {
            out.status = LoadStatus::NoVertices;
        } else if (bytes > 0xFFFFFFFFull ||
                   static_cast<u64>(draw.vertex_base_address) + draw.index_offset + bytes >
                       0xFFFFFFFFull) {
            out.status = LoadStatus::Unmapped;
        } else {
            const u8* p = host.PhysicalPointer(draw.vertex_base_address + draw.index_offset,
                                               static_cast<u32>(bytes));
            if (p == nullptr) {
                out.status = LoadStatus::Unmapped;
            } else {
                index_source = p;
                index_source_paddr = draw.vertex_base_address + draw.index_offset;
                u32 lo = 0xFFFFFFFFu;
                u32 hi = 0;
                const u32 n = draw.num_vertices;
                if (source_only) {
                    // (SetSourceIndices: the range only; the values stay where they are)
                    if (source_u16) {
                        u16 lo16 = 0xFFFF, hi16 = 0;
                        u32 i = 0;
#if defined(__aarch64__)
                        // (render2) eight at a time (the scalar loop below was not vectorized: 0.8 % of the Moto's
                        // renderer in Bherna, every pull draw's list read for its range)
                        static const bool neon = Render2On("MH4N_RANGE_NEON");
                        if (neon && n >= 16) {
                            uint16x8_t vlo = vdupq_n_u16(0xFFFF), vhi = vdupq_n_u16(0);
                            for (; i + 8 <= n; i += 8) {
                                const uint16x8_t v = vreinterpretq_u16_u8(vld1q_u8(p + 2 * i));
                                vlo = vminq_u16(vlo, v);
                                vhi = vmaxq_u16(vhi, v);
                            }
                            lo16 = vminvq_u16(vlo);
                            hi16 = vmaxvq_u16(vhi);
                        }
#endif
                        for (; i < n; ++i) {
                            u16 v;
                            std::memcpy(&v, p + 2 * i, 2);
                            lo16 = std::min(lo16, v);
                            hi16 = std::max(hi16, v);
                        }
                        lo = lo16, hi = hi16;
                    } else {
                        u8 lo8 = 0xFF, hi8 = 0;
                        for (u32 i = 0; i < n; ++i) {
                            lo8 = std::min(lo8, p[i]);
                            hi8 = std::max(hi8, p[i]);
                        }
                        lo = lo8, hi = hi8;
                    }
                } else {
                indices.resize(draw.num_vertices);
                // (one loop for each index size, without a test inside: the compiler vectorizes them)
                u32* out_index = indices.data();
                if (source_u16) {
                    for (u32 i = 0; i < n; ++i) {
                        const u32 v = ReadU16(p + 2 * i);
                        out_index[i] = v;
                        lo = std::min(lo, v);
                        hi = std::max(hi, v);
                    }
                } else {
                    for (u32 i = 0; i < n; ++i) {
                        const u32 v = p[i];
                        out_index[i] = v;
                        lo = std::min(lo, v);
                        hi = std::max(hi, v);
                    }
                }
                }
                vertex_min = lo;
                vertex_num = hi - lo + 1;
            }
        }
    } else {
        vertex_num = 1;
    }
    if (out.status != LoadStatus::Ok) {
        ++counters_.draws_dropped;
        finish();
        return;
    }
    out.first_vertex = vertex_min;

    // ---- the buffers --------------------------------------------------------------------------------------
    std::array<bool, kNumLoaders> loader_used{};
    for (const Location& loc : locs) {
        if (loc.kind == LocKind::Loader) {
            loader_used[attrs[loc.attr].loader] = true;
        }
    }
    std::array<u32, kNumLoaders> loader_binding{};
    for (u32 l = 0; l < kNumLoaders; ++l) {
        if (!loader_used[l]) {
            continue;
        }
        const Loader& loader = loaders[l];
        const u64 size = static_cast<u64>(loader.byte_count) * vertex_num;
        const u64 start = static_cast<u64>(draw.vertex_base_address) + loader.data_offset +
                          static_cast<u64>(vertex_min) * loader.byte_count;
        const u8* src = nullptr;
        if (start + size <= 0xFFFFFFFFull) {
            src = host.PhysicalPointer(static_cast<u32>(start), static_cast<u32>(size));
        }
        if (src == nullptr) {
            // (1.0.2.1) told 5 times, then every 1000th (MH3U: bursts of a thousand a session on a player's phone)
            static std::atomic<u64> outside_told{0};
            const u64 told = outside_told.fetch_add(1, std::memory_order_relaxed);
            if (told < 5 || told % 1000 == 0) {
                MH4N_LOG(Warning, kLog, "loader {} reads {} bytes at {:#x}: outside guest memory (the draw is left out; {} so far)",
                         l, size, start, told + 1);
            }
            out.buffers.clear();
            out.index_data.clear();
            out.attributes = {};
            out.count = 0;
            out.base_vertex = 0;
            out.first_vertex = 0;
            out.status = LoadStatus::Unmapped;
            ++counters_.draws_dropped;
            return;
        }
        loader_binding[l] = static_cast<u32>(buffers_used);
        VertexBuffer& buffer = next_buffer();
        buffer.stride = AlignUp(loader.byte_count, align);
        buffer.vertex_count = vertex_num;
        if (!copy_vertices) {
            buffer.data.clear();
            buffer.source = src;
            buffer.source_paddr = static_cast<u32>(start);
            buffer.source_stride = loader.byte_count;
            continue;
        }
        // (resize, not assign: storage kept from the last draw is not cleared first; what the copy does not cover
        // is zeroed below)
        buffer.data.resize(static_cast<size_t>(buffer.stride) * vertex_num + kTailPadding);
        std::memset(buffer.data.data() + static_cast<size_t>(buffer.stride) * vertex_num, 0, kTailPadding);
        if (buffer.stride != loader.byte_count) {
            // the padding between packed vertices in the aligned stride
            for (u32 v = 0; v < vertex_num; ++v) {
                std::memset(buffer.data.data() + static_cast<size_t>(v) * buffer.stride + loader.byte_count, 0,
                            buffer.stride - loader.byte_count);
            }
        }
        if (buffer.stride == loader.byte_count) {
            std::memcpy(buffer.data.data(), src, static_cast<size_t>(loader.byte_count) * vertex_num);
        } else {
            for (u32 v = 0; v < vertex_num; ++v) {
                std::memcpy(buffer.data.data() + static_cast<size_t>(v) * buffer.stride,
                            src + static_cast<size_t>(v) * loader.byte_count, loader.byte_count);
            }
        }
    }

    // The constant buffer: (0, 0, 0, 1) at offset 0, then each fixed value (SetupFixedAttribs).
    const u32 fixed_binding = static_cast<u32>(buffers_used);
    VertexBuffer& fixed = next_buffer();
    fixed.data.clear();
    fixed.per_instance = true;
    fixed.vertex_count = 1;
    auto push_float4 = [&fixed](const float* v) {
        const size_t at = fixed.data.size();
        fixed.data.resize(at + 16);
        std::memcpy(fixed.data.data() + at, v, 16);
    };
    const float one_w[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    push_float4(one_w);
    for (Location& loc : locs) {
        if (loc.kind == LocKind::Fixed) {
            loc.fixed_offset = static_cast<u32>(fixed.data.size());
            push_float4(loc.value->c);
        }
    }
    fixed.stride = AlignUp(static_cast<u32>(fixed.data.size()), align);
    fixed.data.resize(fixed.stride, 0);
    finish();

    for (u32 reg = 0; reg < kNumLocations; ++reg) {
        VertexAttribute& va = out.attributes[reg];
        const Location& loc = locs[reg];
        va.location = reg;
        if (loc.kind == LocKind::Loader) {
            const Attr& a = attrs[loc.attr];
            va.binding = loader_binding[a.loader];
            va.offset = a.offset;
            va.format = MakeFormat(a.format, a.elements, va.alias_w);
            va.components = a.elements;
            va.conversion = ConversionFor(a.format);
        } else {
            va.binding = fixed_binding;
            va.offset = loc.kind == LocKind::Fixed ? loc.fixed_offset : 0;
            va.format = VertexFormat::R32G32B32A32_FLOAT;
            va.components = 4;
            va.conversion = Conversion::None;
        }
    }

    // ---- indices and topology ---------------------------------------------------------------------------------
    if (immediate) {
        out.count = 1;
        ++counters_.draws_loaded;
        return;
    }

    const bool indexed = draw.kind == pica::DrawKind::Indexed;
    if (!indexed && !convert_fan) {
        out.count = draw.num_vertices;
        ++counters_.draws_loaded;
        return;
    }

    std::vector<u32>& list = list_;
    list.clear();
    if (indexed) {
        out.base_vertex = -static_cast<s32>(vertex_min);
        list.swap(indices);
    } else {
        list.resize(draw.num_vertices);
        for (u32 i = 0; i < draw.num_vertices; ++i) {
            list[i] = i;
        }
    }
    if (convert_fan) {
        // A fan (v0, v1, v2, v3, ...) is the triangles (v0, vi, vi+1).
        std::vector<u32>& triangles = triangles_;
        triangles.clear();
        if (list.size() >= 3) {
            triangles.reserve((list.size() - 2) * 3);
            for (size_t i = 1; i + 1 < list.size(); ++i) {
                triangles.push_back(list[0]);
                triangles.push_back(list[i]);
                triangles.push_back(list[i + 1]);
            }
        }
        list.swap(triangles);
        out.topology = Topology::TriangleList;
        out.fan_converted = true;
        ++counters_.fans_converted;
    }
    ++counters_.draws_loaded;
    if (defer_indices && indexed && !convert_fan) {
        out.indices_deferred = true;
        out.list = list;
        out.list_low = vertex_min;
        out.list_high = vertex_min + vertex_num - 1;
        out.count = source_only ? draw.num_vertices : static_cast<u32>(list.size());
        out.index_source = index_source;
        out.index_source_paddr = index_source_paddr;
        out.index_source_u16 = source_u16;
        out.list_from_source = source_only;
        deferred_source_u16_ = source_u16;
        deferred_native_u8_ = native_u8;
        return;
    }
    PackList(out, indexed, source_u16, native_u8);
}

void VertexLoader::PackIndices(LoadedDraw& out) {
    if (!out.indices_deferred) {
        return;
    }
    if (out.list_from_source) {
        PackFromSource(out);
    } else {
        PackList(out, true, deferred_source_u16_, deferred_native_u8_);
    }
    out.indices_deferred = false;
    out.list_from_source = false;
    out.list = {};
    out.index_source = nullptr;
}

// PackList's index data for a list left in guest memory (list_from_source): its values are 8 or 16-bit, so PackList's
// type is U8 (8-bit values, the device takes them) or U16, widened once more when the restart value is among them,
// which is when it is their largest (list_high), the type's largest value. 8-bit values in U8 and 16-bit ones in U16
// are the guest's bytes as they are (little-endian both).
void VertexLoader::PackFromSource(LoadedDraw& out) {
    const bool source_u16 = deferred_source_u16_;
    const u8* p = out.index_source;
    const u32 n = out.count;
    IndexType type = !source_u16 && deferred_native_u8_ ? IndexType::U8 : IndexType::U16;
    out.indices_widened_u8 = !source_u16 && type != IndexType::U8;
    if (caps_.primitive_restart_always_on && out.list_high == (type == IndexType::U8 ? 0xFFu : 0xFFFFu)) {
        type = type == IndexType::U8 ? IndexType::U16 : IndexType::U32;
        out.restart_widened = true;
        ++counters_.restart_widened;
    }
    out.index_type = type;
    const size_t index_size = type == IndexType::U8 ? 1 : (type == IndexType::U16 ? 2 : 4);
    out.index_data.resize(static_cast<size_t>(n) * index_size);
    u8* put = out.index_data.data();
    if (type == IndexType::U8 || (type == IndexType::U16 && source_u16)) {
        std::memcpy(put, p, static_cast<size_t>(n) * index_size);
    } else if (type == IndexType::U16) {  // (8-bit values)
        for (u32 i = 0; i < n; ++i) {
            const u16 v = p[i];
            std::memcpy(put + 2 * i, &v, 2);
        }
    } else if (source_u16) {  // U32
        for (u32 i = 0; i < n; ++i) {
            u16 v16;
            std::memcpy(&v16, p + 2 * i, 2);
            const u32 v = v16;
            std::memcpy(put + 4 * i, &v, 4);
        }
    } else {  // U32 of 8-bit values (not reached: they are U16 at most)
        for (u32 i = 0; i < n; ++i) {
            const u32 v = p[i];
            std::memcpy(put + 4 * i, &v, 4);
        }
    }
}

// The index list (list_) as index data: the narrowest type the device takes, widened past the restart value.
void VertexLoader::PackList(LoadedDraw& out, bool indexed, bool source_u16, bool native_u8) {
    const std::vector<u32>& list = list_;
    u32 max_value = 0;
    for (u32 v : list) {
        max_value = std::max(max_value, v);
    }
    IndexType type = IndexType::U16;
    if (indexed && !source_u16 && native_u8) {
        type = IndexType::U8;
    } else if (max_value > 0xFFFF) {
        type = IndexType::U32;
    }
    out.indices_widened_u8 = indexed && !source_u16 && type != IndexType::U8;
    if (caps_.primitive_restart_always_on && type != IndexType::U32) {
        const u32 restart = type == IndexType::U8 ? 0xFFu : 0xFFFFu;
        if (std::find(list.begin(), list.end(), restart) != list.end()) {
            type = type == IndexType::U8 ? IndexType::U16 : IndexType::U32;
            out.restart_widened = true;
            ++counters_.restart_widened;
        }
    }
    out.index_type = type;
    out.count = static_cast<u32>(list.size());
    const size_t index_size = type == IndexType::U8 ? 1 : (type == IndexType::U16 ? 2 : 4);
    out.index_data.resize(list.size() * index_size);
    u8* put = out.index_data.data();
    static_assert(std::endian::native == std::endian::little, "the index list is little-endian");
    switch (type) {
    case IndexType::U8:
        for (size_t i = 0; i < list.size(); ++i) {
            put[i] = static_cast<u8>(list[i]);
        }
        break;
    case IndexType::U16:
        for (size_t i = 0; i < list.size(); ++i) {
            const u16 v = static_cast<u16>(list[i]);
            std::memcpy(put + 2 * i, &v, 2);
        }
        break;
    default:
        std::memcpy(put, list.data(), 4 * list.size());
        break;
    }
}

} // namespace mh4n::gpu::vertex
