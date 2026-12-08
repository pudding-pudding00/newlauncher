#include "platform/remote_server.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <utility>

#include <network.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core/crc32.hpp"
#include "ui/input.hpp"

namespace nl::platform {

// core/remote_proto kennt ui nicht; die Tastenbits müssen trotzdem dieselben sein.
static_assert(RawButtons::A == ui::RawInput::A && RawButtons::GcStart == ui::RawInput::GcStart &&
              RawButtons::HomeBtn == ui::RawInput::HomeBtn && RawButtons::DRight == ui::RawInput::DRight);

namespace {
constexpr u32 kStackBytes = 32 * 1024;
constexpr u8 kPriority = 40;              // unter dem Haupt-Thread, wie NetService
constexpr s32 kSliceMs = 100;             // Abbruch-Prüfung beim Warten
constexpr u32 kIosNonBlock = 4;           // IOS-Wert für O_NONBLOCK (wie http_client.cpp)
constexpr u32 kPollIn = 0x0001;
constexpr u32 kIdleTimeoutSlices = 600;   // 60 s ohne Daten: Verbindung schließen
}  // namespace

RemoteServer::RemoteServer() {
    LWP_MutexInit(&mutex_, false);
    LWP_CondInit(&cond_);
}

RemoteServer::~RemoteServer() {
    stop();
    LWP_CondDestroy(cond_);
    LWP_MutexDestroy(mutex_);
}

void RemoteServer::setDataRoot(std::string dataRoot) {
    LWP_MutexLock(mutex_);
    dataRoot_ = std::move(dataRoot);
    LWP_MutexUnlock(mutex_);
}

bool RemoteServer::start() {
    if (thread_ != LWP_THREAD_NULL) return true;
    stop_ = false;
    if (LWP_CreateThread(&thread_, &RemoteServer::entry, this, nullptr, kStackBytes, kPriority) == 0) return true;
    thread_ = LWP_THREAD_NULL;
    return false;
}

void RemoteServer::stop() {
    if (thread_ == LWP_THREAD_NULL) return;
    LWP_MutexLock(mutex_);
    stop_ = true;
    LWP_CondBroadcast(cond_);
    LWP_MutexUnlock(mutex_);
    LWP_JoinThread(thread_, nullptr);
    thread_ = LWP_THREAD_NULL;
}

bool RemoteServer::take(RemoteRequest& out, std::vector<u8>& data) {
    LWP_MutexLock(mutex_);
    const bool got = state_ == State::Pending;
    if (got) {
        out = std::move(req_);
        data = std::move(data_);
        state_ = State::Taken;
    }
    LWP_MutexUnlock(mutex_);
    return got;
}

void RemoteServer::reply(bool ok, std::string info, std::vector<u8> payload) {
    LWP_MutexLock(mutex_);
    if (state_ == State::Taken) {
        replyOk_ = ok;
        replyInfo_ = std::move(info);
        replyPayload_ = std::move(payload);
        state_ = State::Replied;
        LWP_CondBroadcast(cond_);
    }
    LWP_MutexUnlock(mutex_);
}

void* RemoteServer::entry(void* self) {
    static_cast<RemoteServer*>(self)->loop();
    return nullptr;
}

bool RemoteServer::openListen() {
    const s32 fd = net_socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (fd < 0) return false;
    const u32 one = 1;
    net_setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kRemotePort);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (net_bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0 || net_listen(fd, 1) < 0) {
        net_close(fd);
        return false;
    }
    net_fcntl(fd, F_SETFL, kIosNonBlock);
    listen_ = fd;
    const u32 ip = net_gethostip();
    char line[64];
    std::snprintf(line, sizeof line, "NL_REMOTE listen %u.%u.%u.%u:%u", (ip >> 24) & 0xff, (ip >> 16) & 0xff,
                  (ip >> 8) & 0xff, ip & 0xff, static_cast<unsigned>(kRemotePort));
    log(line);
    return true;
}

std::vector<std::string> RemoteServer::takeLogLines() {
    LWP_MutexLock(mutex_);
    std::vector<std::string> out = std::move(logLines_);
    logLines_.clear();
    LWP_MutexUnlock(mutex_);
    return out;
}

void RemoteServer::log(std::string line) {
    LWP_MutexLock(mutex_);
    logLines_.push_back(std::move(line));
    LWP_MutexUnlock(mutex_);
}

void RemoteServer::closeListen() {
    if (listen_ >= 0) net_close(listen_);
    listen_ = -1;
}

