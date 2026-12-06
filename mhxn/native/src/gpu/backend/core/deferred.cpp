// Recording on a second thread (mhxx-perf, 2026-11-29).
//
// MHXX's frame on a Moto g06 (Mali-G52) is held by the renderer thread: about 440 draws a frame, and for each the Mali
// driver's own work when the command is recorded (a sixth of the thread, its symbols stripped) after ours. Here the Vulkan
// commands of one thread, the renderer's (Backend::DeferRecordingOnThisThread), are not given to the driver at once: each
// is copied, with what its pointers point to, into a queue that one recording thread ("mh4n-record") gives to the driver
// in the same order. Everything else the renderer does (its own state, the backend's layouts and bindings, the rings, the
// descriptor writes, the objects it makes) stays on its thread as before; only the commands of its command buffers and its
// queue submissions move, so the driver sees the same calls with the same arguments, later and on another core.
//
// What keeps the order:
//   - the volk pointers of the commands a thread may record (every vkCmd* the backend and plume call, the begin, end and
//     reset of a command buffer, vkQueueSubmit) are this file's stubs: on the deferring thread they queue the call, on any
//     other thread they make it at once;
//   - a call whose result depends on what was queued (a fence or a query read, a wait for the queue or the device, a
//     present, a submission with a fence, a command buffer begun or reset by another thread, a command with a pNext chain
//     this file does not copy) first waits until the recording thread has made everything queued before it (Drain);
//   - timeline values are signalled by the queued submissions in the order they were assigned (Backend::Submit assigns
//     them under its lock and queues the submission at once), and a wait for one (vkWaitSemaphores) simply waits longer;
//   - every real queue call (vkQueueSubmit, vkQueuePresentKHR, vkQueueWaitIdle, vkDeviceWaitIdle) takes this file's queue
//     lock, so the recording thread's submissions never run beside another thread's.
// A deferred call that returns a VkResult returns VK_SUCCESS; a failure the recording thread sees is logged (a lost
// device then shows on the next fence or wait, as before).
//
// The recording thread sleeps until a batch is queued (a submission, a command buffer's end, 64 calls, or a drain), and
// on a phone with two kinds of cores it stays on the slower ones (MH4N_DEFER_CPUS): on the Moto g06 the two big cores
// are the game's and the renderer's, and a recording thread there, woken for every call, made the frame slower than
// without it. With it the renderer gets a vertex ring twice as large (native_gpu.cpp): its submissions come later, and
// with 16 MB it waited for the GPU at every turn of the ring.
//
// Measured on the Moto g06 (Mali-G52), XX 1.4 at x1, the same turn one after the other: the Hub quest's area 1 28.8 FPS
// before round 2, 29.2 with every geometry shader compiled, 34.6 with this thread too (1% low 12.5 / 15.0 / 18.8);
// Bherna 26.8 against 26.7 (the renderer's draws 18 % shorter, 1% low 13.9 against 15.0). MH4N_DEFER_PROFILE=1 logs
// the driver's time per kind of call on the recording thread every 5 s.
//
// MH4N_DEFER_RECORDING=0|1 turns it off or on for any device; by default it is on for an ARM (Mali) GPU with timeline
// semaphores on a CPU with at most two cores faster than its slowest kind (DeferRecordingFor), where it was measured to
// help.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <sched.h>
#endif

#include <fmt/format.h>

#include "gpu/backend/core/impl.h"
#include "mh4n/host_thread_name.h"
#include "mh4n/log.h"

namespace mh4n::gpu::rhi {

namespace {

constexpr const char* kLog = "RHI";

// ---- the driver's entry points (volk's pointers before the stubs went in) ----
#define MH4N_DEFERRED_FUNCTIONS(X)                                                                                     \
    X(vkCmdPipelineBarrier)                                                                                            \
    X(vkCmdCopyImage)                                                                                                  \
    X(vkCmdResetQueryPool)                                                                                             \
    X(vkCmdCopyBuffer)                                                                                                 \
    X(vkCmdWriteTimestamp)                                                                                             \
    X(vkCmdPushConstants)                                                                                              \
    X(vkCmdClearAttachments)                                                                                           \
    X(vkCmdBindVertexBuffers)                                                                                          \
    X(vkCmdBindPipeline)                                                                                               \
    X(vkCmdSetViewport)                                                                                                \
    X(vkCmdSetScissor)                                                                                                 \
    X(vkCmdEndRenderPass)                                                                                              \
    X(vkCmdCopyImageToBuffer)                                                                                          \
    X(vkCmdCopyBufferToImage)                                                                                          \
    X(vkCmdBindIndexBuffer)                                                                                            \
    X(vkCmdBindDescriptorSets)                                                                                         \
    X(vkCmdSetStencilWriteMask)                                                                                        \
    X(vkCmdSetStencilReference)                                                                                        \
    X(vkCmdSetStencilCompareMask)                                                                                      \
    X(vkCmdSetDepthBias)                                                                                               \
    X(vkCmdSetBlendConstants)                                                                                          \
    X(vkCmdResolveImage)                                                                                               \
    X(vkCmdEndQuery)                                                                                                   \
    X(vkCmdDrawIndexed)                                                                                                \
    X(vkCmdDraw)                                                                                                       \
    X(vkCmdDispatch)                                                                                                   \
    X(vkCmdClearDepthStencilImage)                                                                                     \
    X(vkCmdClearColorImage)                                                                                            \
    X(vkCmdBlitImage)                                                                                                  \
    X(vkCmdBeginRenderPass)                                                                                            \
    X(vkCmdBeginQuery)                                                                                                 \
    X(vkBeginCommandBuffer)                                                                                            \
    X(vkEndCommandBuffer)                                                                                              \
    X(vkResetCommandBuffer)                                                                                            \
    X(vkQueueSubmit)                                                                                                   \
    X(vkQueuePresentKHR)                                                                                               \
    X(vkQueueWaitIdle)                                                                                                 \
    X(vkDeviceWaitIdle)                                                                                                \
    X(vkWaitForFences)                                                                                                 \
    X(vkResetFences)                                                                                                   \
    X(vkGetFenceStatus)                                                                                                \
    X(vkGetQueryPoolResults)                                                                                           \
    X(vkAllocateCommandBuffers)                                                                                        \
    X(vkFreeCommandBuffers)                                                                                            \
    X(vkResetCommandPool)                                                                                              \
    X(vkDestroyCommandPool)

struct Driver {
#define MH4N_FIELD(name) PFN_##name name = nullptr;
    MH4N_DEFERRED_FUNCTIONS(MH4N_FIELD)
#undef MH4N_FIELD
};
Driver g_driver;

enum class Op : u32 {
    Wrap = 0,
    Begin, End, Reset, BindPipeline, BindSets, BindVertexBuffers, BindIndexBuffer, SetViewport, SetScissor,
    SetBlendConstants, SetStencilCompareMask, SetStencilWriteMask, SetStencilReference, SetDepthBias, PushConstants, Draw,
    DrawIndexed, Dispatch, Barrier, BeginRenderPass, EndRenderPass, CopyBuffer, CopyImage, BlitImage, ResolveImage,
    CopyBufferToImage, CopyImageToBuffer, ClearColorImage, ClearDepthStencilImage, ClearAttachments, ResetQueryPool,
    WriteTimestamp, BeginQuery, EndQuery, Submit,
};

struct Header {
    Op op;
    u32 size;  // the whole record with this header, a multiple of 8
};

constexpr u64 Align8(u64 n) { return (n + 7) & ~u64{7}; }

// The queue: one producer (the deferring thread), one consumer (the recording thread); positions only grow.
class Deferral {
public:
    static constexpr u64 kSize = 4ull << 20;  // (a frame of XX in Bherna queues about 300 KB)
    static constexpr u32 kBatch = 64;

    Deferral() : buffer_(static_cast<u8*>(std::malloc(kSize))) {
        worker_ = std::thread([this] { Run(); });
        worker_.detach();  // (this object is never destroyed: the process's last calls may still go through it)
    }

