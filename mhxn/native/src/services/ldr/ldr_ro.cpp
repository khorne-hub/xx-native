// Derived from Azahar src/core/hle/service/ldr_ro/ldr_ro.cpp at 5f3306d13cab40bbd5cf38f2cf3ae8b6e6eedca6
// (GPL-2.0-or-later): the commands of ldr:ro, their checks, results and order of operations. The CRO helper itself is
// Azahar's, copied (cro_helper.cpp).
// Copyright 2014 Citra Emulator Project
//
// ldr:ro, the loader of the game's .cro modules (MHXX and MH Generations load 110 and 97 of them: monsters, weapons,
// the village, the title...). Two things differ from Azahar's, because the native runtime's guest memory is flat (one
// host page per guest page: no alias of the same memory at two addresses, which the console's mapping is):
//
// 1. Copies instead of aliases. The console maps the game's buffer (cro_buffer_ptr) at cro_address, and the buffer is
//    out of the game's reach until the module is unloaded. Here the buffer is copied to the module's place, the helper
//    works there, and the result is copied to cro_address (the game reads the module's header there) after every
//    command; UnloadCRO copies it back into the buffer. The game only reads a loaded module (it is mapped read-only).
// 2. A fixed address per module (its slot), when the code library has that module recompiled (tools/cro.py, the
//    library's rc_cro_modules: the same name and the same file CRC-32). The helper rebases the module at its slot,
//    so its code runs where it was recompiled for, whatever cro_address the game picked; the game sees the slot's
//    addresses in the header and in its import slots. A module the library doesn't have (a mod's) is rebased at
//    cro_address as on the console and interpreted.
#include <cstring>
#include <map>
#include <memory>
#include <vector>

#include "cro_helper.h"
#include "mh4n/cpu.h"
#include "mh4n/crc32.h"
#include "mh4n/ipc.h"
#include "mh4n/registry.h"
#include "mh4n/service.h"

namespace mh4n {

namespace {

using ::Service::LDR::CROHelper;
using ::Service::LDR::CRO_HEADER_SIZE;

constexpr ::Result ERROR_ALREADY_INITIALIZED =  // 0xD9612FF9
    ::Result(ErrorDescription::AlreadyInitialized, ErrorModule::RO, ErrorSummary::Internal, ErrorLevel::Permanent);
constexpr ::Result ERROR_NOT_INITIALIZED =  // 0xD9612FF8
    ::Result(ErrorDescription::NotInitialized, ErrorModule::RO, ErrorSummary::Internal, ErrorLevel::Permanent);
constexpr ::Result ERROR_BUFFER_TOO_SMALL =  // 0xE0E12C1F
    ::Result(static_cast<ErrorDescription>(31), ErrorModule::RO, ErrorSummary::InvalidArgument, ErrorLevel::Usage);
constexpr ::Result ERROR_MISALIGNED_ADDRESS =  // 0xD9012FF1
    ::Result(ErrorDescription::MisalignedAddress, ErrorModule::RO, ErrorSummary::WrongArgument, ErrorLevel::Permanent);
constexpr ::Result ERROR_MISALIGNED_SIZE =  // 0xD9012FF2
    ::Result(ErrorDescription::MisalignedSize, ErrorModule::RO, ErrorSummary::WrongArgument, ErrorLevel::Permanent);
constexpr ::Result ERROR_ILLEGAL_ADDRESS =  // 0xE1612C0F
    ::Result(static_cast<ErrorDescription>(15), ErrorModule::RO, ErrorSummary::Internal, ErrorLevel::Usage);
constexpr ::Result ERROR_INVALID_MEMORY_STATE =  // 0xD8A12C08
    ::Result(static_cast<ErrorDescription>(8), ErrorModule::RO, ErrorSummary::InvalidState, ErrorLevel::Permanent);
constexpr ::Result ERROR_NOT_LOADED =  // 0xD8A12C0D
    ::Result(static_cast<ErrorDescription>(13), ErrorModule::RO, ErrorSummary::InvalidState, ErrorLevel::Permanent);
static_assert(ERROR_ALREADY_INITIALIZED.raw == 0xD9612FF9 && ERROR_BUFFER_TOO_SMALL.raw == 0xE0E12C1F &&
              ERROR_MISALIGNED_ADDRESS.raw == 0xD9012FF1 && ERROR_INVALID_MEMORY_STATE.raw == 0xD8A12C08);

// A module (or the static module) the game has loaded: where the game wanted it, where it is (its slot or the same
// place), its buffer and its size (the size kept after Fix).
struct Loaded {
    u32 buffer = 0;
    u32 game_address = 0;   // cro_address (crs_address)
    u32 address = 0;        // where the helper works: the slot, or game_address
    u32 size = 0;           // mapped at both places
    u32 kept = 0;           // after Fix: what stays mapped at game_address
};

struct State {
    u32 loaded_crs = 0;                       // the static module's address (its game address: never moved)
    std::map<u32, Loaded> modules;            // by game address (the static module's too)
};

class LdrRo final : public Service {
public:
    explicit LdrRo(ServiceContext& context)
        : Service(context, "ldr:ro"), s_(*context.State<State>("ldr:ro")), system_(context.Memory()) {
        Register(0x0001, "Initialize", &LdrRo::Initialize);
        Register(0x0002, "LoadCRR", &LdrRo::LoadCRR);
        Register(0x0003, "UnloadCRR", &LdrRo::UnloadCRR);
        Register(0x0004, "LoadCRO", &LdrRo::LoadCROOld);
        Register(0x0005, "UnloadCRO", &LdrRo::UnloadCRO);
        Register(0x0006, "LinkCRO", &LdrRo::LinkCRO);
        Register(0x0007, "UnlinkCRO", &LdrRo::UnlinkCRO);
        Register(0x0008, "Shutdown", &LdrRo::Shutdown);
        Register(0x0009, "LoadCRO_New", &LdrRo::LoadCRONew);
    }

private:
    GuestMemory& Mem() { return Context().Memory(); }