void RemoteServer::loop() {
    while (!stop_) {
        if (listen_ < 0) {
            // Das Netz fährt der NetService hoch (WLAN-Probe nach dem Start); bis dahin nur warten.
            if (net_gethostip() == 0 || !openListen()) {
                for (int i = 0; i < 10 && !stop_; ++i) usleep(kSliceMs * 1000);
                continue;
            }
        }
        pollsd p{listen_, kPollIn, 0};
        const s32 r = net_poll(&p, 1, kSliceMs);
        if (r < 0) {
            closeListen();  // z. B. Netz neu aufgebaut: später neu binden
            continue;
        }
        if (r == 0) continue;
        sockaddr_in peer{};
        socklen_t len = sizeof peer;
        const s32 fd = net_accept(listen_, reinterpret_cast<sockaddr*>(&peer), &len);
        if (fd < 0) continue;
        net_fcntl(fd, F_SETFL, kIosNonBlock);
        log("NL_REMOTE connect");
        pending_.clear();
        serve(fd);
        net_close(fd);
        log("NL_REMOTE disconnect");
    }
    closeListen();
}

bool RemoteServer::waitReady(s32 fd, u32 events) {
    for (u32 slices = 0; !stop_ && slices < kIdleTimeoutSlices; ++slices) {
        pollsd p{fd, events, 0};
        const s32 r = net_poll(&p, 1, kSliceMs);
        if (r < 0) return false;
        if (r > 0) return (p.revents & events) != 0;
    }
    return false;
}

bool RemoteServer::recvLine(s32 fd, std::string& line) {
    for (;;) {
        if (const std::size_t nl = pending_.find('\n'); nl != std::string::npos) {
            line = pending_.substr(0, nl);
            pending_.erase(0, nl + 1);
            return true;
        }
        if (pending_.size() > kRemoteMaxLine) return false;
        char buf[256];
        const s32 r = net_recv(fd, buf, sizeof buf, 0);
        if (r > 0) {
            pending_.append(buf, static_cast<std::size_t>(r));
            continue;
        }
        if (r == 0 || r != -EAGAIN) return false;
        if (!waitReady(fd, kPollIn)) return false;
    }
}

bool RemoteServer::recvExact(s32 fd, u8* out, u32 size) {
    const u32 fromPending = static_cast<u32>(std::min<std::size_t>(pending_.size(), size));
    std::memcpy(out, pending_.data(), fromPending);
    pending_.erase(0, fromPending);
    u32 got = fromPending;
    while (got < size) {
        const u32 want = std::min<u32>(size - got, 32 * 1024);
        const s32 r = net_recv(fd, out + got, static_cast<s32>(want), 0);
        if (r > 0) {
            got += static_cast<u32>(r);
            continue;
        }
        if (r == 0 || r != -EAGAIN) return false;
        if (!waitReady(fd, kPollIn)) return false;
    }
    return true;
}

namespace {
// Ausgerichteter Zwischenpuffer in MEM1: große Puffer (SHOT, 600 KB) kamen direkt übergeben falsch an.
alignas(32) u8 g_sendBuf[4096];

void makeParentDirs(const std::string& filePath) {
    const std::size_t slash = filePath.rfind('/');
    if (slash == std::string::npos) return;
    const std::string dir = filePath.substr(0, slash);
    std::size_t pos = dir.find(":/");
    if (pos == std::string::npos) return;
    pos += 2;
    while (pos <= dir.size()) {
        const std::size_t next = dir.find('/', pos);
        const std::string sub = dir.substr(0, next);
        if (!sub.empty()) mkdir(sub.c_str(), 0755);
        if (next == std::string::npos) break;
        pos = next + 1;
    }
}

bool replaceFileSafe(const std::string& part, const std::string& dest) {
    struct stat st{};
    const bool had = stat(dest.c_str(), &st) == 0;
    const std::string old = dest + ".nlold";
    if (had) {
        std::remove(old.c_str());
        if (std::rename(dest.c_str(), old.c_str()) != 0) return false;
    }
    if (std::rename(part.c_str(), dest.c_str()) != 0) {
        if (had) std::rename(old.c_str(), dest.c_str());
        return false;
    }
    if (had) std::remove(old.c_str());
    return true;
}
}  // namespace

