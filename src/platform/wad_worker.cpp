#include "platform/wad_worker.hpp"

#include <utility>

#include "core/nand_backup.hpp"
#include "core/wad_emunand.hpp"
#include "platform/wad_sysnand.hpp"

namespace nl::platform {

namespace {
constexpr u32 kStackBytes = 64u * 1024u;
constexpr u8 kPriority = 40;
}  // namespace

WadWorker::WadWorker(FileSystem& fs) : fs_(fs) { LWP_MutexInit(&mutex_, false); }

WadWorker::~WadWorker() {
    join();
    LWP_MutexDestroy(mutex_);
}

bool WadWorker::startInstall(WadTarget target, EmuNandPath emuPath, std::string wadPath, WadSafetyContext safety,
                             bool confirmCios, BannerLang lang) {
    if (running_) return false;
    join();
    target_ = target;
    kind_ = WadJobKind::Install;
    backupFs_ = nullptr;
    emuPath_ = std::move(emuPath);
    wadPath_ = std::move(wadPath);
    titleId_ = 0;
    safety_ = safety;
    confirmCios_ = confirmCios;
    removeSaves_ = false;
    lang_ = lang;
    return launch();
}

bool WadWorker::startUninstall(WadTarget target, EmuNandPath emuPath, u64 titleId, WadSafetyContext safety,
                               bool confirmCios, bool removeSaves) {
    if (running_) return false;
    join();
    target_ = target;
    kind_ = WadJobKind::Uninstall;
    backupFs_ = nullptr;
    emuPath_ = std::move(emuPath);
    wadPath_.clear();
    titleId_ = titleId;
    safety_ = safety;
    confirmCios_ = confirmCios;
    removeSaves_ = removeSaves;
    return launch();
}

bool WadWorker::startNandBackup(FileSystem& nandAndSdFs, std::string destDir) {
    if (running_) return false;
    join();
    target_ = WadTarget::SysNand;
    kind_ = WadJobKind::NandBackup;
    backupFs_ = &nandAndSdFs;
    wadPath_ = std::move(destDir);
    titleId_ = 0;
    return launch();
}

bool WadWorker::launch() {
    LWP_MutexLock(mutex_);
    result_.reset();
    status_ = WadJobStatus{};
    status_.state = WadJobState::Running;
    status_.kind = kind_;
    status_.target = target_;
    status_.titleId = titleId_;
    status_.stage = kind_ == WadJobKind::NandBackup ? "backup"
                    : kind_ == WadJobKind::Uninstall ? "uninstall"
                                                     : "inspect";
    LWP_MutexUnlock(mutex_);

    running_ = true;
    if (LWP_CreateThread(&thread_, &WadWorker::entry, this, nullptr, kStackBytes, kPriority) != 0) {
        thread_ = LWP_THREAD_NULL;
        running_ = false;
        LWP_MutexLock(mutex_);
        status_.state = WadJobState::Error;
        status_.message = "thread failed";
        LWP_MutexUnlock(mutex_);
        return false;
    }
    return true;
}

void* WadWorker::entry(void* self) {
    static_cast<WadWorker*>(self)->run();
    return nullptr;
}

void WadWorker::run() {
    WadJobResult res;
    res.kind = kind_;
    res.target = target_;
    res.titleId = titleId_;
    res.path = wadPath_;

    auto progress = [&](u64 done, u64 total, const char* stage) {
        LWP_MutexLock(mutex_);
        status_.doneBytes = done;
        status_.totalBytes = total;
        status_.stage = stage != nullptr ? stage : "";
        LWP_MutexUnlock(mutex_);
    };

    if (kind_ == WadJobKind::NandBackup) {
        FileSystem& bfs = backupFs_ != nullptr ? *backupFs_ : fs_;
        auto r = backupNandToFolder(bfs, wadPath_, makeStdioWadSinkFactory(), progress);
        res.ok = r.isOk();
        if (r.isOk()) {
            res.filesCopied = r.value().filesCopied;
            res.filesSkipped = r.value().filesSkipped;
            res.bytesCopied = r.value().bytesCopied;
            res.displayName = r.value().destDir;
        } else {
            res.detail = r.error().context;
        }
    } else if (kind_ == WadJobKind::Uninstall) {
        Result<void> r = target_ == WadTarget::SysNand
                             ? uninstallTitleFromSysNand(titleId_, safety_, confirmCios_)
                             : uninstallTitleFromEmuNand(fs_, emuPath_, titleId_, safety_, removeSaves_);
        res.ok = r.isOk();
        if (!r.isOk()) res.detail = r.error().context;
    } else {
        Result<WadSummary> r =
            target_ == WadTarget::SysNand
                ? installWadToSysNand(fs_, wadPath_, safety_, confirmCios_, lang_, progress)
                : installWadToEmuNand(fs_, emuPath_, wadPath_, esDecryptWadTitleKey, safety_, makeStdioWadSinkFactory(),
                                      lang_, progress);
        res.ok = r.isOk();
        if (r.isOk()) {
            res.titleId = r.value().tmd.titleId;
            res.displayName = r.value().displayName;
        } else {
            res.detail = r.error().context;
        }
    }

    LWP_MutexLock(mutex_);
    status_.state = res.ok ? WadJobState::Ok : WadJobState::Error;
    status_.titleId = res.titleId;
    status_.stage = res.ok ? "done" : "error";
    status_.message = res.ok ? (res.displayName.empty() ? formatTitleIdSplit(res.titleId) : res.displayName)
                             : res.detail;
    result_ = std::move(res);
    LWP_MutexUnlock(mutex_);
    running_ = false;
}

WadJobStatus WadWorker::status() const {
    LWP_MutexLock(mutex_);
    WadJobStatus copy = status_;
    LWP_MutexUnlock(mutex_);
    return copy;
}

std::optional<WadJobResult> WadWorker::poll() {
    if (running_) return std::nullopt;
    std::optional<WadJobResult> out;
    LWP_MutexLock(mutex_);
    if (result_) {
        out = std::move(result_);
        result_.reset();
    }
    LWP_MutexUnlock(mutex_);
    if (out) join();
    return out;
}

void WadWorker::join() {
    if (thread_ == LWP_THREAD_NULL) return;
    LWP_JoinThread(thread_, nullptr);
    thread_ = LWP_THREAD_NULL;
}

}  // namespace nl::platform