    // ---- the producer ----
    // Room for one record of `payload` bytes: its payload, valid until Publish.
    u8* Reserve(Op op, u64 payload) {
        const u64 need = Align8(sizeof(Header) + payload);
        u64 h = head_.load(std::memory_order_relaxed);
        u64 off = h % kSize;
        if (off + need > kSize) {  // not one piece before the end: a wrap record over the rest
            WaitForRoom(h, kSize - off + need);
            auto* wrap = reinterpret_cast<Header*>(buffer_ + off);
            wrap->op = Op::Wrap;
            wrap->size = static_cast<u32>(kSize - off);
            h += kSize - off;
            off = 0;
        } else {
            WaitForRoom(h, need);
        }
        auto* header = reinterpret_cast<Header*>(buffer_ + off);
        header->op = op;
        header->size = static_cast<u32>(need);
        pending_ = h + need;
        return buffer_ + off + sizeof(Header);
    }
    // A sleeping recording thread is woken for a batch, not for each call (a wake is a system call on both sides: on the
    // Moto, one per draw cost more than the calls it moved): at a submission or a command buffer's end, or every
    // kBatch calls; a drain wakes it too.
    void Publish(Op op) {
        head_.store(pending_, std::memory_order_seq_cst);
        commands_.fetch_add(1, std::memory_order_relaxed);
        ++unnotified_;
        if ((op == Op::Submit || op == Op::End || unnotified_ >= kBatch) && sleeping_.load(std::memory_order_seq_cst)) {
            unnotified_ = 0;
            std::lock_guard lock(mutex_);
            work_cv_.notify_one();
        }
    }

    // ---- any thread ----
    bool Pending() const { return tail_.load(std::memory_order_acquire) != head_.load(std::memory_order_acquire); }
    // Until the recording thread has made every call queued before this one.
    void Drain() {
        const u64 target = head_.load(std::memory_order_seq_cst);
        if (tail_.load(std::memory_order_seq_cst) >= target) {
            return;
        }
        const auto begin = std::chrono::steady_clock::now();
        waiters_.fetch_add(1, std::memory_order_seq_cst);
        {
            std::unique_lock lock(mutex_);
            work_cv_.notify_one();
            while (tail_.load(std::memory_order_seq_cst) < target) {
                done_cv_.wait_for(lock, std::chrono::milliseconds(2));
            }
        }
        waiters_.fetch_sub(1, std::memory_order_seq_cst);
        drains_.fetch_add(1, std::memory_order_relaxed);
        const u64 waited = static_cast<u64>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin).count());
        drain_ns_.fetch_add(waited, std::memory_order_relaxed);
        if (producer.load(std::memory_order_relaxed) == std::this_thread::get_id()) {  // (render2: the renderer's own)
            producer_drains_.fetch_add(1, std::memory_order_relaxed);
            producer_drain_ns_.fetch_add(waited, std::memory_order_relaxed);
        }
    }

    std::mutex queue_mutex;  // every real queue call, on any thread
    std::atomic<std::thread::id> producer{};
    std::atomic<u64> commands_{0}, drains_{0}, drain_ns_{0}, worker_ns_{0}, direct_{0}, full_waits_{0};
    std::atomic<u64> producer_drains_{0}, producer_drain_ns_{0};  // (render2: Drain's of the deferring thread)

private:
    void WaitForRoom(u64 h, u64 need) {
        if (h + need - tail_.load(std::memory_order_acquire) <= kSize) {
            return;
        }
        full_waits_.fetch_add(1, std::memory_order_relaxed);
        while (h + need - tail_.load(std::memory_order_acquire) > kSize) {
            {
                std::lock_guard lock(mutex_);
                work_cv_.notify_one();
            }
            std::this_thread::yield();
        }
    }

    void Run() {
        SetHostThreadName("mh4n-record");
        PlaceThread();
        u64 t = tail_.load(std::memory_order_relaxed);
        for (;;) {
            u64 h = head_.load(std::memory_order_acquire);
            if (t == h) {
                // nothing queued: asleep until a batch (Publish), a drain, or 5 ms (what came in below a batch)
                std::unique_lock lock(mutex_);
                sleeping_.store(true, std::memory_order_seq_cst);
                done_cv_.notify_all();
                if (head_.load(std::memory_order_seq_cst) == t) {
                    work_cv_.wait_for(lock, std::chrono::milliseconds(5));
                }
                sleeping_.store(false, std::memory_order_seq_cst);
                continue;
            }
            const auto begin = std::chrono::steady_clock::now();
            while (t != h) {
                const auto* header = reinterpret_cast<const Header*>(buffer_ + t % kSize);
                if (header->op != Op::Wrap && profile_) {
                    const auto op_begin = std::chrono::steady_clock::now();
                    Execute(header->op, reinterpret_cast<const u8*>(header + 1));
                    const u32 k = static_cast<u32>(header->op);
                    op_ns_[k] += static_cast<u64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                      std::chrono::steady_clock::now() - op_begin)
                                                      .count());
                    ++op_count_[k];
                } else if (header->op != Op::Wrap) {
                    Execute(header->op, reinterpret_cast<const u8*>(header + 1));
                }
                t += header->size;
                tail_.store(t, std::memory_order_seq_cst);
                if (waiters_.load(std::memory_order_seq_cst) != 0) {
                    std::lock_guard lock(mutex_);
                    done_cv_.notify_all();
                }
            }
            const auto end = std::chrono::steady_clock::now();
            worker_ns_.fetch_add(static_cast<u64>(std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count()),
                                 std::memory_order_relaxed);
            if (profile_ && end - profile_from_ >= std::chrono::seconds(5)) {
                LogProfile(std::chrono::duration<double>(end - profile_from_).count());
                profile_from_ = end;
            }
        }
    }

    // MH4N_DEFER_PROFILE=1: each kind of call's driver time on the recording thread, every 5 s (what Mali's driver
    // spends where, per second).
    void LogProfile(double seconds) {
        static constexpr const char* kNames[] = {
            "wrap", "begin", "end", "reset", "pipeline", "sets", "vertex_buffers", "index_buffer", "viewport", "scissor",
            "blend_constants", "stencil_compare", "stencil_write", "stencil_ref", "depth_bias", "push", "draw",
            "draw_indexed", "dispatch", "barrier", "begin_pass", "end_pass", "copy_buffer", "copy_image", "blit",
            "resolve", "buffer_to_image", "image_to_buffer", "clear_color", "clear_depth", "clear_attachments",
            "reset_queries", "timestamp", "begin_query", "end_query", "submit"};
        std::string line;
        u64 total = 0;
        for (u32 k = 0; k < kOps; ++k) total += op_ns_[k];
        for (u32 k = 0; k < kOps; ++k) {
            if (op_count_[k] == 0) continue;
            line += fmt::format(" {}={:.0f}us/{:.0f}", k < std::size(kNames) ? kNames[k] : "?", op_ns_[k] / 1000.0 / seconds,
                                op_count_[k] / seconds);
            op_ns_[k] = 0;
            op_count_[k] = 0;
        }
        MH4N_LOG(Info, kLog, "rhi: the recording thread a second (driver time/calls): {:.0f}us in all;{}", total / 1000.0 / seconds,
                 line);
    }

    static void Execute(Op op, const u8* p);

    // The recording thread on the slowest cores (MH4N_DEFER_CPUS=little, the default; =any: where the system puts it;
    // or a hexadecimal mask of CPUs). On the Moto g06 the two big cores were already the game's and the renderer's: a
    // third busy thread there took them from the renderer (measured: the frame slower than without it).
    static void PlaceThread() {
#if defined(__linux__)
        const char* env = std::getenv("MH4N_DEFER_CPUS");
        const std::string want = env != nullptr ? env : "little";
        if (want == "any") {
            return;
        }
        cpu_set_t set;
        CPU_ZERO(&set);
        u32 count = 0;
        if (want == "little") {
            std::vector<long> max_khz;
            for (u32 cpu = 0; cpu < 32; ++cpu) {
                const std::string path = "/sys/devices/system/cpu/cpu" + std::to_string(cpu) + "/cpufreq/cpuinfo_max_freq";
                FILE* f = std::fopen(path.c_str(), "r");
                if (f == nullptr) break;
                long khz = 0;
                if (std::fscanf(f, "%ld", &khz) != 1) khz = 0;
                std::fclose(f);
                max_khz.push_back(khz);
            }
            if (max_khz.empty()) return;
            const long lowest = *std::min_element(max_khz.begin(), max_khz.end());
            const long highest = *std::max_element(max_khz.begin(), max_khz.end());
            if (lowest <= 0 || lowest == highest) return;  // (one kind of core: nothing to choose)
            for (u32 cpu = 0; cpu < max_khz.size(); ++cpu) {
                if (max_khz[cpu] == lowest) {
                    CPU_SET(cpu, &set);
                    ++count;
                }
            }
        } else {
            const unsigned long mask = std::strtoul(want.c_str(), nullptr, 16);
            for (u32 cpu = 0; cpu < 32; ++cpu) {
                if ((mask >> cpu) & 1) {
                    CPU_SET(cpu, &set);
                    ++count;
                }
            }
        }
        if (count == 0) return;
        if (sched_setaffinity(0, sizeof(set), &set) != 0) {
            MH4N_LOG(Warning, kLog, "rhi: the recording thread could not be placed ({})", want);
            return;
        }
        MH4N_LOG(Info, kLog, "rhi: the recording thread on {} CPUs ({})", count, want);
#endif
    }

    u8* const buffer_;
    alignas(64) std::atomic<u64> head_{0};
    u64 pending_ = 0;
    u32 unnotified_ = 0;  // calls published since the last wake (the producer's)
    static constexpr u32 kOps = static_cast<u32>(Op::Submit) + 1;
    const bool profile_ = [] {
        const char* env = std::getenv("MH4N_DEFER_PROFILE");
        return env != nullptr && *env == '1';
    }();
    u64 op_ns_[kOps] = {};
    u64 op_count_[kOps] = {};
    std::chrono::steady_clock::time_point profile_from_ = std::chrono::steady_clock::now();
    alignas(64) std::atomic<u64> tail_{0};
    alignas(64) std::atomic<bool> sleeping_{false};
    std::atomic<u32> waiters_{0};
    std::mutex mutex_;
    std::condition_variable work_cv_, done_cv_;
    std::thread worker_;
};