bool RemoteServer::handleWadPut(s32 fd, const RemoteRequest& req, bool& outOk, std::string& outInfo) {
    outOk = false;
    std::string rootCopy;
    LWP_MutexLock(mutex_);
    rootCopy = dataRoot_;
    LWP_MutexUnlock(mutex_);

    const bool allowed = remoteWadPutAllowed(req.text, rootCopy);
    const std::string partPath = req.text + ".nlpart";
    std::FILE* fp = nullptr;
    if (allowed) {
        makeParentDirs(req.text);
        fp = std::fopen(partPath.c_str(), "wb");
        if (fp == nullptr) outInfo = "cannot open destination";
    } else {
        outInfo = "path not allowed";
    }

    constexpr u32 kChunk = 32u * 1024u;
    std::vector<u8> buf(kChunk);
    u32 remaining = req.size;
    u32 runningCrc = 0;
    bool writeOk = (fp != nullptr);

    while (remaining > 0) {
        const u32 want = std::min<u32>(remaining, kChunk);
        if (!recvExact(fd, buf.data(), want)) {
            if (fp != nullptr) {
                std::fclose(fp);
                std::remove(partPath.c_str());
            }
            return false;  // connection dropped
        }
        if (writeOk) {
            runningCrc = crc32(std::span<const u8>(buf.data(), want), runningCrc);
            if (std::fwrite(buf.data(), 1, want, fp) != want) {
                writeOk = false;
                outInfo = "write failed";
            }
        }
        remaining -= want;
    }

    if (fp != nullptr) {
        const bool flushed = std::fflush(fp) == 0;
        const bool closed = std::fclose(fp) == 0;
        if (!flushed || !closed) {
            writeOk = false;
            if (outInfo.empty()) outInfo = "flush failed";
        }
    }

    if (writeOk) {
        if (runningCrc != req.crc) {
            std::remove(partPath.c_str());
            outInfo = "CRC mismatch";
        } else if (!replaceFileSafe(partPath, req.text)) {
            std::remove(partPath.c_str());
            outInfo = "rename failed";
        } else {
            outOk = true;
            outInfo = std::to_string(req.size);
        }
    } else if (allowed) {
        std::remove(partPath.c_str());
    }

    char line[192];
    std::snprintf(line, sizeof line, "NL_REMOTE wad_put %s bytes=%u %s", req.text.c_str(),
                  static_cast<unsigned>(req.size), outOk ? "ok" : "fail");
    log(line);
    return true;
}

bool RemoteServer::sendAll(s32 fd, const u8* data, std::size_t size) {
    // Auf der Hardware meldet net_send im nicht-blockierenden Modus Bytes als gesendet bzw. -EAGAIN, die so
    // nicht ankommen (SHOT zerhackt, M20). Zum Senden daher blockierend, danach wieder nicht-blockierend.
    net_fcntl(fd, F_SETFL, 0);
    std::size_t done = 0;
    bool ok = true;
    while (done < size) {
        const s32 want = static_cast<s32>(std::min<std::size_t>(size - done, sizeof(g_sendBuf)));
        std::memcpy(g_sendBuf, data + done, static_cast<std::size_t>(want));
        const s32 r = net_send(fd, g_sendBuf, want, 0);
        if (r <= 0) {
            ok = false;
            break;
        }
        done += static_cast<std::size_t>(r);
    }
    net_fcntl(fd, F_SETFL, kIosNonBlock);
    return ok;
}

void RemoteServer::serve(s32 fd) {
    std::string line;
    while (!stop_ && recvLine(fd, line)) {
        auto parsed = parseRemoteLine(line);
        bool ok = false;
        std::string info;
        std::vector<u8> payload;
        if (!parsed.isOk()) {
            info = parsed.error().context;
        } else {
            RemoteRequest req = std::move(parsed).value();
            std::vector<u8> data;
            bool ready = true;
            if (req.cmd == RemoteCmd::WadPut) {
                if (!handleWadPut(fd, req, ok, info)) return;
                ready = false;
            } else if (req.cmd == RemoteCmd::Put) {
                data.resize(req.size);
                if (!recvExact(fd, data.data(), req.size)) return;
                if (crc32(data) != req.crc) {
                    ready = false;
                    info = "CRC passt nicht";
                }
            }
            if (ready) {
                LWP_MutexLock(mutex_);
                req_ = std::move(req);
                data_ = std::move(data);
                state_ = State::Pending;
                while (!stop_ && state_ != State::Replied) LWP_CondWait(cond_, mutex_);
                if (stop_) {
                    state_ = State::Idle;
                    LWP_MutexUnlock(mutex_);
                    return;
                }
                ok = replyOk_;
                info = std::move(replyInfo_);
                payload = std::move(replyPayload_);
                state_ = State::Idle;
                LWP_MutexUnlock(mutex_);
            }
        }
        const std::string head = remoteReplyHeader(ok, payload.size(), info);
        if (!sendAll(fd, reinterpret_cast<const u8*>(head.data()), head.size())) return;
        if (!payload.empty() && !sendAll(fd, payload.data(), payload.size())) return;
        sent_ = sent_ + 1;
    }
}

}  // namespace nl::platform
