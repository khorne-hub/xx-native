// The few names of Azahar's core that its CRO helper (cro_helper.h/.cpp, copied from Azahar at
// 5f3306d13cab40bbd5cf38f2cf3ae8b6e6eedca6, GPL-2.0-or-later) uses, made on the native runtime: guest memory reads and
// writes through GuestMemory, Azahar's Result with its fields, ResultVal and CASCADE_RESULT, BitField, the little-endian
// aliases and the log macros. So the helper's logic stays Azahar's, line for line.
#pragma once

#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

#include "mh4n/assert.h"
#include "mh4n/log.h"
#include "mh4n/memory.h"
#include "mh4n/types.h"

#define AZ_CONCAT2(a, b) a##b
#define AZ_CONCAT(a, b) AZ_CONCAT2(a, b)

using u8 = mh4n::u8;
using u16 = mh4n::u16;
using u32 = mh4n::u32;
using u64 = mh4n::u64;
using s32 = mh4n::s32;
using VAddr = mh4n::u32;
using u16_le = mh4n::u16;
using u32_le = mh4n::u32;
template <class T> using enum_le = T;

// ---- BitField (Azahar's common/bit_field.h, the part the helper uses) ----
template <std::size_t Position, std::size_t Bits, class T> struct BitField {
    using Raw = std::conditional_t<(sizeof(T) <= 2), u16, u32>;
    Raw storage;
    static constexpr Raw Mask() { return static_cast<Raw>((((u64{1} << Bits) - 1) << Position)); }
    constexpr T Value() const { return static_cast<T>((storage & Mask()) >> Position); }
    constexpr operator T() const { return Value(); }
    BitField& operator=(T value) {
        storage = static_cast<Raw>((storage & ~Mask()) | ((static_cast<Raw>(value) << Position) & Mask()));
        return *this;
    }
};

// Azahar's common_funcs.h INSERT_PADDING_BYTES
#define INSERT_PADDING_BYTES(num_bytes) u8 AZ_CONCAT(pad, __LINE__)[num_bytes]

// ---- Result (Azahar's core/hle/result.h: the same bits as mh4n::MakeResult) ----
enum class ErrorDescription : u32 {
    Success = 0,
    MisalignedAddress = 1009,
    MisalignedSize = 1010,
    NotInitialized = 1016,
    AlreadyInitialized = 1017,
};
enum class ErrorModule : u32 { RO = 75 };
enum class ErrorSummary : u32 { InvalidState = 5, InvalidArgument = 7, WrongArgument = 8, Internal = 11 };
enum class ErrorLevel : u32 { Permanent = 27, Usage = 28 };

struct Result {
    u32 raw = 0;
    constexpr Result() = default;
    constexpr explicit Result(u32 r) : raw(r) {}
    constexpr Result(ErrorDescription d, ErrorModule m, ErrorSummary s, ErrorLevel l)
        : raw(mh4n::MakeResult(static_cast<u32>(d), static_cast<u32>(m), static_cast<u32>(s), static_cast<u32>(l))) {}
    constexpr bool IsError() const { return mh4n::IsError(raw); }
    constexpr bool IsSuccess() const { return !IsError(); }
    constexpr bool operator==(const Result&) const = default;
};
inline constexpr Result ResultSuccess{};

template <class T> class ResultVal {
public:
    ResultVal(T value) : value_(std::move(value)) {}
    ResultVal(Result code) : code_(code) {}
    bool Succeeded() const { return code_.IsSuccess(); }
    bool Failed() const { return code_.IsError(); }
    Result Code() const { return code_; }
    T& operator*() { return *value_; }
    const T& operator*() const { return *value_; }

private:
    std::optional<T> value_;
    Result code_ = ResultSuccess;
};

#define CASCADE_RESULT(target, source)                                                                                 \
    auto AZ_CONCAT(check_result_L, __LINE__) = source;                                                                 \
    if (AZ_CONCAT(check_result_L, __LINE__).Failed())                                                                  \
        return AZ_CONCAT(check_result_L, __LINE__).Code();                                                             \
    target = std::move(*AZ_CONCAT(check_result_L, __LINE__))