Deferral& TheDeferral() {
    static Deferral* d = new Deferral();  // (never destroyed)
    return *d;
}
std::atomic<bool> g_installed{false};
thread_local bool t_defer = false;

// ---- the records ----
// Each is a fixed part, then its arrays one after the other, each from an 8-byte boundary.
struct Writer {
    u8* p;
    template <typename T> void Put(const T& v) {
        std::memcpy(p, &v, sizeof(T));
        p += Align8(sizeof(T));
    }
    template <typename T> void Array(const T* items, u32 count) {
        if (count != 0) {
            std::memcpy(p, items, sizeof(T) * count);
        }
        p += Align8(sizeof(T) * u64{count});
    }
};
struct Reader {
    const u8* p;
    template <typename T> const T& Get() {
        const T* v = reinterpret_cast<const T*>(p);
        p += Align8(sizeof(T));
        return *v;
    }
    template <typename T> const T* Array(u32 count) {
        const T* v = reinterpret_cast<const T*>(p);
        p += Align8(sizeof(T) * u64{count});
        return count != 0 ? v : nullptr;
    }
};
template <typename T> constexpr u64 SizeOf() { return Align8(sizeof(T)); }
template <typename T> constexpr u64 SizeOf(u32 count) { return Align8(sizeof(T) * u64{count}); }

struct CbOnly { VkCommandBuffer cb; };
struct BeginRec { VkCommandBuffer cb; VkCommandBufferUsageFlags flags; };
struct ResetRec { VkCommandBuffer cb; VkCommandBufferResetFlags flags; };
struct BindPipelineRec { VkCommandBuffer cb; VkPipelineBindPoint point; VkPipeline pipeline; };
struct BindSetsRec { VkCommandBuffer cb; VkPipelineBindPoint point; VkPipelineLayout layout; u32 first, count, dynamic; };
struct VertexBuffersRec { VkCommandBuffer cb; u32 first, count; };
struct IndexBufferRec { VkCommandBuffer cb; VkBuffer buffer; VkDeviceSize offset; VkIndexType type; };
struct RangeRec { VkCommandBuffer cb; u32 first, count; };
struct BlendRec { VkCommandBuffer cb; float c[4]; };
struct StencilRec { VkCommandBuffer cb; VkStencilFaceFlags face; u32 value; };
struct DepthBiasRec { VkCommandBuffer cb; float constant, clamp, slope; };
struct PushRec { VkCommandBuffer cb; VkPipelineLayout layout; VkShaderStageFlags stages; u32 offset, size; };
struct DrawRec { VkCommandBuffer cb; u32 vertices, instances, first_vertex, first_instance; };
struct DrawIndexedRec { VkCommandBuffer cb; u32 indices, instances, first_index; s32 vertex_offset; u32 first_instance; };
struct DispatchRec { VkCommandBuffer cb; u32 x, y, z; };
struct BarrierRec { VkCommandBuffer cb; VkPipelineStageFlags src, dst; VkDependencyFlags flags; u32 memory, buffers, images; };
struct RenderPassRec { VkCommandBuffer cb; VkSubpassContents contents; VkRenderPass pass; VkFramebuffer framebuffer;
                       VkRect2D area; u32 clears; };
struct CopyBufferRec { VkCommandBuffer cb; VkBuffer src, dst; u32 count; };
struct ImageToImageRec { VkCommandBuffer cb; VkImage src; VkImageLayout src_layout; VkImage dst; VkImageLayout dst_layout;
                         u32 count; VkFilter filter; };
struct BufferToImageRec { VkCommandBuffer cb; VkBuffer buffer; VkImage image; VkImageLayout layout; u32 count; };
struct ClearColorRec { VkCommandBuffer cb; VkImage image; VkImageLayout layout; VkClearColorValue color; u32 count; };
struct ClearDepthRec { VkCommandBuffer cb; VkImage image; VkImageLayout layout; VkClearDepthStencilValue value; u32 count; };
struct ClearAttachmentsRec { VkCommandBuffer cb; u32 attachments, rects; };
struct QueryRangeRec { VkCommandBuffer cb; VkQueryPool pool; u32 first, count; };
struct TimestampRec { VkCommandBuffer cb; VkPipelineStageFlagBits stage; VkQueryPool pool; u32 query; };
struct QueryRec { VkCommandBuffer cb; VkQueryPool pool; u32 query; VkQueryControlFlags flags; };
struct SubmitRec { VkQueue queue; u32 waits, buffers, signals, wait_values, signal_values; bool timeline; };

void Note(const char* what, VkResult r) {
    if (r != VK_SUCCESS) {
        MH4N_LOG(Error, kLog, "rhi: the recording thread's {} failed ({})", what, static_cast<int>(r));
    }
}

