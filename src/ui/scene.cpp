#include "ui/scene.hpp"

namespace nl::ui {

const char* appCommandName(AppCommand c) {
    switch (c) {
        case AppCommand::ExitToHbc: return "exit_hbc";
        case AppCommand::WiiMenu: return "wii_menu";
        case AppCommand::PowerOff: return "power_off";
        case AppCommand::CycleTheme: return "cycle_theme";
        case AppCommand::ToggleFavorite: return "toggle_favorite";
        case AppCommand::Launch: return "launch";
        case AppCommand::SetN64Method: return "set_n64_method";
        case AppCommand::OpenVcMap: return "open_vc_map";
        case AppCommand::SaveVcMap: return "save_vc_map";
        case AppCommand::FetchCovers: return "fetch_covers";
        case AppCommand::ClearCovers: return "clear_covers";
        case AppCommand::ToggleSort: return "toggle_sort";
        case AppCommand::OpenSaves: return "open_saves";
        case AppCommand::BackupSave: return "backup_save";
        case AppCommand::BackupAllSaves: return "backup_all_saves";
        case AppCommand::RestoreSave: return "restore_save";
        case AppCommand::DeleteBackup: return "delete_backup";
        case AppCommand::ConfirmRestore: return "confirm_restore";
        case AppCommand::OpenCloud: return "open_cloud";
        case AppCommand::CloudSetProvider: return "cloud_set_provider";
        case AppCommand::CloudLink: return "cloud_link";
        case AppCommand::CloudUnlink: return "cloud_unlink";
        case AppCommand::CloudSyncAll: return "cloud_sync_all";
        case AppCommand::CloudSyncAllCancel: return "cloud_sync_all_cancel";
        case AppCommand::CloudSwitch: return "cloud_switch";
        case AppCommand::CloudCancelLink: return "cloud_cancel_link";
        case AppCommand::CloudEnterCode: return "cloud_enter_code";
        case AppCommand::CloudSkip: return "cloud_skip";
        case AppCommand::CloudConflict: return "cloud_conflict";
        case AppCommand::WiiloadAccept: return "wiiload_accept";
        case AppCommand::WiiloadTrustSender: return "wiiload_trust_sender";
        case AppCommand::WiiloadDecline: return "wiiload_decline";
        case AppCommand::OpenTransfer: return "open_transfer";
        case AppCommand::CloseTransfer: return "close_transfer";
        case AppCommand::OpenWadManager: return "open_wad_manager";
        case AppCommand::WadRefresh: return "wad_refresh";
        case AppCommand::WadActionInstall: return "wad_action_install";
        case AppCommand::WadActionUninstall: return "wad_action_uninstall";
        case AppCommand::WadActionBackup: return "wad_action_backup";
        case AppCommand::WadConfirmAction: return "wad_confirm_action";
        case AppCommand::OpenHomebrew: return "open_homebrew";
        case AppCommand::LaunchHomebrew: return "launch_homebrew";
        case AppCommand::UninstallHomebrew: return "uninstall_homebrew";
        case AppCommand::ConfirmPriiloaderMigrate: return "confirm_priiloader_migrate";
        case AppCommand::ToggleHidden: return "toggle_hidden";
        case AppCommand::NewCategory: return "new_category";
        case AppCommand::PickRandom: return "pick_random";
        case AppCommand::DeleteGame: return "delete_game";
        case AppCommand::ConfirmDeleteGame: return "confirm_delete_game";
        case AppCommand::SettingsChanged: return "settings_changed";
        case AppCommand::SaveSettings: return "save_settings";
        case AppCommand::Rescan: return "rescan";
        case AppCommand::OpenEmulators: return "open_emulators";
        case AppCommand::OpenAbout: return "open_about";
        case AppCommand::OpenSysInfo: return "open_sysinfo";
        case AppCommand::SaveSysInfo: return "save_sysinfo";
        case AppCommand::WifiReconnect: return "wifi_reconnect";
        case AppCommand::OpenSetup: return "open_setup";
        case AppCommand::SetupNetTest: return "setup_net_test";
        case AppCommand::FinishSetup: return "finish_setup";
        case AppCommand::OpenOptions: return "open_options";
        case AppCommand::SaveOptions: return "save_options";
        case AppCommand::OpenCheats: return "open_cheats";
        case AppCommand::FetchCheats: return "fetch_cheats";
        case AppCommand::SaveCheats: return "save_cheats";
        case AppCommand::ToggleCategory: return "toggle_category";
        case AppCommand::OpenParental: return "open_parental";
        case AppCommand::ChangePin: return "change_pin";
        case AppCommand::RemovePin: return "remove_pin";
        case AppCommand::PinEntered: return "pin_entered";
        case AppCommand::EmuFetchList: return "emu_fetch_list";
        case AppCommand::EmuInstall: return "emu_install";
        case AppCommand::EmuInstallAll: return "emu_install_all";
        case AppCommand::EmuCancel: return "emu_cancel";
        case AppCommand::ReadDisc: return "read_disc";
        case AppCommand::SelfUpdate: return "self_update";
        case AppCommand::RestartSelf: return "restart_self";
        case AppCommand::None: break;
    }
    return "none";
}

bool SceneStack::contains(const Scene* s) const {
    if (s == nullptr) return false;
    if (pushAfterPop_ == s) return true;
    for (int i = 0; i < depth_; ++i)
        if (entries_[i].scene == s && !entries_[i].popping) return true;  // ausblendend zählt nicht
    return false;
}

void SceneStack::push(Scene* s) {
    if (s == nullptr || contains(s)) return;  // dieselbe Szene zweimal hieße doppelt B drücken
    if (depth_ > 0 && entries_[depth_ - 1].popping) {  // erst ausblenden lassen, dann öffnen
        pushAfterPop_ = s;
        return;
    }
    if (depth_ >= kMaxDepth) return;
    Entry& e = entries_[depth_++];
    e.scene = s;
    e.popping = false;
    if (s->isOverlay()) {
        e.alpha.snap(0.0f);
        e.alpha.to(1.0f, kOverlayFadeMs);
    } else {
        e.alpha.snap(1.0f);
    }
    s->onEnter();
}

void SceneStack::remove(const Scene* s) {
    if (s == nullptr) return;
    if (pushAfterPop_ == s) pushAfterPop_ = nullptr;
    for (int i = 1; i < depth_; ++i) {
        if (entries_[i].scene == s) {
            for (int j = i + 1; j < depth_; ++j) entries_[j - 1] = entries_[j];
            entries_[--depth_] = Entry{};
            return;
        }
    }
}

int SceneStack::lowestVisible() const {
    int i = depth_ - 1;
    while (i > 0 && entries_[i].scene->isOverlay()) --i;
    return i;
}

AppCommand SceneStack::update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests* topRequests) {
    if (topRequests != nullptr) *topRequests = SceneRequests{};
    for (int i = 0; i < depth_; ++i) entries_[i].alpha.update(dtMs);
    if (depth_ > 0 && entries_[depth_ - 1].popping && entries_[depth_ - 1].alpha.done()) {
        entries_[--depth_] = Entry{};
        if (pushAfterPop_ != nullptr) {
            Scene* next = pushAfterPop_;
            pushAfterPop_ = nullptr;  // vor push, sonst hält contains() sie für schon vorhanden
            push(next);
        }
    }
    if (depth_ == 0) return AppCommand::None;

    const InputFrame none{};
    const bool topPopping = entries_[depth_ - 1].popping;
    SceneRequests topReq{};
    for (int i = lowestVisible(); i < depth_; ++i) {
        const bool isTop = i == depth_ - 1;
        SceneRequests req{};
        entries_[i].scene->update(ctx, (isTop && !topPopping) ? in : none, dtMs, req);
        if (isTop) topReq = req;
    }
    if (topPopping) return AppCommand::None;
    if (topRequests != nullptr) *topRequests = topReq;

    if (topReq.pop && depth_ > 1) {
        Entry& e = entries_[depth_ - 1];
        if (e.scene->isOverlay()) {
            e.popping = true;
            e.alpha.to(0.0f, kOverlayFadeMs);
            pushAfterPop_ = topReq.push;
        } else {
            entries_[--depth_] = Entry{};
            if (topReq.push != nullptr) push(topReq.push);
        }
    } else if (topReq.push != nullptr) {
        push(topReq.push);
    }
    return topReq.command;
}

void SceneStack::draw(const UiContext& ctx, gfx::DrawList& dl) {
    if (depth_ == 0) return;
    for (int i = lowestVisible(); i < depth_; ++i) {
        Entry& e = entries_[i];
        if (e.scene->isOverlay()) {
            dl.pushAlpha(e.alpha.value());
            if (ctx.theme != nullptr && ctx.shapes != nullptr) {
                gfx::fillRect(dl, *ctx.shapes, gfx::Rect{0, 0, ctx.width, ctx.height}, ctx.theme->overlayDim);
            }
            e.scene->draw(ctx, dl);
            dl.popAlpha();
        } else {
            e.scene->draw(ctx, dl);
        }
    }
}

}  // namespace nl::ui