    // The buffer is the game's own memory, readable and writable (Azahar's VerifyBufferState: Private and RW).
    bool VerifyBufferState(u32 buffer, u32 size) {
        u32 at = buffer;
        while (at < buffer + size) {
            const std::optional<MemoryInfo> info = Mem().Query(at);
            if (!info || info->state != MemState::Private || info->perm != MemPerm::ReadWrite) {
                return false;
            }
            at = info->base + info->size;
        }
        return true;
    }

    // Copies [from, from + size) to `to`, a range made for it (Azahar's Process::Map of the buffer there).
    ::Result MapCopy(u32 to, u32 from, u32 size, MemState state) {
        const Result r = Mem().Map(to, size, MemPerm::ReadWrite, state);
        if (IsError(r)) {
            return ::Result(r);
        }
        std::vector<u8> bytes(size);
        Mem().ReadBlock(bytes.data(), from, size);
        Mem().WriteBlock(to, bytes.data(), size);
        return ResultSuccess;
    }

    // The game's view of each loaded module, after a command: on the console the buffer and cro_address are the same
    // memory as the module, so the helper's place is copied to both. The game's SDK turns the header's offsets
    // (rebased to the module's address) into buffer addresses as `buffer + (field - cro_address)` (it copies the
    // relocated .data out of the buffer that way), so in the game's copies those fields count from cro_address; the
    // segment table and every relocated word keep the slot's addresses, where the code runs.
    void SyncGameCopies() {
        for (const auto& [game_address, m] : s_.modules) {
            if (m.kept == 0) {
                continue;
            }
            std::vector<u8> bytes(m.kept);
            Mem().ReadBlock(bytes.data(), m.address, m.kept);
            if (m.address != m.game_address && bytes.size() >= CRO_HEADER_SIZE) {
                auto field = [&](u32 offset) -> u32& { return *reinterpret_cast<u32*>(&bytes[offset]); };
                auto to_game = [&](u32 offset) {
                    u32& v = field(offset);
                    if (v >= m.address && v < m.address + m.size) {
                        v = v - m.address + m.game_address;
                    }
                };
                to_game(0x84);                                    // NameOffset
                for (u32 offset = 0xB0; offset < 0x138; offset += 8) {
                    to_game(offset);                              // CodeOffset ... StaticRelocationTableOffset
                }
                Mem().WriteBlock(m.game_address, bytes.data(), m.kept);
            }
            if (m.buffer != 0 && m.buffer != m.game_address) {
                Mem().WriteBlock(m.buffer, bytes.data(), m.kept);
            }
        }
    }

    Loaded* Find(u32 game_address) {
        auto it = s_.modules.find(game_address);
        return it == s_.modules.end() ? nullptr : &it->second;
    }