void Deferral::Execute(Op op, const u8* payload) {
    Reader r{payload};
    const Driver& d = g_driver;
    switch (op) {
    case Op::Wrap: break;
    case Op::Begin: {
        const auto& v = r.Get<BeginRec>();
        VkCommandBufferBeginInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        info.flags = v.flags;
        Note("vkBeginCommandBuffer", d.vkBeginCommandBuffer(v.cb, &info));
        break;
    }
    case Op::End: Note("vkEndCommandBuffer", d.vkEndCommandBuffer(r.Get<CbOnly>().cb)); break;
    case Op::Reset: {
        const auto& v = r.Get<ResetRec>();
        Note("vkResetCommandBuffer", d.vkResetCommandBuffer(v.cb, v.flags));
        break;
    }
    case Op::BindPipeline: {
        const auto& v = r.Get<BindPipelineRec>();
        d.vkCmdBindPipeline(v.cb, v.point, v.pipeline);
        break;
    }
    case Op::BindSets: {
        const auto& v = r.Get<BindSetsRec>();
        const VkDescriptorSet* sets = r.Array<VkDescriptorSet>(v.count);
        const u32* offsets = r.Array<u32>(v.dynamic);
        d.vkCmdBindDescriptorSets(v.cb, v.point, v.layout, v.first, v.count, sets, v.dynamic, offsets);
        break;
    }
    case Op::BindVertexBuffers: {
        const auto& v = r.Get<VertexBuffersRec>();
        const VkBuffer* buffers = r.Array<VkBuffer>(v.count);
        const VkDeviceSize* offsets = r.Array<VkDeviceSize>(v.count);
        d.vkCmdBindVertexBuffers(v.cb, v.first, v.count, buffers, offsets);
        break;
    }
    case Op::BindIndexBuffer: {
        const auto& v = r.Get<IndexBufferRec>();
        d.vkCmdBindIndexBuffer(v.cb, v.buffer, v.offset, v.type);
        break;
    }
    case Op::SetViewport: {
        const auto& v = r.Get<RangeRec>();
        d.vkCmdSetViewport(v.cb, v.first, v.count, r.Array<VkViewport>(v.count));
        break;
    }
    case Op::SetScissor: {
        const auto& v = r.Get<RangeRec>();
        d.vkCmdSetScissor(v.cb, v.first, v.count, r.Array<VkRect2D>(v.count));
        break;
    }
    case Op::SetBlendConstants: {
        const auto& v = r.Get<BlendRec>();
        d.vkCmdSetBlendConstants(v.cb, v.c);
        break;
    }
    case Op::SetStencilCompareMask: {
        const auto& v = r.Get<StencilRec>();
        d.vkCmdSetStencilCompareMask(v.cb, v.face, v.value);
        break;
    }
    case Op::SetStencilWriteMask: {
        const auto& v = r.Get<StencilRec>();
        d.vkCmdSetStencilWriteMask(v.cb, v.face, v.value);
        break;
    }
    case Op::SetStencilReference: {
        const auto& v = r.Get<StencilRec>();
        d.vkCmdSetStencilReference(v.cb, v.face, v.value);
        break;
    }
    case Op::SetDepthBias: {
        const auto& v = r.Get<DepthBiasRec>();
        d.vkCmdSetDepthBias(v.cb, v.constant, v.clamp, v.slope);
        break;
    }
    case Op::PushConstants: {
        const auto& v = r.Get<PushRec>();
        d.vkCmdPushConstants(v.cb, v.layout, v.stages, v.offset, v.size, r.Array<u8>(v.size));
        break;
    }
    case Op::Draw: {
        const auto& v = r.Get<DrawRec>();
        d.vkCmdDraw(v.cb, v.vertices, v.instances, v.first_vertex, v.first_instance);
        break;
    }
    case Op::DrawIndexed: {
        const auto& v = r.Get<DrawIndexedRec>();
        d.vkCmdDrawIndexed(v.cb, v.indices, v.instances, v.first_index, v.vertex_offset, v.first_instance);
        break;
    }
    case Op::Dispatch: {
        const auto& v = r.Get<DispatchRec>();
        d.vkCmdDispatch(v.cb, v.x, v.y, v.z);
        break;
    }
    case Op::Barrier: {
        const auto& v = r.Get<BarrierRec>();
        const VkMemoryBarrier* memory = r.Array<VkMemoryBarrier>(v.memory);
        const VkBufferMemoryBarrier* buffers = r.Array<VkBufferMemoryBarrier>(v.buffers);
        const VkImageMemoryBarrier* images = r.Array<VkImageMemoryBarrier>(v.images);
        d.vkCmdPipelineBarrier(v.cb, v.src, v.dst, v.flags, v.memory, memory, v.buffers, buffers, v.images, images);
        break;
    }
    case Op::BeginRenderPass: {
        const auto& v = r.Get<RenderPassRec>();
        VkRenderPassBeginInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        info.renderPass = v.pass;
        info.framebuffer = v.framebuffer;
        info.renderArea = v.area;
        info.clearValueCount = v.clears;
        info.pClearValues = r.Array<VkClearValue>(v.clears);
        d.vkCmdBeginRenderPass(v.cb, &info, v.contents);
        break;
    }
    case Op::EndRenderPass: d.vkCmdEndRenderPass(r.Get<CbOnly>().cb); break;
    case Op::CopyBuffer: {
        const auto& v = r.Get<CopyBufferRec>();
        d.vkCmdCopyBuffer(v.cb, v.src, v.dst, v.count, r.Array<VkBufferCopy>(v.count));
        break;
    }
    case Op::CopyImage: {
        const auto& v = r.Get<ImageToImageRec>();
        d.vkCmdCopyImage(v.cb, v.src, v.src_layout, v.dst, v.dst_layout, v.count, r.Array<VkImageCopy>(v.count));
        break;
    }
    case Op::BlitImage: {
        const auto& v = r.Get<ImageToImageRec>();
        d.vkCmdBlitImage(v.cb, v.src, v.src_layout, v.dst, v.dst_layout, v.count, r.Array<VkImageBlit>(v.count), v.filter);
        break;
    }
    case Op::ResolveImage: {
        const auto& v = r.Get<ImageToImageRec>();
        d.vkCmdResolveImage(v.cb, v.src, v.src_layout, v.dst, v.dst_layout, v.count, r.Array<VkImageResolve>(v.count));
        break;
    }
    case Op::CopyBufferToImage: {
        const auto& v = r.Get<BufferToImageRec>();
        d.vkCmdCopyBufferToImage(v.cb, v.buffer, v.image, v.layout, v.count, r.Array<VkBufferImageCopy>(v.count));
        break;
    }
    case Op::CopyImageToBuffer: {
        const auto& v = r.Get<BufferToImageRec>();
        d.vkCmdCopyImageToBuffer(v.cb, v.image, v.layout, v.buffer, v.count, r.Array<VkBufferImageCopy>(v.count));
        break;
    }
    case Op::ClearColorImage: {
        const auto& v = r.Get<ClearColorRec>();
        d.vkCmdClearColorImage(v.cb, v.image, v.layout, &v.color, v.count, r.Array<VkImageSubresourceRange>(v.count));
        break;
    }
    case Op::ClearDepthStencilImage: {
        const auto& v = r.Get<ClearDepthRec>();
        d.vkCmdClearDepthStencilImage(v.cb, v.image, v.layout, &v.value, v.count,
                                      r.Array<VkImageSubresourceRange>(v.count));
        break;
    }
    case Op::ClearAttachments: {
        const auto& v = r.Get<ClearAttachmentsRec>();
        const VkClearAttachment* attachments = r.Array<VkClearAttachment>(v.attachments);
        d.vkCmdClearAttachments(v.cb, v.attachments, attachments, v.rects, r.Array<VkClearRect>(v.rects));
        break;
    }
    case Op::ResetQueryPool: {
        const auto& v = r.Get<QueryRangeRec>();
        d.vkCmdResetQueryPool(v.cb, v.pool, v.first, v.count);
        break;
    }
    case Op::WriteTimestamp: {
        const auto& v = r.Get<TimestampRec>();
        d.vkCmdWriteTimestamp(v.cb, v.stage, v.pool, v.query);
        break;
    }
    case Op::BeginQuery: {
        const auto& v = r.Get<QueryRec>();
        d.vkCmdBeginQuery(v.cb, v.pool, v.query, v.flags);
        break;
    }
    case Op::EndQuery: {
        const auto& v = r.Get<QueryRec>();
        d.vkCmdEndQuery(v.cb, v.pool, v.query);
        break;
    }
    case Op::Submit: {
        const auto& v = r.Get<SubmitRec>();
        VkSubmitInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        info.waitSemaphoreCount = v.waits;
        info.pWaitSemaphores = r.Array<VkSemaphore>(v.waits);
        info.pWaitDstStageMask = r.Array<VkPipelineStageFlags>(v.waits);
        info.commandBufferCount = v.buffers;
        info.pCommandBuffers = r.Array<VkCommandBuffer>(v.buffers);
        info.signalSemaphoreCount = v.signals;
        info.pSignalSemaphores = r.Array<VkSemaphore>(v.signals);
        VkTimelineSemaphoreSubmitInfo timeline = {};
        if (v.timeline) {
            timeline.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
            timeline.waitSemaphoreValueCount = v.wait_values;
            timeline.pWaitSemaphoreValues = r.Array<u64>(v.wait_values);
            timeline.signalSemaphoreValueCount = v.signal_values;
            timeline.pSignalSemaphoreValues = r.Array<u64>(v.signal_values);
            info.pNext = &timeline;
        }
        VkResult result;
        {
            std::lock_guard lock(TheDeferral().queue_mutex);
            result = d.vkQueueSubmit(v.queue, 1, &info, VK_NULL_HANDLE);
        }
        Note("vkQueueSubmit", result);
        break;
    }
    }
}

// ---- the stubs ----
// On the deferring thread: queued. Elsewhere: made at once. A call this file cannot copy: queued calls first, then at once.
void Direct() {
    Deferral& q = TheDeferral();
    q.direct_.fetch_add(1, std::memory_order_relaxed);
    q.Drain();
}
void DrainIfPending() {
    Deferral& q = TheDeferral();
    if (q.Pending()) {
        q.Drain();
    }
}

