#pragma once
// Background worker for post-boot NAND tasks (channel banner name loading and Priiloader
// forwarder migration check/auto-upgrade) so the UI thread never stalls after loading into Rivo.

#include <optional>
#include <span>
#include <string>
#include <vector>

#include <ogc/lwp.h>
#include <ogc/mutex.h>

#include "core/forwarder_plan.hpp"
#include "core/types.hpp"
#include "core/vc_map.hpp"
#include "platform/ios_patch.hpp"
#include "platform/nand_titles.hpp"

namespace nl::platform {

struct BootTasksRequest {
    bool loadChannels = false;
    std::vector<u64> installedTitles;
    BannerLang bannerLang = BannerLang::English;
    bool checkPriiloader = false;
    bool nandAlreadyTried = false;
    bool nandAlreadyOk = false;
    std::span<const u8> embeddedForwarder;
};

struct BootTasksResult {
    bool channelsLoaded = false;
    std::vector<ChannelInfo> channels;
    bool nandChecked = false;
    IosPatchResult iosPatchResult = IosPatchResult::NoAhbprot;
    bool nandOk = false;
    PriiloaderMigrationKind priiloaderKind = PriiloaderMigrationKind::None;
    std::optional<PriiloaderMigrateOutcome> priiloaderOutcome;
    std::string priiloaderErr;
};

class BootTasksWorker {
public:
    BootTasksWorker();
    ~BootTasksWorker();
    BootTasksWorker(const BootTasksWorker&) = delete;
    BootTasksWorker& operator=(const BootTasksWorker&) = delete;

    bool start(BootTasksRequest req);
    bool running() const { return running_; }
    std::optional<BootTasksResult> take();
    void join();

private:
    static void* entry(void* self);

    lwp_t thread_ = LWP_THREAD_NULL;
    mutex_t mutex_ = LWP_MUTEX_NULL;
    BootTasksRequest req_{};
    volatile bool running_ = false;
    std::optional<BootTasksResult> result_;
};

}  // namespace nl::platform