    void Initialize(Request& request) {
        const u32 crs_buffer_ptr = request.Pop<u32>();
        const u32 crs_size = request.Pop<u32>();
        const u32 crs_address = request.Pop<u32>();
        request.PopGenericObject();  // (the process)
        MH4N_LOG(Debug, "LDR", "Initialize crs_buffer_ptr=0x{:08X} crs_address=0x{:08X} crs_size=0x{:X}", crs_buffer_ptr,
                 crs_address, crs_size);
        Reply& rb = request.MakeReply(1, 0);
        ::Result result = ResultSuccess;
        if (s_.loaded_crs != 0) {
            result = ERROR_ALREADY_INITIALIZED;
        } else if (crs_size < CRO_HEADER_SIZE) {
            result = ERROR_BUFFER_TOO_SMALL;
        } else if ((crs_buffer_ptr | crs_address) & ::Memory::CITRA_PAGE_MASK) {
            result = ERROR_MISALIGNED_ADDRESS;
        } else if (crs_size & ::Memory::CITRA_PAGE_MASK) {
            result = ERROR_MISALIGNED_SIZE;
        } else if (!VerifyBufferState(crs_buffer_ptr, crs_size)) {
            result = ERROR_INVALID_MEMORY_STATE;
        } else if (crs_address < ::Memory::PROCESS_IMAGE_VADDR || crs_address + crs_size > ::Memory::PROCESS_IMAGE_VADDR_END) {
            result = ERROR_ILLEGAL_ADDRESS;
        } else {
            result = MapCopy(crs_address, crs_buffer_ptr, crs_size, MemState::AliasCode);
            if (result.IsSuccess()) {
                CROHelper crs(crs_address, process_, system_);
                crs.InitCRS();
                result = crs.Rebase(0, crs_size, 0, 0, 0, 0, true);
                if (result.IsSuccess()) {
                    s_.loaded_crs = crs_address;
                    s_.modules[crs_address] = Loaded{crs_buffer_ptr, crs_address, crs_address, crs_size, crs_size};
                    SyncGameCopies();
                } else {
                    MH4N_LOG(Error, "LDR", "error rebasing the CRS: 0x{:08X}", result.raw);
                    Mem().Unmap(crs_address, crs_size);
                }
            }
        }
        rb.Push(result.raw);
    }

    void LoadCRR(Request& request) {
        const u32 crr_buffer_ptr = request.Pop<u32>();
        const u32 crr_size = request.Pop<u32>();
        request.PopGenericObject();
        MH4N_LOG(Debug, "LDR", "LoadCRR (stubbed, as Azahar's) 0x{:08X} 0x{:X}", crr_buffer_ptr, crr_size);
        request.MakeReply(1, 0).Push(kResultSuccess);
    }

    void UnloadCRR(Request& request) {
        const u32 crr_buffer_ptr = request.Pop<u32>();
        request.PopGenericObject();
        MH4N_LOG(Debug, "LDR", "UnloadCRR (stubbed, as Azahar's) 0x{:08X}", crr_buffer_ptr);
        request.MakeReply(1, 0).Push(kResultSuccess);
    }

    void LoadCROOld(Request& request) { LoadCRO(request, false); }
    void LoadCRONew(Request& request) { LoadCRO(request, true); }

