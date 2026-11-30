#pragma once
// wiiload v0.5 TCP receiver on port 4299 (M31): runs in a dedicated LWP thread using plain libogc sockets.

#include <optional>
#include <string>
#include <vector>

#include <ogc/lwp.h>
#include <ogc/mutex.h>

#include "core/types.hpp"
#include "core/wiiload_proto.hpp"

namespace nl::platform {

struct WiiloadPayload {
    std::string senderIp;
    WiiloadKind kind = WiiloadKind::Dol;
    std::vector<u8> bytes;
    std::vector<std::string> args;
};

class WiiloadServer {
public:
    WiiloadServer();
    ~WiiloadServer();
    WiiloadServer(const WiiloadServer&) = delete;
    WiiloadServer& operator=(const WiiloadServer&) = delete;

    bool start(u16 port = kWiiloadDefaultPort);
    void stop();
    bool running() const { return thread_ != LWP_THREAD_NULL; }
    u16 port() const { return port_; }

    std::optional<WiiloadPayload> take();
    std::vector<std::string> takeLogLines();
    // While true (the main thread still holds an earlier payload), new connections are turned away: at most one
    // payload of up to 16 MiB is buffered at a time.
    void setHold(bool hold) { hold_ = hold; }
    // A client is connected and sending.
    bool receiving() const { return receiving_; }

private:
    static void* entry(void* self);
    void loop();
    void serve(s32 fd, const std::string& senderIp);
    // idleMs: longest pause without data; a slow but steady sender never times out.
    bool readExact(s32 fd, u8* dst, std::size_t n, u64 idleMs);
    bool hasPending();
    void log(std::string line);

    lwp_t thread_ = LWP_THREAD_NULL;
    mutable mutex_t mutex_ = LWP_MUTEX_NULL;
    volatile bool stop_ = false;
    volatile bool hold_ = false;
    volatile bool receiving_ = false;
    u16 port_ = kWiiloadDefaultPort;
    s32 listen_ = -1;
    std::optional<WiiloadPayload> pending_;
    std::vector<std::string> logLines_;
};

}  // namespace nl::platform
