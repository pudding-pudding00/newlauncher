#pragma once
// Background LWP worker for EmuNAND and SysNAND WAD install/uninstall jobs (M35).

#include <optional>
#include <string>

#include <ogc/lwp.h>
#include <ogc/mutex.h>

#include "core/emunand.hpp"
#include "core/fs.hpp"
#include "core/types.hpp"
#include "core/wad.hpp"
#include "core/wad_safety.hpp"

namespace nl::platform {

enum class WadJobState : u8 { Idle, Running, Ok, Error };

enum class WadJobKind : u8 { Install, Uninstall, NandBackup };

struct WadJobStatus {
    WadJobState state = WadJobState::Idle;
    WadJobKind kind = WadJobKind::Install;
    WadTarget target = WadTarget::EmuNand;
    u64 titleId = 0;
    u64 doneBytes = 0;
    u64 totalBytes = 0;
    std::string stage;
    std::string message;
};

struct WadJobResult {
    bool ok = false;
    WadJobKind kind = WadJobKind::Install;
    WadTarget target = WadTarget::EmuNand;
    u64 titleId = 0;
    std::string displayName;
    std::string path;
    std::string detail;
    u32 filesCopied = 0;
    u32 filesSkipped = 0;
    u64 bytesCopied = 0;
};

class WadWorker {
public:
    explicit WadWorker(FileSystem& fs);
    ~WadWorker();
    WadWorker(const WadWorker&) = delete;
    WadWorker& operator=(const WadWorker&) = delete;

    bool startInstall(WadTarget target, EmuNandPath emuPath, std::string wadPath, WadSafetyContext safety,
                      bool confirmCios, BannerLang lang);
    bool startUninstall(WadTarget target, EmuNandPath emuPath, u64 titleId, WadSafetyContext safety, bool confirmCios,
                        bool removeSaves = false);
    bool startNandBackup(FileSystem& nandAndSdFs, std::string destDir);

    bool running() const { return running_; }
    WadJobStatus status() const;
    std::optional<WadJobResult> poll();
    void join();

private:
    bool launch();
    static void* entry(void* self);
    void run();

    FileSystem& fs_;
    lwp_t thread_ = LWP_THREAD_NULL;
    mutable mutex_t mutex_ = LWP_MUTEX_NULL;

    WadTarget target_ = WadTarget::EmuNand;
    WadJobKind kind_ = WadJobKind::Install;
    FileSystem* backupFs_ = nullptr;
    EmuNandPath emuPath_;
    std::string wadPath_;
    u64 titleId_ = 0;
    WadSafetyContext safety_;
    bool confirmCios_ = false;
    bool removeSaves_ = false;
    BannerLang lang_ = BannerLang::English;

    volatile bool running_ = false;
    WadJobStatus status_;
    std::optional<WadJobResult> result_;
};

}  // namespace nl::platform