    void LoadCRO(Request& request, bool link_on_load_bug_fix) {
        const u32 cro_buffer_ptr = request.Pop<u32>();
        const u32 cro_address = request.Pop<u32>();
        const u32 cro_size = request.Pop<u32>();
        const u32 data_segment_address = request.Pop<u32>();
        const u32 zero = request.Pop<u32>();
        const u32 data_segment_size = request.Pop<u32>();
        const u32 bss_segment_address = request.Pop<u32>();
        const u32 bss_segment_size = request.Pop<u32>();
        const bool auto_link = request.Pop<bool>();
        const u32 fix_level = request.Pop<u32>();
        const u32 crr_address = request.Pop<u32>();
        request.PopGenericObject();
        Reply& rb = request.MakeReply(2, 0);
        auto fail = [&](::Result r) {
            rb.Push(r.raw);
            rb.Push<u32>(0);
        };
        if (s_.loaded_crs == 0) {
            return fail(ERROR_NOT_INITIALIZED);
        }
        if (cro_size < CRO_HEADER_SIZE) {
            return fail(ERROR_BUFFER_TOO_SMALL);
        }
        if ((cro_buffer_ptr | cro_address) & ::Memory::CITRA_PAGE_MASK) {
            return fail(ERROR_MISALIGNED_ADDRESS);
        }
        if (cro_size & ::Memory::CITRA_PAGE_MASK) {
            return fail(ERROR_MISALIGNED_SIZE);
        }
        if (!VerifyBufferState(cro_buffer_ptr, cro_size)) {
            return fail(ERROR_INVALID_MEMORY_STATE);
        }
        if (cro_address < ::Memory::PROCESS_IMAGE_VADDR || cro_address + cro_size > ::Memory::PROCESS_IMAGE_VADDR_END) {
            return fail(ERROR_ILLEGAL_ADDRESS);
        }
        if (zero) {
            return fail(::Result(static_cast<ErrorDescription>(29), ErrorModule::RO, ErrorSummary::Internal,
                                 ErrorLevel::Usage));
        }

        // Where the helper works: the module's slot when the library has this module recompiled.
        std::vector<u8> file(cro_size);
        Mem().ReadBlock(file.data(), cro_buffer_ptr, cro_size);
        const u32 name_offset = file.size() >= 0xC8 ? *reinterpret_cast<const u32*>(&file[0xC0]) : 0;
        const u32 name_size = file.size() >= 0xC8 ? *reinterpret_cast<const u32*>(&file[0xC4]) : 0;
        std::string name;
        if (name_offset < file.size() && name_size <= file.size() - name_offset) {
            name.assign(reinterpret_cast<const char*>(&file[name_offset]), name_size);
            name.resize(std::strlen(name.c_str()));
        }
        const u32 file_size = file.size() >= 0x94 ? *reinterpret_cast<const u32*>(&file[0x90]) : 0;
        const u32 crc = file_size && file_size <= cro_size ? Crc32(file.data(), file_size) : 0;
        const CroSlot* slot = FindCroSlot(name, crc);
        const u32 address = slot ? slot->address : cro_address;
        MH4N_LOG(Info, "LDR", "LoadCRO {} (crc {:08x}) buffer 0x{:08X} game address 0x{:08X} size 0x{:X} data 0x{:08X} "
                 "bss 0x{:08X}: {}", name, crc, cro_buffer_ptr, cro_address, cro_size, data_segment_address,
                 bss_segment_address, slot ? fmt::format("recompiled, at its slot 0x{:08X}", address)
                                            : std::string("not recompiled: interpreted at the game's address"));

        ::Result result = MapCopy(address, cro_buffer_ptr, cro_size, MemState::AliasCode);
        if (result.IsError()) {
            MH4N_LOG(Error, "LDR", "can't map {} at 0x{:08X}: 0x{:08X}", name, address, result.raw);
            return fail(result);
        }
        if (address != cro_address) {
            result = MapCopy(cro_address, cro_buffer_ptr, cro_size, MemState::AliasCode);
            if (result.IsError()) {
                Mem().Unmap(address, cro_size);
                return fail(result);
            }
        }
        auto unmap_all = [&]() {
            Mem().Unmap(address, cro_size);
            if (address != cro_address) {
                Mem().Unmap(cro_address, cro_size);
            }
        };

        CROHelper cro(address, process_, system_);
        result = cro.VerifyHash(cro_size, crr_address);
        if (result.IsSuccess()) {
            result = cro.Rebase(s_.loaded_crs, cro_size, data_segment_address, data_segment_size, bss_segment_address,
                                bss_segment_size, false);
            if (result.IsError()) {
                MH4N_LOG(Error, "LDR", "error rebasing {}: 0x{:08X}", name, result.raw);
            }
        }
        if (result.IsSuccess()) {
            result = cro.Link(s_.loaded_crs, link_on_load_bug_fix);
            if (result.IsError()) {
                MH4N_LOG(Error, "LDR", "error linking {}: 0x{:08X}", name, result.raw);
            }
        }
        if (result.IsError()) {
            unmap_all();
            return fail(result);
        }
        cro.Register(s_.loaded_crs, auto_link);
        const u32 fix_size = cro.Fix(fix_level);
        if (fix_size != cro_size) {
            // (the tail goes back to the game: what the helper left there, into its buffer)
            std::vector<u8> tail(cro_size - fix_size);
            Mem().ReadBlock(tail.data(), address + fix_size, cro_size - fix_size);
            Mem().WriteBlock(cro_buffer_ptr + fix_size, tail.data(), cro_size - fix_size);
            Mem().Unmap(cro_address + fix_size, cro_size - fix_size);
        }
        s_.modules[cro_address] = Loaded{cro_buffer_ptr, cro_address, address, cro_size, fix_size};
        SyncGameCopies();
        rb.Push(kResultSuccess);
        rb.Push<u32>(fix_size);
    }