VKAPI_ATTR VkResult VKAPI_CALL SBeginCommandBuffer(VkCommandBuffer cb, const VkCommandBufferBeginInfo* info) {
    if (!t_defer) {
        DrainIfPending();  // (a command buffer the recording thread may still have: given back without a submission)
        return g_driver.vkBeginCommandBuffer(cb, info);
    }
    if (info->pNext != nullptr || info->pInheritanceInfo != nullptr) {
        Direct();
        return g_driver.vkBeginCommandBuffer(cb, info);
    }
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::Begin, SizeOf<BeginRec>())};
    w.Put(BeginRec{cb, info->flags});
    q.Publish(Op::Begin);
    return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL SEndCommandBuffer(VkCommandBuffer cb) {
    if (!t_defer) return g_driver.vkEndCommandBuffer(cb);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::End, SizeOf<CbOnly>())};
    w.Put(CbOnly{cb});
    q.Publish(Op::End);
    return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL SResetCommandBuffer(VkCommandBuffer cb, VkCommandBufferResetFlags flags) {
    if (!t_defer) {
        DrainIfPending();
        return g_driver.vkResetCommandBuffer(cb, flags);
    }
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::Reset, SizeOf<ResetRec>())};
    w.Put(ResetRec{cb, flags});
    q.Publish(Op::Reset);
    return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL SCmdBindPipeline(VkCommandBuffer cb, VkPipelineBindPoint point, VkPipeline pipeline) {
    if (!t_defer) return g_driver.vkCmdBindPipeline(cb, point, pipeline);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::BindPipeline, SizeOf<BindPipelineRec>())};
    w.Put(BindPipelineRec{cb, point, pipeline});
    q.Publish(Op::BindPipeline);
}
VKAPI_ATTR void VKAPI_CALL SCmdBindDescriptorSets(VkCommandBuffer cb, VkPipelineBindPoint point, VkPipelineLayout layout,
                                                  u32 first, u32 count, const VkDescriptorSet* sets, u32 dynamic,
                                                  const u32* offsets) {
    if (!t_defer) return g_driver.vkCmdBindDescriptorSets(cb, point, layout, first, count, sets, dynamic, offsets);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::BindSets, SizeOf<BindSetsRec>() + SizeOf<VkDescriptorSet>(count) + SizeOf<u32>(dynamic))};
    w.Put(BindSetsRec{cb, point, layout, first, count, dynamic});
    w.Array(sets, count);
    w.Array(offsets, dynamic);
    q.Publish(Op::BindSets);
}
VKAPI_ATTR void VKAPI_CALL SCmdBindVertexBuffers(VkCommandBuffer cb, u32 first, u32 count, const VkBuffer* buffers,
                                                 const VkDeviceSize* offsets) {
    if (!t_defer) return g_driver.vkCmdBindVertexBuffers(cb, first, count, buffers, offsets);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::BindVertexBuffers,
                       SizeOf<VertexBuffersRec>() + SizeOf<VkBuffer>(count) + SizeOf<VkDeviceSize>(count))};
    w.Put(VertexBuffersRec{cb, first, count});
    w.Array(buffers, count);
    w.Array(offsets, count);
    q.Publish(Op::BindVertexBuffers);
}
VKAPI_ATTR void VKAPI_CALL SCmdBindIndexBuffer(VkCommandBuffer cb, VkBuffer buffer, VkDeviceSize offset, VkIndexType type) {
    if (!t_defer) return g_driver.vkCmdBindIndexBuffer(cb, buffer, offset, type);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::BindIndexBuffer, SizeOf<IndexBufferRec>())};
    w.Put(IndexBufferRec{cb, buffer, offset, type});
    q.Publish(Op::BindIndexBuffer);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetViewport(VkCommandBuffer cb, u32 first, u32 count, const VkViewport* viewports) {
    if (!t_defer) return g_driver.vkCmdSetViewport(cb, first, count, viewports);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::SetViewport, SizeOf<RangeRec>() + SizeOf<VkViewport>(count))};
    w.Put(RangeRec{cb, first, count});
    w.Array(viewports, count);
    q.Publish(Op::SetViewport);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetScissor(VkCommandBuffer cb, u32 first, u32 count, const VkRect2D* rects) {
    if (!t_defer) return g_driver.vkCmdSetScissor(cb, first, count, rects);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::SetScissor, SizeOf<RangeRec>() + SizeOf<VkRect2D>(count))};
    w.Put(RangeRec{cb, first, count});
    w.Array(rects, count);
    q.Publish(Op::SetScissor);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetBlendConstants(VkCommandBuffer cb, const float constants[4]) {
    if (!t_defer) return g_driver.vkCmdSetBlendConstants(cb, constants);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::SetBlendConstants, SizeOf<BlendRec>())};
    w.Put(BlendRec{cb, {constants[0], constants[1], constants[2], constants[3]}});
    q.Publish(Op::SetBlendConstants);
}
template <Op kOp>
void QueueStencil(VkCommandBuffer cb, VkStencilFaceFlags face, u32 value) {
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(kOp, SizeOf<StencilRec>())};
    w.Put(StencilRec{cb, face, value});
    q.Publish(kOp);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetStencilCompareMask(VkCommandBuffer cb, VkStencilFaceFlags face, u32 value) {
    if (!t_defer) return g_driver.vkCmdSetStencilCompareMask(cb, face, value);
    QueueStencil<Op::SetStencilCompareMask>(cb, face, value);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetStencilWriteMask(VkCommandBuffer cb, VkStencilFaceFlags face, u32 value) {
    if (!t_defer) return g_driver.vkCmdSetStencilWriteMask(cb, face, value);
    QueueStencil<Op::SetStencilWriteMask>(cb, face, value);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetStencilReference(VkCommandBuffer cb, VkStencilFaceFlags face, u32 value) {
    if (!t_defer) return g_driver.vkCmdSetStencilReference(cb, face, value);
    QueueStencil<Op::SetStencilReference>(cb, face, value);
}
VKAPI_ATTR void VKAPI_CALL SCmdSetDepthBias(VkCommandBuffer cb, float constant, float clamp, float slope) {
    if (!t_defer) return g_driver.vkCmdSetDepthBias(cb, constant, clamp, slope);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::SetDepthBias, SizeOf<DepthBiasRec>())};
    w.Put(DepthBiasRec{cb, constant, clamp, slope});
    q.Publish(Op::SetDepthBias);
}
VKAPI_ATTR void VKAPI_CALL SCmdPushConstants(VkCommandBuffer cb, VkPipelineLayout layout, VkShaderStageFlags stages,
                                             u32 offset, u32 size, const void* values) {
    if (!t_defer) return g_driver.vkCmdPushConstants(cb, layout, stages, offset, size, values);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::PushConstants, SizeOf<PushRec>() + SizeOf<u8>(size))};
    w.Put(PushRec{cb, layout, stages, offset, size});
    w.Array(static_cast<const u8*>(values), size);
    q.Publish(Op::PushConstants);
}
VKAPI_ATTR void VKAPI_CALL SCmdDraw(VkCommandBuffer cb, u32 vertices, u32 instances, u32 first_vertex, u32 first_instance) {
    if (!t_defer) return g_driver.vkCmdDraw(cb, vertices, instances, first_vertex, first_instance);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::Draw, SizeOf<DrawRec>())};
    w.Put(DrawRec{cb, vertices, instances, first_vertex, first_instance});
    q.Publish(Op::Draw);
}
VKAPI_ATTR void VKAPI_CALL SCmdDrawIndexed(VkCommandBuffer cb, u32 indices, u32 instances, u32 first_index,
                                           s32 vertex_offset, u32 first_instance) {
    if (!t_defer) return g_driver.vkCmdDrawIndexed(cb, indices, instances, first_index, vertex_offset, first_instance);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::DrawIndexed, SizeOf<DrawIndexedRec>())};
    w.Put(DrawIndexedRec{cb, indices, instances, first_index, vertex_offset, first_instance});
    q.Publish(Op::DrawIndexed);
}
VKAPI_ATTR void VKAPI_CALL SCmdDispatch(VkCommandBuffer cb, u32 x, u32 y, u32 z) {
    if (!t_defer) return g_driver.vkCmdDispatch(cb, x, y, z);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::Dispatch, SizeOf<DispatchRec>())};
    w.Put(DispatchRec{cb, x, y, z});
    q.Publish(Op::Dispatch);
}
template <typename T> bool AnyNext(const T* items, u32 count) {
    for (u32 i = 0; i < count; ++i) {
        if (items[i].pNext != nullptr) return true;
    }
    return false;
}
VKAPI_ATTR void VKAPI_CALL SCmdPipelineBarrier(VkCommandBuffer cb, VkPipelineStageFlags src, VkPipelineStageFlags dst,
                                               VkDependencyFlags flags, u32 memory_count, const VkMemoryBarrier* memory,
                                               u32 buffer_count, const VkBufferMemoryBarrier* buffers, u32 image_count,
                                               const VkImageMemoryBarrier* images) {
    if (t_defer && (AnyNext(memory, memory_count) || AnyNext(buffers, buffer_count) || AnyNext(images, image_count))) {
        Direct();
    } else if (t_defer) {
        Deferral& q = TheDeferral();
        Writer w{q.Reserve(Op::Barrier, SizeOf<BarrierRec>() + SizeOf<VkMemoryBarrier>(memory_count) +
                                            SizeOf<VkBufferMemoryBarrier>(buffer_count) +
                                            SizeOf<VkImageMemoryBarrier>(image_count))};
        w.Put(BarrierRec{cb, src, dst, flags, memory_count, buffer_count, image_count});
        w.Array(memory, memory_count);
        w.Array(buffers, buffer_count);
        w.Array(images, image_count);
        q.Publish(Op::Barrier);
        return;
    }
    g_driver.vkCmdPipelineBarrier(cb, src, dst, flags, memory_count, memory, buffer_count, buffers, image_count, images);
}
VKAPI_ATTR void VKAPI_CALL SCmdBeginRenderPass(VkCommandBuffer cb, const VkRenderPassBeginInfo* info,
                                               VkSubpassContents contents) {
    if (t_defer && info->pNext == nullptr) {
        Deferral& q = TheDeferral();
        Writer w{q.Reserve(Op::BeginRenderPass, SizeOf<RenderPassRec>() + SizeOf<VkClearValue>(info->clearValueCount))};
        w.Put(RenderPassRec{cb, contents, info->renderPass, info->framebuffer, info->renderArea, info->clearValueCount});
        w.Array(info->pClearValues, info->clearValueCount);
        q.Publish(Op::BeginRenderPass);
        return;
    }
    if (t_defer) Direct();
    g_driver.vkCmdBeginRenderPass(cb, info, contents);
}
VKAPI_ATTR void VKAPI_CALL SCmdEndRenderPass(VkCommandBuffer cb) {
    if (!t_defer) return g_driver.vkCmdEndRenderPass(cb);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::EndRenderPass, SizeOf<CbOnly>())};
    w.Put(CbOnly{cb});
    q.Publish(Op::EndRenderPass);
}
VKAPI_ATTR void VKAPI_CALL SCmdCopyBuffer(VkCommandBuffer cb, VkBuffer src, VkBuffer dst, u32 count,
                                          const VkBufferCopy* regions) {
    if (!t_defer) return g_driver.vkCmdCopyBuffer(cb, src, dst, count, regions);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::CopyBuffer, SizeOf<CopyBufferRec>() + SizeOf<VkBufferCopy>(count))};
    w.Put(CopyBufferRec{cb, src, dst, count});
    w.Array(regions, count);
    q.Publish(Op::CopyBuffer);
}
template <Op kOp, typename Region>
void QueueImageToImage(VkCommandBuffer cb, VkImage src, VkImageLayout src_layout, VkImage dst, VkImageLayout dst_layout,
                       u32 count, const Region* regions, VkFilter filter) {
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(kOp, SizeOf<ImageToImageRec>() + SizeOf<Region>(count))};
    w.Put(ImageToImageRec{cb, src, src_layout, dst, dst_layout, count, filter});
    w.Array(regions, count);
    q.Publish(kOp);
}
VKAPI_ATTR void VKAPI_CALL SCmdCopyImage(VkCommandBuffer cb, VkImage src, VkImageLayout src_layout, VkImage dst,
                                         VkImageLayout dst_layout, u32 count, const VkImageCopy* regions) {
    if (!t_defer) return g_driver.vkCmdCopyImage(cb, src, src_layout, dst, dst_layout, count, regions);
    QueueImageToImage<Op::CopyImage>(cb, src, src_layout, dst, dst_layout, count, regions, VK_FILTER_NEAREST);
}
VKAPI_ATTR void VKAPI_CALL SCmdBlitImage(VkCommandBuffer cb, VkImage src, VkImageLayout src_layout, VkImage dst,
                                         VkImageLayout dst_layout, u32 count, const VkImageBlit* regions, VkFilter filter) {
    if (!t_defer) return g_driver.vkCmdBlitImage(cb, src, src_layout, dst, dst_layout, count, regions, filter);
    QueueImageToImage<Op::BlitImage>(cb, src, src_layout, dst, dst_layout, count, regions, filter);
}
VKAPI_ATTR void VKAPI_CALL SCmdResolveImage(VkCommandBuffer cb, VkImage src, VkImageLayout src_layout, VkImage dst,
                                            VkImageLayout dst_layout, u32 count, const VkImageResolve* regions) {
    if (!t_defer) return g_driver.vkCmdResolveImage(cb, src, src_layout, dst, dst_layout, count, regions);
    QueueImageToImage<Op::ResolveImage>(cb, src, src_layout, dst, dst_layout, count, regions, VK_FILTER_NEAREST);
}
VKAPI_ATTR void VKAPI_CALL SCmdCopyBufferToImage(VkCommandBuffer cb, VkBuffer buffer, VkImage image, VkImageLayout layout,
                                                 u32 count, const VkBufferImageCopy* regions) {
    if (!t_defer) return g_driver.vkCmdCopyBufferToImage(cb, buffer, image, layout, count, regions);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::CopyBufferToImage, SizeOf<BufferToImageRec>() + SizeOf<VkBufferImageCopy>(count))};
    w.Put(BufferToImageRec{cb, buffer, image, layout, count});
    w.Array(regions, count);
    q.Publish(Op::CopyBufferToImage);
}
VKAPI_ATTR void VKAPI_CALL SCmdCopyImageToBuffer(VkCommandBuffer cb, VkImage image, VkImageLayout layout, VkBuffer buffer,
                                                 u32 count, const VkBufferImageCopy* regions) {
    if (!t_defer) return g_driver.vkCmdCopyImageToBuffer(cb, image, layout, buffer, count, regions);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::CopyImageToBuffer, SizeOf<BufferToImageRec>() + SizeOf<VkBufferImageCopy>(count))};
    w.Put(BufferToImageRec{cb, buffer, image, layout, count});
    w.Array(regions, count);
    q.Publish(Op::CopyImageToBuffer);
}
VKAPI_ATTR void VKAPI_CALL SCmdClearColorImage(VkCommandBuffer cb, VkImage image, VkImageLayout layout,
                                               const VkClearColorValue* color, u32 count,
                                               const VkImageSubresourceRange* ranges) {
    if (!t_defer) return g_driver.vkCmdClearColorImage(cb, image, layout, color, count, ranges);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::ClearColorImage, SizeOf<ClearColorRec>() + SizeOf<VkImageSubresourceRange>(count))};
    w.Put(ClearColorRec{cb, image, layout, *color, count});
    w.Array(ranges, count);
    q.Publish(Op::ClearColorImage);
}
VKAPI_ATTR void VKAPI_CALL SCmdClearDepthStencilImage(VkCommandBuffer cb, VkImage image, VkImageLayout layout,
                                                      const VkClearDepthStencilValue* value, u32 count,
                                                      const VkImageSubresourceRange* ranges) {
    if (!t_defer) return g_driver.vkCmdClearDepthStencilImage(cb, image, layout, value, count, ranges);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::ClearDepthStencilImage, SizeOf<ClearDepthRec>() + SizeOf<VkImageSubresourceRange>(count))};
    w.Put(ClearDepthRec{cb, image, layout, *value, count});
    w.Array(ranges, count);
    q.Publish(Op::ClearDepthStencilImage);
}
VKAPI_ATTR void VKAPI_CALL SCmdClearAttachments(VkCommandBuffer cb, u32 attachment_count,
                                                const VkClearAttachment* attachments, u32 rect_count,
                                                const VkClearRect* rects) {
    if (!t_defer) return g_driver.vkCmdClearAttachments(cb, attachment_count, attachments, rect_count, rects);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::ClearAttachments, SizeOf<ClearAttachmentsRec>() + SizeOf<VkClearAttachment>(attachment_count) +
                                                 SizeOf<VkClearRect>(rect_count))};
    w.Put(ClearAttachmentsRec{cb, attachment_count, rect_count});
    w.Array(attachments, attachment_count);
    w.Array(rects, rect_count);
    q.Publish(Op::ClearAttachments);
}
VKAPI_ATTR void VKAPI_CALL SCmdResetQueryPool(VkCommandBuffer cb, VkQueryPool pool, u32 first, u32 count) {
    if (!t_defer) return g_driver.vkCmdResetQueryPool(cb, pool, first, count);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::ResetQueryPool, SizeOf<QueryRangeRec>())};
    w.Put(QueryRangeRec{cb, pool, first, count});
    q.Publish(Op::ResetQueryPool);
}
VKAPI_ATTR void VKAPI_CALL SCmdWriteTimestamp(VkCommandBuffer cb, VkPipelineStageFlagBits stage, VkQueryPool pool,
                                              u32 query) {
    if (!t_defer) return g_driver.vkCmdWriteTimestamp(cb, stage, pool, query);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::WriteTimestamp, SizeOf<TimestampRec>())};
    w.Put(TimestampRec{cb, stage, pool, query});
    q.Publish(Op::WriteTimestamp);
}
VKAPI_ATTR void VKAPI_CALL SCmdBeginQuery(VkCommandBuffer cb, VkQueryPool pool, u32 query, VkQueryControlFlags flags) {
    if (!t_defer) return g_driver.vkCmdBeginQuery(cb, pool, query, flags);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::BeginQuery, SizeOf<QueryRec>())};
    w.Put(QueryRec{cb, pool, query, flags});
    q.Publish(Op::BeginQuery);
}
VKAPI_ATTR void VKAPI_CALL SCmdEndQuery(VkCommandBuffer cb, VkQueryPool pool, u32 query) {
    if (!t_defer) return g_driver.vkCmdEndQuery(cb, pool, query);
    Deferral& q = TheDeferral();
    Writer w{q.Reserve(Op::EndQuery, SizeOf<QueryRec>())};
    w.Put(QueryRec{cb, pool, query, 0});
    q.Publish(Op::EndQuery);
}

