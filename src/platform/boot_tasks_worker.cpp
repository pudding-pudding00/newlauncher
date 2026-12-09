#include "platform/boot_tasks_worker.hpp"

#include <utility>

#include <ogc/isfs.h>

#include "platform/isfs_fs.hpp"

namespace nl::platform {

namespace {
constexpr u32 kStackBytes = 64 * 1024;
constexpr u8 kPriority = 40;  // below main UI thread so navigation stays responsive
}  // namespace

BootTasksWorker::BootTasksWorker() { LWP_MutexInit(&mutex_, false); }

BootTasksWorker::~BootTasksWorker() {
    join();
    LWP_MutexDestroy(mutex_);
}

bool BootTasksWorker::start(BootTasksRequest req) {
    if (running_) return false;
    join();
    req_ = std::move(req);
    LWP_MutexLock(mutex_);
    result_.reset();
    LWP_MutexUnlock(mutex_);
    running_ = true;
    if (LWP_CreateThread(&thread_, &BootTasksWorker::entry, this, nullptr, kStackBytes, kPriority) != 0) {
        running_ = false;
        thread_ = LWP_THREAD_NULL;
        return false;
    }
    return true;
}

void BootTasksWorker::join() {
    if (thread_ == LWP_THREAD_NULL) return;
    LWP_JoinThread(thread_, nullptr);
    thread_ = LWP_THREAD_NULL;
    running_ = false;
}

void* BootTasksWorker::entry(void* arg) {
    auto* self = static_cast<BootTasksWorker*>(arg);
    BootTasksResult res;

    if (self->req_.loadChannels) {
        res.channels = loadChannelNames(self->req_.installedTitles, self->req_.bannerLang);
        res.channelsLoaded = true;
    }

    if (self->req_.checkPriiloader) {
        bool nandOk = self->req_.nandAlreadyOk;
        if (!self->req_.nandAlreadyTried) {
            ISFS_Initialize();
            res.iosPatchResult = applyIsfsPermissionPatch();
            nandOk = nandWritable(res.iosPatchResult);
            res.nandChecked = true;
            res.nandOk = nandOk;
        }
        if (nandOk) {
            IsfsFileSystem nandFs(true);
            res.priiloaderKind = checkPriiloaderMigration(nandFs, self->req_.embeddedForwarder);
            if (res.priiloaderKind == PriiloaderMigrationKind::OutdatedForwarder) {
                res.priiloaderOutcome =
                    migratePriiloaderToForwarder(nandFs, self->req_.embeddedForwarder, &res.priiloaderErr);
            }
        }
    }

    LWP_MutexLock(self->mutex_);
    self->result_ = std::move(res);
    self->running_ = false;
    LWP_MutexUnlock(self->mutex_);
    return nullptr;
}

std::optional<BootTasksResult> BootTasksWorker::take() {
    if (running_) return std::nullopt;
    LWP_MutexLock(mutex_);
    std::optional<BootTasksResult> out = std::move(result_);
    result_.reset();
    LWP_MutexUnlock(mutex_);
    if (out) join();
    return out;
}

}  // namespace nl::platform
