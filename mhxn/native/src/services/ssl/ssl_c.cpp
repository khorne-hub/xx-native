// Modelled on Azahar src/core/hle/service/ssl/ssl_c.cpp and src/core/hle/service/ssl/ssl_c.h
// (GPL-2.0-or-later: both say "GPLv2 or any later version"): the name of the service, its command
// table, the stubbed Initialize and GenerateRandomData (the output buffer filled from a generator
// seeded by the host). The command ids and their parameters are the ones of 3dbrew (SSL Services).
// Copyright Citra Emulator Project / Azahar Emulator Project (ssl_c.cpp, ssl_c.h)
//
// ssl:C: TLS for the application. XX and Generations ask srv for it on their online path (the code
// that also opens http:C); MH4U and MH3U did not. As in Azahar, Initialize succeeds and nothing else
// is made: no context, no certificate chain, no connection. The other commands are answered as
// unknown commands (logged once as `unimplemented ssl:C <header>`, the result 0). http:C makes its
// TLS connections itself and fails every request at once (no network), so the game never gets as far
// as a connection of its own.
#include <memory>
#include <random>

#include "mh4n/ipc.h"
#include "mh4n/log.h"
#include "mh4n/registry.h"
#include "mh4n/service.h"

namespace mh4n {

namespace {

constexpr const char* kLog = "Service.SSL";

class SslC final : public Service {
public:
    explicit SslC(ServiceContext& context) : Service(context, "ssl:C") {
        Register(0x0001, "Initialize", &SslC::Initialize);
        Register(0x0002, "CreateContext");
        Register(0x0003, "CreateRootCertChain");
        Register(0x0004, "DestroyRootCertChain");
        Register(0x0005, "AddTrustedRootCA");
        Register(0x0006, "RootCertChainAddDefaultCert");
        Register(0x0007, "RootCertChainRemoveCert");
        Register(0x000D, "OpenClientCertContext");
        Register(0x000E, "OpenDefaultClientCertContext");
        Register(0x000F, "CloseClientCertContext");
        Register(0x0011, "GenerateRandomData", &SslC::GenerateRandomData);
        Register(0x0012, "InitializeConnectionSession");
        Register(0x0013, "StartConnection");
        Register(0x0014, "StartConnectionGetOut");
        Register(0x0015, "Read");
        Register(0x0016, "ReadPeek");
        Register(0x0017, "Write");
        Register(0x0018, "ContextSetValue");
        Register(0x0019, "ContextSetTimeout");
        Register(0x001A, "ContextGetProtocolCipher");
        Register(0x001B, "ContextGetState");
        Register(0x001C, "ContextClearOpt");
        Register(0x001E, "DestroyContext");
        Register(0x001F, "ContextInitSharedmem");

        // Azahar seeds its generator when the service is made.
        std::random_device device;
        generator_.seed(device());
    }

private:
    // 0x00010002: the process id (translated). Outputs: 1: result.
    void Initialize(Request& request) {
        request.PopPid();
        request.MakeReply(1, 0).Push(kResultSuccess);
        MH4N_LOG(Debug, kLog, "(STUBBED) Initialize");
    }

    // 0x00110042: 1: size, 2-3: the output buffer (mapped, write). Outputs: 1: result, 2-3: the
    // buffer back. The buffer is filled 4 bytes of the generator at a time, as Azahar's loop does: a
    // size of 2 takes 2 bytes, any other size under 4 one byte at a time.
    void GenerateRandomData(Request& request) {
        const u32 size = request.Pop<u32>();
        const MappedBuffer* buffer = request.PopMappedBuffer();

        if (buffer != nullptr) {
            u32 data = 0;
            u32 i = 0;
            while (i < size) {
                if ((i % 4) == 0) {
                    data = generator_();
                }
                const u32 step = size > 4 ? 4 : (size == 2 ? 2 : 1);
                // The last step of a size over 4 that is not a multiple of 4 would reach past the
                // end; Azahar writes it whole (its buffer rejects the write). Here it is cut.
                const u32 count = step < size - i ? step : size - i;
                buffer->Write(&data, i, count);
                i += step;
            }
        }

        Reply& reply = request.MakeReply(1, 2);
        reply.Push(kResultSuccess);
        if (buffer != nullptr) {
            reply.PushMappedBuffer(*buffer);
        } else {
            reply.Push<u32>(0);
            reply.Push<u32>(0);
        }
    }

    std::mt19937 generator_;
};

// Azahar: ServiceFramework("ssl:C") with its default session limit.
MH4N_REGISTER(ServiceFactory, "ssl:C",
              ServiceFactory([](ServiceContext& context) { return std::make_unique<SslC>(context); }));

}  // namespace

}  // namespace mh4n