// A submission the recording thread can make: one batch with no fence, whose only extension is the timeline's values.
bool Queueable(u32 count, const VkSubmitInfo* submits, VkFence fence) {
    if (count != 1 || fence != VK_NULL_HANDLE) return false;
    const auto* next = static_cast<const VkBaseInStructure*>(submits[0].pNext);
    return next == nullptr || (next->sType == VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO && next->pNext == nullptr);
}
VKAPI_ATTR VkResult VKAPI_CALL SQueueSubmit(VkQueue queue, u32 count, const VkSubmitInfo* submits, VkFence fence) {
    Deferral& q = TheDeferral();
    if (t_defer && Queueable(count, submits, fence)) {
        const VkSubmitInfo& s = submits[0];
        const auto* timeline = static_cast<const VkTimelineSemaphoreSubmitInfo*>(s.pNext);
        const u32 wait_values = timeline != nullptr && timeline->pWaitSemaphoreValues != nullptr ? timeline->waitSemaphoreValueCount : 0;
        const u32 signal_values =
            timeline != nullptr && timeline->pSignalSemaphoreValues != nullptr ? timeline->signalSemaphoreValueCount : 0;
        Writer w{q.Reserve(Op::Submit, SizeOf<SubmitRec>() + SizeOf<VkSemaphore>(s.waitSemaphoreCount) +
                                           SizeOf<VkPipelineStageFlags>(s.waitSemaphoreCount) +
                                           SizeOf<VkCommandBuffer>(s.commandBufferCount) +
                                           SizeOf<VkSemaphore>(s.signalSemaphoreCount) + SizeOf<u64>(wait_values) +
                                           SizeOf<u64>(signal_values))};
        w.Put(SubmitRec{queue, s.waitSemaphoreCount, s.commandBufferCount, s.signalSemaphoreCount, wait_values,
                        signal_values, timeline != nullptr});
        w.Array(s.pWaitSemaphores, s.waitSemaphoreCount);
        w.Array(s.pWaitDstStageMask, s.waitSemaphoreCount);
        w.Array(s.pCommandBuffers, s.commandBufferCount);
        w.Array(s.pSignalSemaphores, s.signalSemaphoreCount);
        if (timeline != nullptr) {
            w.Array(timeline->pWaitSemaphoreValues, wait_values);
            w.Array(timeline->pSignalSemaphoreValues, signal_values);
        }
        q.Publish(Op::Submit);
        return VK_SUCCESS;
    }
    if (t_defer) {
        Direct();
    } else {
        DrainIfPending();  // (the values signalled rise in the order they were given out)
    }
    std::lock_guard lock(q.queue_mutex);
    return g_driver.vkQueueSubmit(queue, count, submits, fence);
}
VKAPI_ATTR VkResult VKAPI_CALL SQueuePresentKHR(VkQueue queue, const VkPresentInfoKHR* info) {
    Deferral& q = TheDeferral();
    DrainIfPending();
    std::lock_guard lock(q.queue_mutex);
    return g_driver.vkQueuePresentKHR(queue, info);
}
VKAPI_ATTR VkResult VKAPI_CALL SQueueWaitIdle(VkQueue queue) {
    Deferral& q = TheDeferral();
    DrainIfPending();
    std::lock_guard lock(q.queue_mutex);
    return g_driver.vkQueueWaitIdle(queue);
}
VKAPI_ATTR VkResult VKAPI_CALL SDeviceWaitIdle(VkDevice device) {
    Deferral& q = TheDeferral();
    DrainIfPending();
    std::lock_guard lock(q.queue_mutex);
    return g_driver.vkDeviceWaitIdle(device);
}
VKAPI_ATTR VkResult VKAPI_CALL SWaitForFences(VkDevice device, u32 count, const VkFence* fences, VkBool32 all, u64 timeout) {
    DrainIfPending();
    return g_driver.vkWaitForFences(device, count, fences, all, timeout);
}
VKAPI_ATTR VkResult VKAPI_CALL SResetFences(VkDevice device, u32 count, const VkFence* fences) {
    DrainIfPending();
    return g_driver.vkResetFences(device, count, fences);
}
VKAPI_ATTR VkResult VKAPI_CALL SGetFenceStatus(VkDevice device, VkFence fence) {
    DrainIfPending();
    return g_driver.vkGetFenceStatus(device, fence);
}
VKAPI_ATTR VkResult VKAPI_CALL SGetQueryPoolResults(VkDevice device, VkQueryPool pool, u32 first, u32 count, size_t size,
                                                    void* data, VkDeviceSize stride, VkQueryResultFlags flags) {
    DrainIfPending();
    return g_driver.vkGetQueryPoolResults(device, pool, first, count, size, data, stride, flags);
}
VKAPI_ATTR VkResult VKAPI_CALL SAllocateCommandBuffers(VkDevice device, const VkCommandBufferAllocateInfo* info,
                                                       VkCommandBuffer* buffers) {
    DrainIfPending();
    return g_driver.vkAllocateCommandBuffers(device, info, buffers);
}
VKAPI_ATTR void VKAPI_CALL SFreeCommandBuffers(VkDevice device, VkCommandPool pool, u32 count, const VkCommandBuffer* buffers) {
    DrainIfPending();
    g_driver.vkFreeCommandBuffers(device, pool, count, buffers);
}
VKAPI_ATTR VkResult VKAPI_CALL SResetCommandPool(VkDevice device, VkCommandPool pool, VkCommandPoolResetFlags flags) {
    DrainIfPending();
    return g_driver.vkResetCommandPool(device, pool, flags);
}
VKAPI_ATTR void VKAPI_CALL SDestroyCommandPool(VkDevice device, VkCommandPool pool, const VkAllocationCallbacks* allocator) {
    DrainIfPending();
    g_driver.vkDestroyCommandPool(device, pool, allocator);
}