// ---- logging and asserts ----
#define LOG_ERROR(category, ...) MH4N_LOG(Error, "LDR", __VA_ARGS__)
#define LOG_WARNING(category, ...) MH4N_LOG(Warning, "LDR", __VA_ARGS__)
#define LOG_INFO(category, ...) MH4N_LOG(Info, "LDR", __VA_ARGS__)
#define LOG_DEBUG(category, ...) MH4N_LOG(Debug, "LDR", __VA_ARGS__)
#define LOG_TRACE(category, ...) MH4N_LOG(Trace, "LDR", __VA_ARGS__)
#define ASSERT(cond) MH4N_ASSERT(cond)
#define UNREACHABLE() MH4N_ASSERT(false, "unreachable")
#define UNIMPLEMENTED() MH4N_LOG(Error, "LDR", "a relocation type the CRO helper doesn't implement")

namespace Common {
template <class T> constexpr T AlignUp(T value, std::size_t size) {
    return static_cast<T>(value + (size - value % size) % size);
}
template <class T> constexpr T AlignDown(T value, std::size_t size) {
    return static_cast<T>(value - value % size);
}
}  // namespace Common

// ---- the process, the memory and the system ----
namespace Kernel {
class Process {};
}  // namespace Kernel

namespace Memory {
inline constexpr u32 CITRA_PAGE_SIZE = 0x1000;
inline constexpr u32 CITRA_PAGE_MASK = CITRA_PAGE_SIZE - 1;
inline constexpr u32 PROCESS_IMAGE_VADDR = 0x00100000;
inline constexpr u32 PROCESS_IMAGE_VADDR_END = 0x04000000;

// Guest memory as Azahar's MemorySystem: a read of unmapped memory gives 0, a write there is dropped (and logged).
class MemorySystem {
public:
    explicit MemorySystem(mh4n::GuestMemory& memory) : memory_(memory) {}
    u32 Read32(VAddr addr) const { return memory_.Read<u32>(addr).value_or(0); }
    u8 Read8(VAddr addr) const { return memory_.Read<u8>(addr).value_or(0); }
    void Write32(VAddr addr, u32 value) {
        if (!memory_.Write<u32>(addr, value)) {
            MH4N_LOG(Error, "LDR", "write of 0x{:08x} to unmapped 0x{:08x}", value, addr);
        }
    }
    void ReadBlock(const Kernel::Process&, VAddr addr, void* dst, std::size_t size) const {
        if (!memory_.ReadBlock(dst, addr, static_cast<u32>(size))) {
            std::memset(dst, 0, size);
        }
    }
    void WriteBlock(const Kernel::Process&, VAddr addr, const void* src, std::size_t size) {
        if (!memory_.WriteBlock(addr, src, static_cast<u32>(size))) {
            MH4N_LOG(Error, "LDR", "write of {} bytes to unmapped 0x{:08x}", size, addr);
        }
    }
    std::string ReadCString(VAddr addr, u32 max_length) const {
        return memory_.ReadString(addr, max_length).value_or(std::string());
    }

private:
    mh4n::GuestMemory& memory_;
};
}  // namespace Memory

namespace Core {
class System {
public:
    explicit System(mh4n::GuestMemory& memory) : memory_(memory) {}
    Memory::MemorySystem& Memory() { return memory_; }
    const Memory::MemorySystem& Memory() const { return memory_; }
    void InvalidateCacheRange(VAddr, u32) {}  // (no JIT: the recompiled code reads memory as it is)

private:
    Memory::MemorySystem memory_;
};
}  // namespace Core

// ---- SCOPE_EXIT (Azahar's common/scope_exit.h) ----
template <class F> struct AzScopeExit {
    F f;
    ~AzScopeExit() { f(); }
};
template <class F> AzScopeExit(F) -> AzScopeExit<F>;
#define SCOPE_EXIT(body) AzScopeExit AZ_CONCAT(scope_exit_L, __LINE__){[&]() body}