    void UnloadCRO(Request& request) {
        const u32 cro_address = request.Pop<u32>();
        const u32 zero = request.Pop<u32>();
        const u32 cro_buffer_ptr = request.Pop<u32>();
        request.PopGenericObject();
        (void)zero;
        Reply& rb = request.MakeReply(1, 0);
        if (s_.loaded_crs == 0) {
            rb.Push(ERROR_NOT_INITIALIZED.raw);
            return;
        }
        if (cro_address & ::Memory::CITRA_PAGE_MASK) {
            rb.Push(ERROR_MISALIGNED_ADDRESS.raw);
            return;
        }
        Loaded* m = Find(cro_address);
        if (m == nullptr) {
            rb.Push(ERROR_NOT_LOADED.raw);
            return;
        }
        CROHelper cro(m->address, process_, system_);
        if (!cro.IsLoaded()) {
            rb.Push(ERROR_NOT_LOADED.raw);
            return;
        }
        const u32 fixed_size = cro.GetFixedSize();
        cro.Unregister(s_.loaded_crs);
        ::Result result = cro.Unlink(s_.loaded_crs);
        if (result.IsError()) {
            rb.Push(result.raw);
            return;
        }
        if (!cro.IsFixed()) {
            result = cro.ClearRelocations();
            if (result.IsError()) {
                rb.Push(result.raw);
                return;
            }
        }
        cro.Unrebase(false);
        // back into the game's buffer, and the module's places freed
        std::vector<u8> bytes(fixed_size);
        Mem().ReadBlock(bytes.data(), m->address, fixed_size);
        Mem().WriteBlock(cro_buffer_ptr, bytes.data(), fixed_size);
        const u32 address = m->address, size = m->size, kept = m->kept;
        Mem().Unmap(address, size);
        if (address != cro_address) {
            Mem().Unmap(cro_address, kept);
        }
        s_.modules.erase(cro_address);
        MH4N_LOG(Info, "LDR", "UnloadCRO 0x{:08X} (at 0x{:08X})", cro_address, address);
        SyncGameCopies();
        rb.Push(kResultSuccess);
    }

    void LinkCRO(Request& request) { LinkOrUnlink(request, true); }
    void UnlinkCRO(Request& request) { LinkOrUnlink(request, false); }

    void LinkOrUnlink(Request& request, bool link) {
        const u32 cro_address = request.Pop<u32>();
        request.PopGenericObject();
        Reply& rb = request.MakeReply(1, 0);
        if (s_.loaded_crs == 0) {
            rb.Push(ERROR_NOT_INITIALIZED.raw);
            return;
        }
        if (cro_address & ::Memory::CITRA_PAGE_MASK) {
            rb.Push(ERROR_MISALIGNED_ADDRESS.raw);
            return;
        }
        Loaded* m = Find(cro_address);
        CROHelper cro(m ? m->address : cro_address, process_, system_);
        if (m == nullptr || !cro.IsLoaded()) {
            rb.Push(ERROR_NOT_LOADED.raw);
            return;
        }
        const ::Result result = link ? cro.Link(s_.loaded_crs, false) : cro.Unlink(s_.loaded_crs);
        if (result.IsError()) {
            MH4N_LOG(Error, "LDR", "error {} 0x{:08X}: 0x{:08X}", link ? "linking" : "unlinking", cro_address,
                     result.raw);
        }
        SyncGameCopies();
        rb.Push(result.raw);
    }

    void Shutdown(Request& request) {
        const u32 crs_buffer_ptr = request.Pop<u32>();
        request.PopGenericObject();
        Reply& rb = request.MakeReply(1, 0);
        if (s_.loaded_crs == 0) {
            rb.Push(ERROR_NOT_INITIALIZED.raw);
            return;
        }
        CROHelper crs(s_.loaded_crs, process_, system_);
        crs.Unrebase(true);
        const u32 size = crs.GetFileSize();
        std::vector<u8> bytes(size);
        Mem().ReadBlock(bytes.data(), s_.loaded_crs, size);
        Mem().WriteBlock(crs_buffer_ptr, bytes.data(), size);
        Mem().Unmap(s_.loaded_crs, size);
        s_.modules.erase(s_.loaded_crs);
        s_.loaded_crs = 0;
        rb.Push(kResultSuccess);
    }

    State& s_;
    ::Kernel::Process process_;
    ::Core::System system_;
};

MH4N_REGISTER(ServiceFactory, "ldr:ro",
              ServiceFactory([](ServiceContext& context) { return std::make_unique<LdrRo>(context); }, 2));

}  // namespace

}  // namespace mh4n