// volk's pointer for each function, and its stub.
void InstallStubs() {
    // (volk's pointers are process-wide and an instance made again loads them again: the driver's are taken each time they
    // are not ours)
#define MH4N_SWAP(name, stub)                                                                                          \
    if (name != stub) {                                                                                                \
        g_driver.name = name;                                                                                          \
        name = stub;                                                                                                   \
    }
    MH4N_SWAP(vkCmdPipelineBarrier, SCmdPipelineBarrier)
    MH4N_SWAP(vkCmdCopyImage, SCmdCopyImage)
    MH4N_SWAP(vkCmdResetQueryPool, SCmdResetQueryPool)
    MH4N_SWAP(vkCmdCopyBuffer, SCmdCopyBuffer)
    MH4N_SWAP(vkCmdWriteTimestamp, SCmdWriteTimestamp)
    MH4N_SWAP(vkCmdPushConstants, SCmdPushConstants)
    MH4N_SWAP(vkCmdClearAttachments, SCmdClearAttachments)
    MH4N_SWAP(vkCmdBindVertexBuffers, SCmdBindVertexBuffers)
    MH4N_SWAP(vkCmdBindPipeline, SCmdBindPipeline)
    MH4N_SWAP(vkCmdSetViewport, SCmdSetViewport)
    MH4N_SWAP(vkCmdSetScissor, SCmdSetScissor)
    MH4N_SWAP(vkCmdEndRenderPass, SCmdEndRenderPass)
    MH4N_SWAP(vkCmdCopyImageToBuffer, SCmdCopyImageToBuffer)
    MH4N_SWAP(vkCmdCopyBufferToImage, SCmdCopyBufferToImage)
    MH4N_SWAP(vkCmdBindIndexBuffer, SCmdBindIndexBuffer)
    MH4N_SWAP(vkCmdBindDescriptorSets, SCmdBindDescriptorSets)
    MH4N_SWAP(vkCmdSetStencilWriteMask, SCmdSetStencilWriteMask)
    MH4N_SWAP(vkCmdSetStencilReference, SCmdSetStencilReference)
    MH4N_SWAP(vkCmdSetStencilCompareMask, SCmdSetStencilCompareMask)
    MH4N_SWAP(vkCmdSetDepthBias, SCmdSetDepthBias)
    MH4N_SWAP(vkCmdSetBlendConstants, SCmdSetBlendConstants)
    MH4N_SWAP(vkCmdResolveImage, SCmdResolveImage)
    MH4N_SWAP(vkCmdEndQuery, SCmdEndQuery)
    MH4N_SWAP(vkCmdDrawIndexed, SCmdDrawIndexed)
    MH4N_SWAP(vkCmdDraw, SCmdDraw)
    MH4N_SWAP(vkCmdDispatch, SCmdDispatch)
    MH4N_SWAP(vkCmdClearDepthStencilImage, SCmdClearDepthStencilImage)
    MH4N_SWAP(vkCmdClearColorImage, SCmdClearColorImage)
    MH4N_SWAP(vkCmdBlitImage, SCmdBlitImage)
    MH4N_SWAP(vkCmdBeginRenderPass, SCmdBeginRenderPass)
    MH4N_SWAP(vkCmdBeginQuery, SCmdBeginQuery)
    MH4N_SWAP(vkBeginCommandBuffer, SBeginCommandBuffer)
    MH4N_SWAP(vkEndCommandBuffer, SEndCommandBuffer)
    MH4N_SWAP(vkResetCommandBuffer, SResetCommandBuffer)
    MH4N_SWAP(vkQueueSubmit, SQueueSubmit)
    MH4N_SWAP(vkQueuePresentKHR, SQueuePresentKHR)
    MH4N_SWAP(vkQueueWaitIdle, SQueueWaitIdle)
    MH4N_SWAP(vkDeviceWaitIdle, SDeviceWaitIdle)
    MH4N_SWAP(vkWaitForFences, SWaitForFences)
    MH4N_SWAP(vkResetFences, SResetFences)
    MH4N_SWAP(vkGetFenceStatus, SGetFenceStatus)
    MH4N_SWAP(vkGetQueryPoolResults, SGetQueryPoolResults)
    MH4N_SWAP(vkAllocateCommandBuffers, SAllocateCommandBuffers)
    MH4N_SWAP(vkFreeCommandBuffers, SFreeCommandBuffers)
    MH4N_SWAP(vkResetCommandPool, SResetCommandPool)
    MH4N_SWAP(vkDestroyCommandPool, SDestroyCommandPool)
#undef MH4N_SWAP
}

} // namespace

namespace core {

// CreateBackend (device.cpp), on the thread that made the device: the stubs go in when the device has it on.
// The CPUs faster than the slowest kind (their cpuinfo_max_freq above the lowest; all of them when every core is alike),
// 0 when the system does not say.
u32 FastCores() {
#if defined(__linux__)
    std::vector<long> max_khz;
    for (u32 cpu = 0; cpu < 32; ++cpu) {
        const std::string path = "/sys/devices/system/cpu/cpu" + std::to_string(cpu) + "/cpufreq/cpuinfo_max_freq";
        FILE* f = std::fopen(path.c_str(), "r");
        if (f == nullptr) break;
        long khz = 0;
        if (std::fscanf(f, "%ld", &khz) != 1) khz = 0;
        std::fclose(f);
        max_khz.push_back(khz);
    }
    if (max_khz.empty()) return 0;
    const long lowest = *std::min_element(max_khz.begin(), max_khz.end());
    const u32 fast = static_cast<u32>(std::count_if(max_khz.begin(), max_khz.end(), [&](long khz) { return khz > lowest; }));
    return fast != 0 ? fast : static_cast<u32>(max_khz.size());
#else
    return 0;
#endif
}

// By default on an ARM GPU (with timeline semaphores) whose CPU has at most two cores faster than its slowest kind:
// measured on the Moto g06 (two big cores beside six small ones; Mali-G52) a quest 29.2 -> 34.6 FPS, and on the
// Anbernic (four faster cores beside four small ones; Mali-G57), at its 60 FPS cap in Bherna either way, 59.2-59.7 ->
// 58.1-58.8 with it.
bool DeferRecordingFor(const Capabilities& c) {
    constexpr u32 kVendorArm = 0x13B5;
    const char* env = std::getenv("MH4N_DEFER_RECORDING");
    const u32 fast = FastCores();
    const bool on = env != nullptr && (*env == '0' || *env == '1')
                        ? *env == '1'
                        : c.vendor_id == kVendorArm && c.timeline && fast != 0 && fast <= 2;
    if (!on && c.vendor_id == kVendorArm && env == nullptr) {
        MH4N_LOG(Info, kLog, "rhi: the renderer records its own Vulkan commands ({} cores faster than the slowest kind; "
                             "MH4N_DEFER_RECORDING=1: on a second thread)", fast);
    }
    if (!on) {
        return false;
    }
    if (!c.timeline) {
        MH4N_LOG(Info, kLog, "rhi: recording on a second thread wanted, but the device has no timeline semaphores: off");
        return false;
    }
    TheDeferral();  // (its thread made now, before any thread defers)
    InstallStubs();
    g_installed.store(true, std::memory_order_release);
    MH4N_LOG(Info, kLog, "rhi: the renderer's Vulkan commands are recorded on a second thread{}",
             env != nullptr ? " (MH4N_DEFER_RECORDING)" : "");
    return true;
}

// ~Backend::Impl: everything queued made, and no thread defers any more (a backend made later may defer on its own).
void EndDeferredRecording() {
    if (!g_installed.load(std::memory_order_acquire)) {
        return;
    }
    Deferral& q = TheDeferral();
    q.Drain();
    q.producer.store(std::thread::id{});
    t_defer = false;  // (the thread that destroys the backend: the renderer's own, as a rule)
}

} // namespace core

bool Backend::DeferRecordingOnThisThread() {
    if (!impl_->defer_recording || !g_installed.load(std::memory_order_acquire)) {
        return false;
    }
    Deferral& q = TheDeferral();
    std::thread::id none{};
    const std::thread::id self = std::this_thread::get_id();
    if (!q.producer.compare_exchange_strong(none, self) && none != self) {
        MH4N_LOG(Warning, kLog, "rhi: another thread already records on the second thread: this one records itself");
        return false;
    }
    t_defer = true;
    return true;
}

Backend::DeferredRecording Backend::DeferredRecordingCounts() const {
    DeferredRecording out;
    if (!g_installed.load(std::memory_order_acquire)) {
        return out;
    }
    const Deferral& q = TheDeferral();
    out.commands = q.commands_.load(std::memory_order_relaxed);
    out.drains = q.drains_.load(std::memory_order_relaxed);
    out.drain_wait_ns = q.drain_ns_.load(std::memory_order_relaxed);
    out.worker_ns = q.worker_ns_.load(std::memory_order_relaxed);
    out.direct = q.direct_.load(std::memory_order_relaxed);
    out.full_waits = q.full_waits_.load(std::memory_order_relaxed);
    out.producer_drains = q.producer_drains_.load(std::memory_order_relaxed);
    out.producer_drain_ns = q.producer_drain_ns_.load(std::memory_order_relaxed);
    return out;
}

} // namespace mh4n::gpu::rhi
