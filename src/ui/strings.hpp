#pragma once
// Sichtbare UI-Texte in Deutsch und Englisch (Spec 4.1). Jede Zeile der X-Makro-Tabelle ist
// X(Id, "deutsch", "english"); Texte mit Formatzeichen haben in beiden Sprachen dieselbe Folge
// (strings_test prüft das). Die aktive Sprache ist globaler UI-Zustand, gesetzt von main.

#include <string>

#include "core/config.hpp"
#include "core/net_error.hpp"
#include "core/types.hpp"

// clang-format off
#define NL_STRINGS(X) \
    X(Favorites, "Favoriten", "Favorites") \
    X(Recent, "Zuletzt", "Recent") \
    X(HomeMenu, "HOME-Menü", "HOME Menu") \
    X(HomebrewChannel, "Homebrew Channel", "Homebrew Channel") \
    X(WiiMenu, "Wii-Menü", "Wii Menu") \
    X(Settings, "Einstellungen", "Settings") \
    X(PowerOff, "Ausschalten", "Power Off") \
    X(HomeClose, "Schließen", "Close") \
    X(HomeCloses, "Mit HOME oder B schließen", "Press HOME or B to close") \
    X(NoGames, "Keine Spiele gefunden", "No games found") \
    X(Appearance, "Darstellung", "Appearance") \
    X(ThemePack, "Design-Paket", "Theme Pack") \
    X(ThemePackDefault, "Standard", "Default") \
    X(ThemeLight, "Hell", "Light") \
    X(ThemeDark, "Dunkel", "Dark") \
    X(ThemeAuto, "Automatisch", "Automatic") \
    X(Player, "Spieler", "players") \
    X(WaitUsb, "Warte auf USB-Laufwerk …", "Waiting for USB drive …") \
    X(NoUsb, "Kein USB-Laufwerk gefunden", "No USB drive found") \
    X(Retry, "Erneut versuchen", "Try Again") \
    X(UseSd, "SD-Karte nutzen", "Use SD Card") \
    X(Scanning, "Spielebibliothek wird durchsucht …", "Scanning game library …") \
    X(Files, "Dateien", "files") \
    X(Search, "Suche", "Search") \
    X(Filter, "Filter", "Filter") \
    X(FilterAll, "Alle", "All") \
    X(Categories, "Kategorien", "Categories") \
    X(SortOrder, "Sortierung", "Sort By") \
    X(SortTitle, "Titel", "Title") \
    X(SortYear, "Jahr", "Year") \
    X(SortRecent, "Zuletzt gespielt", "Recently Played") \
    X(SortMost, "Meistgespielt", "Most Played") \
    X(SortedBy, "Sortiert nach", "Sorted by") \
    X(StatsStarts, "%u-mal gespielt", "Played %u times") \
    X(StatsOnce, "Einmal gespielt", "Played once") \
    X(StatsLast, ", zuletzt am %s", ", last on %s") \
    X(Parental, "Kindersicherung", "Parental Controls") \
    X(ParentalSetPin, "PIN festlegen", "Set PIN") \
    X(ParentalChangePin, "PIN ändern", "Change PIN") \
    X(ParentalSystem, "Altersfreigabe nach", "Rating System") \
    X(ParentalMaxAge, "Altersgrenze", "Age Limit") \
    X(ParentalLockUnrated, "Ungeprüfte Spiele sperren", "Lock unrated games") \
    X(ParentalUseWii, "Wii-Jugendschutz übernehmen", "Use Wii parental controls") \
    X(ParentalRemovePin, "PIN entfernen & deaktivieren", "Remove PIN & turn off") \
    X(ParentalOff, "Aus", "Off") \
    X(ParentalAgeYears, "ab %u", "%u+") \
    X(PinEnter, "PIN eingeben", "Enter PIN") \
    X(PinNew, "Neue PIN festlegen", "Choose New PIN") \
    X(PinRepeat, "PIN bestätigen", "Confirm PIN") \
    X(PinMismatch, "Die PINs stimmen nicht überein", "PINs do not match") \
    X(PinWrong, "Falsche PIN", "Incorrect PIN") \
    X(PinBlocked, "Zu viele Fehlversuche – bitte 30 Sek. warten", "Too many attempts – wait 30 sec.") \
    X(PinHelp, "▲▼ Ziffer · ◀▶ Stelle · A Weiter · B Abbrechen", "▲▼ Digit · ◀▶ Position · A Next · B Cancel") \
    X(PinSet, "PIN gespeichert", "PIN saved") \
    X(PinRemoved, "Kindersicherung deaktiviert", "Parental controls turned off") \
    X(GenreTheme, "Thema", "Theme") \
    X(GenreGeneral, "Allgemein", "General") \
    X(GenreAction, "Action", "Action") \
    X(GenreSports, "Sport", "Sports") \
    X(GenreAdventure, "Abenteuer", "Adventure") \
    X(GenreMusic, "Musik", "Music") \
    X(GenreRacing, "Rennspiel", "Racing") \
    X(GenreFighting, "Kampfspiel", "Fighting") \
    X(GenreSimulation, "Simulation", "Simulation") \
    X(GenreRolePlaying, "Rollenspiel", "Role-Playing") \
    X(GenreStrategy, "Strategie", "Strategy") \
    X(GenreTraditional, "Traditionell", "Traditional") \
    X(GenreHealth, "Gesundheit", "Health") \
    X(GenreOthers, "Sonstiges", "Others") \
    X(SearchHint, "Spieltitel eingeben …", "Enter a game title …") \
    X(NoResults, "Keine Treffer gefunden", "No matching games") \
    X(KeySpace, "Leerzeichen", "Space") \
    X(KeyDelete, "Löschen", "Delete") \
    X(KeyDone, "Fertig", "Done") \
    X(LastPlayed, "zuletzt", "recent") \
    X(Start, "Starten", "Launch") \
    X(Favorite, "Favorit", "Favorite") \
    X(FavRemove, "Entfernen", "Unfavorite") \
    X(DetailsHelp, "A Starten · B Zurück · 1 Favorit", "A Launch · B Back · 1 Favorite") \
    X(FavAdded, "Zu Favoriten hinzugefügt", "Added to favorites") \
    X(FavRemoved, "Aus Favoriten entfernt", "Removed from favorites") \
    X(LaunchFailed, "Start nicht möglich", "Unable to Launch") \
    X(LaunchNote, "Hinweis", "Notice") \
    X(WarnMemcardNoPorts, "Echte Speicherkarte gewählt, doch diese Konsole hat keine GameCube-Anschlüsse. Spielstände können nicht gespeichert werden.", "Real memory card selected, but this console has no GameCube ports. Saves cannot be written.") \
    X(WarnNativeSiNoPorts, "Original-Controller gewählt, doch diese Konsole hat keine GameCube-Anschlüsse.", "Native controllers selected, but this console has no GameCube ports.") \
    X(WarnLaunchAgain, "Drücke erneut A, um trotzdem zu starten.", "Press A again to launch anyway.") \
    X(EmuMissing, "Emulator nicht gefunden:\n%s", "Emulator not found:\n%s") \
    X(EmuInvalid, "Emulator-Datei ist ungültig:\n%s", "Emulator file is invalid:\n%s") \
    X(RomMissing, "Spieldatei nicht gefunden:\n%s", "Game file not found:\n%s") \
    X(Unsupported, "Spiele für %s werden in einer späteren Version unterstützt.", "Launching %s games is planned for a future version.") \
    X(ArgsTooLong, "Der Dateipfad ist für diesen Emulator zu lang.", "File path is too long for this emulator.") \
    X(NoMemory, "Nicht genügend Arbeitsspeicher zum Starten frei.", "Not enough free memory to launch.") \
    X(Ok, "OK", "OK") \
    X(NoN64Path, "Kein N64-Starter verfügbar.\nOrdne ein VC-Inject zu oder kopiere Not64/Wii64 auf die SD-Karte.", \
      "No N64 launcher available.\nMap a VC inject or copy Not64/Wii64 to your SD card.") \
    X(Method, "Start: %s", "Launch: %s") \
    X(MethodAuto, "Auto → %s", "Auto → %s") \
    X(MethodAutoNone, "Auto (—)", "Auto (—)") \
    X(WhyNotMapped, "nicht zugeordnet", "not mapped") \
    X(WhyNotInstalled, "Kanal nicht installiert", "channel not installed") \
    X(WhyDolMissing, "DOL fehlt", "DOL missing") \
    X(DeviceLine, "Laufwerk: %s", "Drive: %s") \
    X(AlsoOn, "auch auf: %s", "also on: %s") \
    X(NinFormat,"Nintendont unterstützt dieses Format nicht: %s", "Nintendont does not support this format: %s") \
    X(NinMissing,"Nintendont ist nicht installiert.\nGesucht unter: %s\nInstallierbar über Einstellungen → Emulatoren.", \
      "Nintendont is not installed.\nLooked for: %s\nInstall it via Settings → Emulators.") \
    X(NinUnknown, "Nintendont nicht erkannt.\n%s enthält keine Versionsangabe.", \
      "Nintendont not recognized.\n%s contains no version information.") \
    X(NinTooOld, "Nintendont ist veraltet (%s).\nBenötigt wird 6.493 oder neuer.\nAktualisierbar unter Einstellungen → Emulatoren.", \
      "Nintendont is outdated (%s).\nVersion 6.493 or newer is required.\nUpdate it via Settings → Emulators.") \
    X(NinPathTooLong, "Dateipfad zu lang.\nNintendont erlaubt höchstens 254 Zeichen: %s", \
      "File path too long.\nNintendont allows at most 254 characters: %s") \
    X(AhbProt, "Kein direkter Hardwarezugriff.\nBitte starte Rivo über Forwarder, Priiloader oder den Homebrew Channel.", \
      "No direct hardware access.\nPlease launch Rivo via forwarder, Priiloader, or the Homebrew Channel.") \
    X(CiosMissing, "cIOS fehlt.\nFür dieses Spiel wird ein cIOS in Slot %s benötigt (d2x empfohlen).", \
      "cIOS missing.\nThis game requires a cIOS in slot %s (d2x recommended).") \
    X(WiiFsUnsupported, "Dateisystem nicht unterstützt.\nWii-Spiele benötigen FAT32 mit 512-Byte-Sektoren (%s).", \
      "Unsupported file system.\nWii games require FAT32 with 512-byte sectors (%s).") \
    X(WiiFileBroken, "Spieldatei fehlerhaft.\n%s ist beschädigt oder zu stark fragmentiert.", \
      "Game file damaged.\n%s is corrupted or too fragmented.") \
    X(DeviceUnsupported, "Laufwerk nicht unterstützt.\nDieses Spiel liegt auf %s. Nintendont und Emulatoren lesen nur SD und die erste USB-Partition.", \
      "Unsupported drive.\nThis game is on %s. Nintendont and emulators only read SD and the first USB partition.") \
    X(CheatsTooLarge, "Zu viele Cheats aktiviert.\nDie gewählten Codes belegen %s Bytes – bitte wähle weniger Codes aus.", \
      "Too many cheats enabled.\nThe selected codes take %s bytes – please select fewer codes.") \
    X(FileNotContiguousReadable, "Datei nicht direkt lesbar.\nDie Datei ist komprimiert oder lückenhaft – bitte unkomprimiert neu kopieren (%s).", \
      "File not directly readable.\nThe file is compressed or sparse – please copy it uncompressed (%s).") \
    X(NintendontNeedsFat, "Nintendont benötigt FAT32.\nBitte kopiere GameCube-Spiele auf eine FAT32-Partition (%s).", \
      "Nintendont requires FAT32.\nPlease copy GameCube games to a FAT32 partition (%s).") \
    X(WarnEmulatorFs, "%s unterstützt dieses Dateisystem möglicherweise nicht.", "%s may not support this file system.") \
    X(OverrideIgnored,"Gewählte Startmethode nicht verfügbar – automatisch gewechselt.", "Selected launch method unavailable – switched to automatic.") \
    X(VcMapTitle, "VC-Injects zuordnen", "Map VC Injects") \
    X(VcNone, "—", "—") \
    X(VcSuggest, "Vorschlag: %s (mit A übernehmen)", "Suggested: %s (press A to accept)") \
    X(VcNotInstalled, "%s (nicht installiert)", "%s (not installed)") \
    X(VcNoChannels, "Keine Kanäle installiert.", "No channels installed.") \
    X(VcNoGames, "Keine N64-Spiele in der Bibliothek.", "No N64 games in your library.") \
    X(FetchCovers, "Fehlende Cover laden", "Download Missing Covers") \
    X(ClearCovers, "Cover-Cache leeren", "Clear Cover Cache") \
    X(ClearCoversHold, "A gedrückt halten zum Leeren …", "Hold A to clear …") \
    X(ClearingCovers, "Cover werden entfernt … %u", "Removing covers … %u") \
    X(CoversCleared, "Cover-Cache geleert (%u Dateien)", "Cover cache cleared (%u files)") \
    X(CoverProgress, "Cover: %u/%u", "Covers: %u/%u") \
    X(NoMissingCovers, "Alle Cover vorhanden", "All Covers Ready") \
    X(NoMissingCoversText, "Alle Spiele besitzen bereits ein Cover.", "All games already have a cover.") \
    X(CoversLoaded, "Cover heruntergeladen", "Covers Downloaded") \
    X(CoversSummary, "%u geladen, %u nicht gefunden, %u fehlgeschlagen", "%u downloaded, %u not found, %u failed") \
    X(VcMapHelp, "A Vorschlag · ◀▶ Kanal · B Speichern & zurück", "A Accept · ◀▶ Channel · B Save & Back") \
    X(Language, "Sprache", "Language") \
    X(LangAuto, "Automatisch", "Automatic") \
    X(LangDe, "Deutsch", "Deutsch") \
    X(LangEn, "English", "English") \
    X(DarkFrom, "Dunkel ab", "Dark From") \
    X(DarkTo, "Dunkel bis", "Dark Until") \
    X(Music, "Hintergrundmusik", "Background Music") \
    X(Volume, "Lautstärke", "Volume") \
    X(Sounds, "Menüklänge", "Menu Sounds") \
    X(Banners, "Spielbanner", "Game Banners") \
    X(On, "An", "On") \
    X(Off, "Aus", "Off") \
    X(LibraryDevice, "Spielelaufwerk", "Game Drive") \
    X(DeviceUsb, "USB", "USB") \
    X(DeviceSd, "SD", "SD") \
    X(TakesEffectAfterRestart, "nach Neustart", "after restart") \
    X(CoverRegion, "Cover-Region", "Cover Region") \
    X(CoverAuto, "Cover automatisch laden", "Auto-Download Covers") \
    X(CoverStorage, "Cover-Speicherort", "Cover Storage") \
    X(CoverStorageSd, "SD-Karte", "SD Card") \
    X(CoverStorageDevice, "Spielelaufwerk", "Game Drive") \
    X(Rescan, "Bibliothek neu einlesen", "Rescan Library") \
    X(SettingsHelp, "◀▶ Ändern · A Auswählen · B Zurück", "◀▶ Change · A Select · B Back") \
    X(SettingsHubHelp, "Steuerkreuz / Zeiger: Wählen · A Öffnen · B Schließen", "D-Pad / Pointer: Select · A Open · B Close") \
    X(SettingsCatHelp, "◀▶ Ändern · A Auswählen · L/R Kategorie · B Übersicht", "◀▶ Change · A Select · L/R Category · B Overview") \
    X(SetCatAppearance, "Darstellung & Audio", "Display & Audio") \
    X(SetCatAppearanceSub, "Sprache, Design, Musik & Banner", "Language, theme, music & banners") \
    X(SetCatLibrary, "Bibliothek & Cover", "Library & Covers") \
    X(SetCatLibrarySub, "Laufwerke, Sortierung & Cover", "Drives, sorting & covers") \
    X(SetCatGames, "Spiele & Emulatoren", "Games & Emulators") \
    X(SetCatGamesSub, "Wii, GameCube, VC & Homebrew", "Wii, GameCube, VC & Homebrew") \
    X(SetCatSaves, "Spielstände & Cloud", "Saves & Cloud") \
    X(SetCatSavesSub, "Sicherungen & Cloud-Abgleich", "Backups & cloud sync") \
    X(SetCatNetwork, "Netzwerk & Tools", "Network & Tools") \
    X(SetCatNetworkSub, "Wiiload, FTP, Remote & WADs", "Wiiload, FTP, remote & WADs") \
    X(SetCatSystem, "System & Wartung", "System & Maintenance") \
    X(SetCatSystemSub, "Jugendschutz, Info & Updates", "Parental lock, info & updates") \
    X(Rescanning, "Bibliothek wird neu eingelesen …", "Rescanning library …") \
    X(Emulators, "Emulatoren", "Emulators") \
    X(WiiGames, "Wii-Spiele", "Wii Games") \
    X(GcGames, "GameCube-Spiele", "GameCube Games") \
    X(DetailsHelpOptions, "A Starten · B Zurück · 1 Favorit · +/R Optionen", "A Launch · B Back · 1 Favorite · +/R Options") \
    X(OptionsHelp, "◀▶ Ändern · B Speichern & zurück", "◀▶ Change · B Save & Back") \
    X(OptResetGame, "Auf Standard zurücksetzen", "Reset to Defaults") \
    X(OptResetGlobal, "Zurücksetzen", "Reset") \
    X(OptDefault, "Standard (%s)", "Default (%s)") \
    X(OptNeedsNin, "ab Nintendont %s", "requires Nintendont %s") \
    X(OptBlocks, "%s Blöcke", "%s blocks") \
    X(OptCios, "cIOS %s", "cIOS %s") \
    X(OptVideo, "Videomodus", "Video Mode") \
    X(OptVideoPatch, "Videopatch", "Video Patch") \
    X(OptVipatch, "VIDTV-Patch", "VIDTV Patch") \
    X(OptCountryPatch, "Länder-Patch", "Country Patch") \
    X(OptRegionPatch, "Regions-Patch", "Region Patch") \
    X(OptAspect, "Seitenverhältnis", "Aspect Ratio") \
    X(OptDeflicker, "Entflimmern", "Deflicker") \
    X(OptWidth, "Bildbreite", "Video Width") \
    X(OptFix480p, "480p-Fix", "480p Fix") \
    X(OptOnline, "Online-Dienst", "Online Service") \
    X(OptIos, "IOS", "IOS") \
    X(OptReturnTo, "Rückkehr zu", "Return To") \
    X(OptProgressive, "Progressiv (480p)", "Progressive (480p)") \
    X(OptForceWide, "Breitbild erzwingen", "Force Widescreen") \
    X(OptWiiuWide, "Wii-U-Breitbild", "Wii U Widescreen") \
    X(OptMemcard, "Speicherkarte", "Memory Card") \
    X(OptMemcardBlocks, "Kartengröße", "Card Size") \
    X(OptNativeSi, "Original-Controller", "Native Controllers") \
    X(OptMaxPads, "Max. Controller", "Max Controllers") \
    X(OptSkipIpl, "GameCube-Intro überspringen", "Skip GameCube Intro") \
    X(OptCheats, "Cheats", "Cheats") \
    X(OptHook, "Cheat-Hook", "Cheat Hook") \
    X(CheatsTitle, "Cheats – %s", "Cheats – %s") \
    X(DetailsCheats, "Cheats", "Cheats") \
    X(DetailsSave, "Spielstände", "Save Data") \
    X(SavesTitle, "Spielstände – %s", "Save Data – %s") \
    X(SavesBackup, "Jetzt sichern", "Back Up Now") \
    X(SavesRestore, "Wiederherstellen", "Restore") \
    X(SavesDelete, "Löschen", "Delete") \
    X(SavesUpToDate, "Bereits aktuell", "Already up to date") \
    X(SavesAutoOn, "Auto-Backup aktiv", "Auto-backup on") \
    X(SavesAutoOff, "Auto-Backup aus", "Auto-backup off") \
    X(SavesHelp, "▲▼ Auswählen · ◀▶ Aktion · A Bestätigen · B Zurück", "▲▼ Select · ◀▶ Action · A Confirm · B Back") \
    X(AutoSaveBackup, "Automatisches Spielstand-Backup", "Auto Save Backup") \
    X(BackupAllSaves, "Alle Spielstände sichern", "Back Up All Saves") \
    X(SavesBatchStart, "Spielstände werden gesichert …", "Backing up saves …") \
    X(SavesBatchDone, "Gesichert: %u neu, %u bereits aktuell", "Backed up: %u new, %u up to date") \
    X(SavesAutoToast, "Spielstand automatisch gesichert", "Save backed up automatically") \
    X(SavesEmpty, "Noch kein Spielstand vorhanden", "No save data yet") \
    X(SavesNandLocked, "NAND gesperrt – bitte über Forwarder oder Priiloader starten", \
      "NAND locked – please launch via forwarder or Priiloader") \
    X(SavesUnknown, "Speicherort unbekannt (emulators.ini: save_dir)", "Save location unknown (emulators.ini: save_dir)") \
    X(SavesConfirm, "Sicherung vom %s wiederherstellen?\nDein aktueller Spielstand wird vorher automatisch gesichert.", \
      "Restore the backup from %s?\nYour current save will be backed up first.") \
    X(SavesDone, "Fertig", "Done") \
    X(SavesFailed, "Vorgang fehlgeschlagen. Details findest du im Protokoll.", "Operation failed. Check the log for details.") \
    X(SavesCloudBusy, "Cloud-Abgleich läuft noch – bitte einen Moment warten", "Cloud sync is still running – please wait a moment") \
    X(SavesNoBackup, "Noch keine Sicherungen vorhanden", "No backups yet") \
    X(SavesSize, "%s · %u Dateien", "%s · %u files") \
    X(SavesCancel, "Abbrechen", "Cancel") \
    X(Cloud, "Cloud-Spielstände", "Cloud Saves") \
    X(CloudProvider, "Anbieter", "Provider") \
    X(CloudOff, "Aus", "Off") \
    X(CloudDrive, "Google Drive", "Google Drive") \
    X(CloudProviderOneDrive, "OneDrive", "OneDrive") \
    X(CloudProviderDropbox, "Dropbox", "Dropbox") \
    X(PairTitle, "Mit Dropbox verbinden", "Connect Dropbox") \
    X(PairWaiting, "Verbindung wird vorbereitet …", "Preparing connection …") \
    X(PairScanPhone, "Mit dem Smartphone scannen oder öffnen:", "Scan with your phone or open:") \
    X(PairScanDirect, "QR-Code scannen, Zugriff erlauben und mit A den Code eingeben", "Scan QR code, allow access, then press A to enter the code") \
    X(PairHelp, "A Code eingeben · Y/1 anderer QR · B Abbrechen", "A Enter code · Y/1 other QR · B Cancel") \
    X(PairCodeHint, "Dropbox-Code", "Dropbox code") \
    X(PairCodeRejected, "Code wurde abgelehnt – bitte erneut eingeben", "Code rejected – please try again") \
    X(CloudLinkRow, "Anmelden", "Sign In") \
    X(CloudSyncAll, "Alle abgleichen", "Sync All") \
    X(CloudSyncAllCancel, "Abgleich abbrechen", "Cancel Sync") \
    X(CloudSyncProgress, "Abgleich %u/%u …", "Syncing %u/%u …") \
    X(CloudSyncDone, "Abgleich abgeschlossen: %u geladen, %u hochgeladen", "Sync complete: %u downloaded, %u uploaded") \
    X(CloudSyncCancelled, "Abgleich abgebrochen: %u geladen, %u hochgeladen", "Sync cancelled: %u downloaded, %u uploaded") \
    X(CloudSyncOffline, "Abgleich unterbrochen (offline): %u geladen, %u hochgeladen", \
      "Sync paused (offline): %u downloaded, %u uploaded") \
    X(CloudSwitchTitle, "Abweichende Spielstände", "Different Save Data") \
    X(CloudSwitchText, "%u Spielstände unterscheiden sich zwischen Wii und Cloud. Welche Version soll gelten?", \
      "%u saves differ between your Wii and the cloud. Which version should be kept?") \
    X(CloudSwitchWii, "Wii-Spielstände behalten", "Keep Wii Saves") \
    X(CloudSwitchCloud, "Cloud-Spielstände laden", "Use Cloud Saves") \
    X(CloudSwitchAsk, "Beim Spielstart fragen", "Ask on Launch") \
    X(CloudUnlinkedRevokeFail, "Abgemeldet (Freigabe konnte nicht widerrufen werden)", "Signed out (revocation not confirmed)") \
    X(CloudUnlinkRow, "Abmelden", "Sign Out") \
    X(CloudStatusOff, "Cloud-Abgleich ist deaktiviert", "Cloud sync is turned off") \
    X(CloudNotLinked, "Nicht angemeldet", "Not signed in") \
    X(CloudLinked, "Verbunden – Spielstände werden automatisch abgeglichen", "Connected – saves sync automatically") \
    X(CloudRelink, "Sitzung abgelaufen – bitte erneut anmelden", "Session expired – please sign in again") \
    X(CloudNoTls, "HTTPS ist in dieser Version nicht aktiviert", "HTTPS is not enabled in this build") \
    X(CloudNoClientId, "Keine Client-ID in config.ini (siehe docs/cloud-setup.md)", \
      "No client ID in config.ini (see docs/cloud-setup.md)") \
    X(CloudBusy, "Bitte warten …", "Please wait …") \
    X(CloudHelp, "◀▶ Anbieter · A Auswählen · B Zurück", "◀▶ Provider · A Select · B Back") \
    X(CloudCodeTitle, "Mit Google anmelden", "Sign In with Google") \
    X(CloudCodeWaiting, "Anmeldecode wird angefordert …", "Requesting sign-in code …") \
    X(CloudCodeStep1, "Öffne auf Smartphone oder PC:", "On your phone or PC, open:") \
    X(CloudCodeStep2, "und gib diesen Code ein:", "and enter this code:") \
    X(CloudCodeRemaining, "Noch %s gültig", "Valid for %s") \
    X(CloudCodeHelp, "B Abbrechen", "B Cancel") \
    X(CloudSyncTitle, "Cloud-Abgleich – %s", "Cloud Sync – %s") \
    X(CloudSyncChecking, "Spielstand wird mit der Cloud abgeglichen …", "Syncing save data with the cloud …") \
    X(CloudSyncResolving, "Gewählter Spielstand wird übertragen …", "Transferring selected save data …") \
    X(CloudSyncTransferring, "Spielstand wird übertragen …", "Transferring save data …") \
    X(CloudSyncSkip, "B: Ohne Abgleich starten", "B: Launch without syncing") \
    X(CloudConflictTitle, "Spielstand-Konflikt", "Save Conflict") \
    X(CloudConflictText, "Sowohl auf der Wii als auch in der Cloud gibt es Änderungen. Welcher Stand soll gelten?\n%s", \
      "Both the Wii and cloud saves have changed. Which one would you like to use?\n%s") \
    X(CloudKeepWii, "Wii-Stand behalten", "Keep Wii Save") \
    X(CloudTakeCloud, "Cloud-Stand laden", "Use Cloud Save") \
    X(CloudUnknownTime, "unbekannt", "unknown") \
    X(CloudLinkedMsg, "Erfolgreich angemeldet", "Signed in") \
    X(CloudLinkDenied, "Anmeldung abgelehnt", "Sign-in denied") \
    X(CloudLinkExpired, "Code abgelaufen", "Code expired") \
    X(CloudLinkFailed, "Anmeldung fehlgeschlagen", "Sign-in failed") \
    X(CloudLinkOffline, "Keine Netzwerkverbindung", "No network connection") \
    X(CheatsNoFile, "Noch keine Codeliste vorhanden. Mit + oder R herunterladen.", "No code list yet. Press + or R to download.") \
    X(CheatsLoading, "Codeliste wird geladen …", "Downloading code list …") \
    X(CheatsNoCodes, "Keine Codes für dieses Spiel gefunden", "No codes found for this game") \
    X(CheatsNetError, "Codeliste konnte nicht geladen werden", "Could not download code list") \
    X(CheatsNoSource, "Keine Codequelle verfügbar (HTTPS erforderlich)", "No code source available (HTTPS required)") \
    X(CheatsReadOnly, "Datenordner ist schreibgeschützt", "Data folder is read-only") \
    X(CheatsWiiUnavailable, "Wii-Cheats sind in dieser Version nicht verfügbar", "Wii cheats are not available in this version") \
    X(CheatsOverwrite, "Vorhandene Codeliste ersetzen? A Ja · B Nein", "Replace the existing code list? A Yes · B No") \
    X(CheatsUnselectable, "nicht auswählbar", "not selectable") \
    X(CheatsHelp, "A An/Aus · ◀▶ Seite · +/R Codes laden · B Speichern", "A Toggle · ◀▶ Page · +/R Download · B Save") \
    X(ValGame, "Spiel", "Game") \
    X(ValSystem, "System", "System") \
    X(ValNoChange, "Unverändert", "No change") \
    X(ValNormal, "Normal", "Normal") \
    X(ValMore, "Mehr", "More") \
    X(ValAll, "Alle", "All") \
    X(ValOffExt, "Aus (erweitert)", "Off (extended)") \
    X(ValLow, "Niedrig", "Low") \
    X(ValMedium, "Mittel", "Medium") \
    X(ValHigh, "Hoch", "High") \
    X(ValNoSsl, "Ohne SSL", "No SSL") \
    X(ValNone, "Keine", "None") \
    X(ValEmulated, "Emuliert", "Emulated") \
    X(ValEmulatedMulti, "Emuliert (mehrere)", "Emulated (multi)") \
    X(ValReal, "Echt", "Real") \
    X(ValLangJa, "Japanisch", "Japanese") \
    X(ValLangFr, "Französisch", "French") \
    X(ValLangEs, "Spanisch", "Spanish") \
    X(ValLangIt, "Italienisch", "Italian") \
    X(ValLangNl, "Niederländisch", "Dutch") \
    X(ValLangZhS, "Chinesisch (vereinfacht)", "Chinese (simplified)") \
    X(ValLangZhT, "Chinesisch (traditionell)", "Chinese (traditional)") \
    X(ValLangKo, "Koreanisch", "Korean") \
    X(ValLangEn, "Englisch", "English") \
    X(ValLangDe, "Deutsch", "German") \
    X(EmuCheckUpdates, "Nach Updates suchen", "Check for Updates") \
    X(EmuInstallAll, "Alle installieren", "Install All") \
    X(EmuUpdateAll, "Alle aktualisieren", "Update All") \
    X(EmuNotInstalled, "nicht installiert", "not installed") \
    X(EmuCurrent, "aktuell", "up to date") \
    X(EmuUpdateAvailable, "Update verfügbar", "update available") \
    X(EmuUnknownVersion, "Version unbekannt", "unknown version") \
    X(EmuNotInRepo, "nicht im Katalog", "not in catalog") \
    X(EmuListLoading, "Suche nach Updates …", "Checking for updates …") \
    X(EmuListFailed, "Liste konnte nicht geladen werden – WLAN prüfen", "Could not load list – check Wi-Fi") \
    X(EmuListHint, "Wähle Nach Updates suchen, um verfügbare Emulatoren zu prüfen.", "Select Check for Updates to see available emulators.") \
    X(EmuStepDownload, "Lade %s …", "Downloading %s …") \
    X(EmuStepVerify, "Prüfe %s …", "Verifying %s …") \
    X(EmuStepExtract, "Entpacke %s …", "Extracting %s …") \
    X(EmuStepMove, "Installiere %s …", "Installing %s …") \
    X(EmuErrNoSpace, "Zu wenig freier Speicher auf der SD-Karte", "Not enough free space on SD card") \
    X(EmuErrDownload, "Download fehlgeschlagen", "Download failed") \
    X(EmuErrBadSize, "Download unvollständig", "Download incomplete") \
    X(EmuErrBadZip, "Paket ist beschädigt", "Package is corrupted") \
    X(EmuErrWrite, "Schreiben auf die SD-Karte fehlgeschlagen", "Failed to write to SD card") \
    X(EmuErrCancelled, "Abgebrochen", "Cancelled") \
    X(EmuHelp, "A Installieren / Aktualisieren · B Zurück", "A Install / Update · B Back") \
    X(EmuBusyHelp, "B Abbrechen", "B Cancel") \
    X(Wifi, "WLAN", "Wi-Fi") \
    X(WifiConnected, "Verbunden", "Connected") \
    X(WifiLimited, "Eingeschränkt: Router antwortet nicht", "Limited: router not responding") \
    X(WifiConnecting, "Verbinde …", "Connecting …") \
    X(WifiDisconnected, "Nicht verbunden", "Not connected") \
    X(WifiLineState, "Status: %s", "Status: %s") \
    X(WifiLineIp, "IP-Adresse: %s", "IP address: %s") \
    X(WifiLineMask, "Subnetzmaske: %s", "Subnet mask: %s") \
    X(WifiLineGateway, "Router: %s", "Router: %s") \
    X(WifiLineRouterMs, "Router-Antwort: %d ms", "Router reply: %d ms") \
    X(WifiLineRouterNone, "Router-Antwort: keine", "Router reply: none") \
    X(WifiLineMac, "MAC-Adresse: %s", "MAC address: %s") \
    X(WifiLineCode, "Letzter Fehlercode: %d", "Last error code: %d") \
    X(WifiLineFails, "Fehlversuche in Folge: %u", "Consecutive failures: %u") \
    X(WifiLineSince, "Verbunden seit: %s", "Connected for: %s") \
    X(WifiLineChecked, "Letzte Prüfung: vor %u s", "Last check: %u s ago") \
    X(WifiLineNotChecked, "Letzte Prüfung: noch keine", "Last check: none yet") \
    X(WifiLineReconnects, "Neuverbindungen: %u", "Reconnects: %u") \
    X(WifiTips, "Tipps:", "Tips:") \
    X(WifiTip1, " · Router: WPA2-AES statt WPA3 oder WPA2/WPA3-Mischbetrieb", \
      " · Router: WPA2-AES instead of WPA3 or WPA2/WPA3 mixed mode") \
    X(WifiTip2, " · Eigenes 2,4-GHz-Netz mit eigenem Namen (kein Band-Steering)", \
      " · Separate 2.4 GHz network with its own name (no band steering)") \
    X(WifiTip3, " · PMF / 802.11w deaktivieren oder auf optional stellen", " · Set PMF / 802.11w to off or optional") \
    X(WifiTip4, " · Fester Kanal 1, 6 oder 11", " · Fixed channel 1, 6, or 11") \
    X(WifiTip5, " · Feste IP-Adresse in den Wii-Einstellungen", " · Static IP address in Wii settings") \
    X(WifiTip6, " · Wii kurz stromlos machen, Standby/WiiConnect24 ausschalten", \
      " · Power-cycle the Wii fully, disable Standby/WiiConnect24") \
    X(WifiHelp, "▲▼ Blättern · A Neu verbinden · B Zurück", "▲▼ Scroll · A Reconnect · B Back") \
    X(WifiBusyHelp, "Verbinde neu … · B Zurück", "Reconnecting … · B Back") \
    X(WifiToastFailed, "Keine WLAN-Verbindung (Code %d) – erneuter Versuch …", \
      "No Wi-Fi connection (code %d) – retrying …") \
    X(WifiToastLost, "WLAN-Verbindung unterbrochen – verbinde neu …", "Wi-Fi connection lost – reconnecting …") \
    X(WifiToastRestored, "WLAN verbunden", "Wi-Fi connected") \
    X(WifiToastLimited, "WLAN eingeschränkt: Router antwortet nicht", "Wi-Fi limited: router not responding") \
    X(About, "Über Rivo", "About Rivo") \
    X(SelfUpdate, "Nach Update suchen", "Check for Update") \
    X(RestartSelf, "Rivo neu starten", "Restart Rivo") \
    X(UpdateTitle, "System-Update", "Software Update") \
    X(UpdateChecking, "Suche nach Updates …", "Checking for updates …") \
    X(UpdateProgress, "Update wird heruntergeladen … %u %%", "Downloading update … %u %%") \
    X(UpdateVerifying, "Update wird überprüft …", "Verifying update …") \
    X(UpdateExtracting, "Update wird entpackt … %u %%", "Extracting update … %u %%") \
    X(UpdateInstalling, "Update wird installiert … %u %%", "Installing update … %u %%") \
    X(UpdateWaitHint, "Bitte warten und die Wii nicht ausschalten.", "Please wait and do not power off your Wii.") \
    X(UpdateCurrent, "Rivo ist auf dem neuesten Stand (Version %s).", "Rivo is up to date (version %s).") \
    X(UpdateInstalled, "Version %s wurde installiert.\nDrücke OK, um Rivo neu zu starten.", \
      "Version %s has been installed.\nPress OK to restart Rivo.") \
    X(UpdateNoManifest, "Update-Server nicht erreichbar.\nBitte prüfe deine Netzwerkverbindung.", \
      "Unable to reach the update server.\nPlease check your network connection.") \
    X(UpdateFailed, "Update fehlgeschlagen (%s).\nDeine bisherige Version bleibt unverändert.", \
      "Update failed (%s).\nYour current version remains unchanged.") \
    X(UpdateBusy, "Es läuft bereits ein anderer Download.", "Another download is already in progress.") \
    X(AboutHttps, "HTTPS: %s", "HTTPS: %s") \
    X(AboutGpl, "Freie Software unter der GNU GPL v3 oder neuer, ohne Gewährleistung.", \
      "Free software under the GNU GPL v3 or later, without warranty.") \
    X(AboutSource, "Quellcode: Git-Tag des Releases · Lizenzen: apps/rivo/THIRD_PARTY.txt", \
      "Source code: release Git tag · Licenses: apps/rivo/THIRD_PARTY.txt") \
    X(AboutComponents, "Enthaltene Komponenten", "Included Components") \
    X(AboutHelp, "▲▼ Blättern · B Zurück", "▲▼ Scroll · B Back") \
    X(SysInfo, "Systeminfo", "System Info") \
    X(SysInfoHelp, "▲▼ Blättern · A Als Datei speichern · B Zurück", "▲▼ Scroll · A Save to File · B Back") \
    X(SysInfoSaved, "Gespeichert unter: %s", "Saved to: %s") \
    X(SysInfoSaveFailed, "Speichern fehlgeschlagen", "Failed to save") \
    X(Setup, "Einrichtungsassistent", "Setup Wizard") \
    X(SetupStepOf, "Einrichtung (%d/%d)", "Setup (%d/%d)") \
    X(SetupLanguage, "Sprache", "Language") \
    X(SetupLanguageText, "In welcher Sprache möchtest du Rivo verwenden?", "Which language would you like to use for Rivo?") \
    X(SetupSources, "Spielelaufwerke", "Game Drives") \
    X(SetupSourcesText, "Auf diesen Laufwerken wird nach Spielen gesucht. Aktiv ab dem nächsten Start.", \
      "These drives will be scanned for games. Takes effect on next launch.") \
    X(SetupCios, "cIOS für Wii-Spiele", "cIOS for Wii Games") \
    X(SetupCiosText, "Im Automatikmodus wird das passende d2x-cIOS selbst gewählt.", "Automatic mode selects the best matching d2x cIOS.") \
    X(SetupEmulators, "Emulatoren", "Emulators") \
    X(SetupEmulatorsText, "Erkannte Emulatoren. Fehlende lassen sich bequem online nachinstallieren.", \
      "Detected emulators. Missing ones can be installed online.") \
    X(SetupNetwork, "Netzwerk", "Network") \
    X(SetupNetworkText, "Verbindungstest zur Cover-Quelle.", "Connection test to the cover server.") \
    X(SetupNetRunning, "Verbindung wird geprüft …", "Testing connection …") \
    X(SetupNetOk, "Cover-Quelle erreichbar", "Cover server reachable") \
    X(SetupNetOkTime, "Cover-Quelle erreichbar, Uhrzeit synchronisiert", "Cover server reachable, clock synced") \
    X(SetupNetFail, "Keine Verbindung (kann später in den Einstellungen wiederholt werden)", \
      "No connection (you can retry later in Settings)") \
    X(SetupDone, "Einrichtung abgeschlossen", "All Set") \
    X(SetupDoneText, "Mit A wird config.ini gespeichert. Eine vorhandene Datei bleibt als .bak erhalten.", \
      "Press A to save config.ini. Any existing file is kept as .bak.") \
    X(SetupSuggested, "Empfohlen", "Recommended") \
    X(SetupHelp, "▲▼ Wählen · A Übernehmen · B Überspringen · - Zurück · Home Abbrechen", \
      "▲▼ Select · A Accept · B Skip · - Back · Home Cancel") \
    X(SetupSaved, "Einrichtung gespeichert", "Setup saved") \
    X(SetupSaveFailed, "Einrichtung konnte nicht gespeichert werden", "Could not save setup") \
    X(NetErrNone, "Kein Fehler", "No error") \
    X(NetErrDns, "Server nicht gefunden (DNS)", "Server not found (DNS)") \
    X(NetErrConnect, "Verbindung zum Server fehlgeschlagen", "Could not connect to server") \
    X(NetErrTimeout, "Zeitüberschreitung der Verbindung", "Connection timed out") \
    X(NetErrCert, "Serverzertifikat ist ungültig", "Server certificate is invalid") \
    X(NetErrClock, "Wii-Uhrzeit falsch – Zertifikat nicht prüfbar", "Wii clock is wrong – cannot verify certificate") \
    X(NetErrHandshake, "Sichere Verbindung fehlgeschlagen", "Secure connection failed") \
    X(NetErrNoMem, "Nicht genügend Speicher für die Verbindung", "Not enough memory for connection") \
    X(NetErrTlsMissing, "HTTPS ist in dieser Version nicht enthalten", "HTTPS is not included in this build") \
    X(NetErrHttp, "Server meldet einen Fehler", "Server returned an error") \
    X(NetErrOther, "Netzwerkfehler", "Network error") \
    X(Disc, "Disc", "Disc") \
    X(ReadDisc, "Disc einlesen", "Read Disc") \
    X(ReadingDisc, "Disc wird eingelesen …", "Reading disc …") \
    X(DiscUnreadable, "Disc nicht lesbar", "Disc unreadable") \
    X(NoDisc, "Keine Disc eingelegt", "No disc inserted") \
    X(DiscChanged, "Andere Disc eingelegt.\nIm Laufwerk liegt eine neue Disc (%s). Die Liste wurde aktualisiert.", \
      "Different disc inserted.\nA new disc (%s) is in the drive. Your library has been updated.") \
    X(DiscUnreadableErr, "Disc konnte nicht gelesen werden.\nBitte prüfe, ob die Disc sauber und korrekt eingelegt ist.", \
      "Unable to read disc.\nPlease check that the disc is clean and inserted properly.") \
    X(GcDiscUnsupported, \
      "GameCube-Disc nicht unterstützt.\nDieses Laufwerk (vWii / ohne GameCube-Anschlüsse) liest keine GameCube-Discs.", \
      "GameCube disc not supported.\nThis drive (vWii / no GameCube ports) cannot read GameCube discs.") \
    X(Channels, "Kanäle", "Channels") \
    X(OptSave, "Spielstände", "Save Data") \
    X(OptVcBoot, "VC-Startmodus", "VC Boot Mode") \
    X(ValVcBooter, "Booter (Video-Patch)", "Booter (video patch)") \
    X(ValVcDirect, "Direkt (System-IOS)", "Direct (System IOS)") \
    X(NoEmuNand, \
      "Kein EmuNAND eingerichtet.\nBitte [emunand] path in config.ini setzen und prüfen, ob der Ordner existiert.", \
      "No EmuNAND configured.\nSet [emunand] path in config.ini and verify that the folder exists.") \
    X(EmuNandNeedsD2x, "d2x-cIOS erforderlich.\nFür EmuNAND wird ein d2x-cIOS benötigt (z. B. in Slot 249).", \
      "d2x cIOS required.\nEmuNAND requires a d2x cIOS (e.g. in slot 249).") \
    X(EmuNandNeedsFat, \
      "EmuNAND benötigt FAT32.\nDas EmuNAND muss auf SD oder einer primären FAT32-Partition liegen (%s).", \
      "EmuNAND requires FAT32.\nEmuNAND must be stored on SD or a primary FAT32 partition (%s).") \
    X(OptNotOnVWii, "Auf vWii nicht verfügbar", "Not available on vWii") \
    X(OptionsHelpVWii, "◀▶ Ändern · B Speichern · vWii: Wiimote + Classic / HID-Controller", \
      "◀▶ Change · B Save · vWii: Wiimote + Classic / HID controller") \
    X(WiiloadSetting, "Fernstart (wiiload)", "Remote Load (wiiload)") \
    X(WiiloadOff, "Aus", "Off") \
    X(WiiloadConfirm, "Bestätigen", "Confirm") \
    X(WiiloadAuto, "Automatisch", "Auto") \
    X(WiiloadTitle, "Eingehende App (wiiload)", "Incoming App (wiiload)") \
    X(WiiloadFrom, "Absender: %s", "From: %s") \
    X(WiiloadFile, "Datei: %s (%s, %u KB)", "File: %s (%s, %u KB)") \
    X(WiiloadTarget, "Ziel: sd:/apps/%s/", "Target: sd:/apps/%s/") \
    X(WiiloadArgs, "Argumente: %s", "Args: %s") \
    X(WiiloadBtnRun, "Starten", "Launch") \
    X(WiiloadBtnTrust, "Immer vertrauen", "Trust Sender") \
    X(WiiloadBtnDecline, "Ablehnen", "Decline") \
    X(WiiloadHelp, "◀▶ Auswählen · A Bestätigen · B Ablehnen", "◀▶ Select · A Confirm · B Decline") \
    X(TransferSetting, "Dateiübertragung (FTP)", "File Transfer (FTP)") \
    X(TransferTitle, "Dateiübertragung (FTP)", "File Transfer (FTP)") \
    X(TransferAddress, "Adresse: %s", "Address: %s") \
    X(TransferUserPin, "Benutzer: %s · PIN: %s", "User: %s · PIN: %s") \
    X(TransferUserCustom, "Benutzer: %s · eigenes Passwort", "User: %s · custom password") \
    X(TransferMounts, "Laufwerke: %s", "Drives: %s") \
    X(TransferIdle, "Warte auf FTP-Verbindung (Passivmodus) …", "Waiting for FTP connection (passive mode) …") \
    X(TransferConnected, "Verbunden mit: %s", "Connected to: %s") \
    X(TransferActive, "%s: %s (%u KB)", "%s: %s (%u KB)") \
    X(TransferNoNet, "Keine Netzwerkverbindung verfügbar.", "No network connection available.") \
    X(TransferHelp, "B Beenden", "B Stop & Close") \
    X(RemoteSetting, "Fernsteuerung (Port 4300)", "Remote Control (Port 4300)") \
    X(WadManagerSetting, "WAD-Manager", "WAD Manager") \
    X(WadTitle, "WAD-Manager", "WAD Manager") \
    X(WadTargetEmu, "Ziel: EmuNAND", "Target: EmuNAND") \
    X(WadTargetSys, "Ziel: SysNAND", "Target: SysNAND") \
    X(WadTabInstall, "Installieren (.wad)", "Install (.wad)") \
    X(WadTabInstalled, "Installierte Titel", "Installed Titles") \
    X(WadEmptyFiles, "Keine .wad-Dateien in sd:/wad oder usb:/wad gefunden.", "No .wad files found in sd:/wad or usb:/wad.") \
    X(WadEmptyTitles, "Keine verwaltbaren Titel auf diesem Ziel gefunden.", "No manageable titles found on this target.") \
    X(WadEmuNotConfigured, "EmuNAND ist nicht eingerichtet ([emunand] path).", "EmuNAND is not configured ([emunand] path).") \
    X(WadHelp, "▲▼ Wählen · ◀▶ Modus · 1 Ziel · 2 NAND-Backup · A Aktion · B Zurück", "▲▼ Select · ◀▶ Mode · 1 Target · 2 NAND Backup · A Action · B Back") \
    X(WadBusy, "Bitte warten – Konsole nicht ausschalten …", "Please wait – do not power off …") \
    X(WadConfirmInstallTitle, "WAD installieren", "Install WAD") \
    X(WadConfirmUninstallTitle, "Titel deinstallieren", "Uninstall Title") \
    X(WadBtnInstall, "Installieren", "Install") \
    X(WadBtnUninstall, "Deinstallieren", "Uninstall") \
    X(WadWarnSysNand, "Warnung (SysNAND): Nur mit vorhandenem BootMii-NAND-Backup fortfahren!", "SysNAND Warning: Only continue with a BootMii NAND backup!") \
    X(WadWarnCios, "WARNUNG cIOS-Slot %u: Ein falsches cIOS (Wii/vWii) kann Probleme verursachen!", "WARNING cIOS slot %u: A wrong cIOS (Wii/vWii) may cause issues!") \
    X(WadBlockedTitle, "WAD blockiert (Brick-Schutz)", "WAD Blocked (Brick Protection)") \
    X(WadInstallOk, "Installiert: %s", "Installed: %s") \
    X(WadUninstallOk, "Deinstalliert: %s", "Uninstalled: %s") \
    X(WadBackupConfirmTitle, "NAND-Backup erstellen", "Create NAND Backup") \
    X(WadBackupConfirmText, "Sichert alle NAND-Dateien nach %s (EmuNAND-kompatibel).\nFür vollständigen Brick-Schutz bleibt BootMii zusätzlich empfohlen.", \
      "Dumps all NAND files to %s (EmuNAND-compatible).\nBootMii is still recommended for low-level brick recovery.") \
    X(WadBtnBackup, "Backup starten", "Start Backup") \
    X(WadBackupOk, "NAND-Backup fertig: %u Dateien → %s", "NAND backup complete: %u files → %s") \
    X(WadActionFailed, "Fehlgeschlagen: %s", "Failed: %s") \
    X(ReturnToRivo, "Rivo", "Rivo") \
    X(HomebrewAppsSetting, "Homebrew-Apps", "Homebrew Apps") \
    X(HomebrewTitle, "Homebrew-Apps", "Homebrew Apps") \
    X(HomebrewEmpty, "Keine weiteren Homebrew-Apps in sd:/apps oder usb:/apps gefunden.", \
      "No other homebrew apps found in sd:/apps or usb:/apps.") \
    X(HomebrewHelp, "▲▼ Auswählen · A Optionen · B Zurück", "▲▼ Select · A Options · B Back") \
    X(HomebrewLaunchFailed, "Homebrew-Start fehlgeschlagen: %s", "Homebrew launch failed: %s") \
    X(HomebrewBy, "von %s", "by %s") \
    X(HomebrewActionLaunch, "Starten", "Launch") \
    X(HomebrewActionUninstall, "Deinstallieren", "Uninstall") \
    X(HomebrewConfirmTitle, "App deinstallieren?", "Uninstall app?") \
    X(HomebrewConfirmBody, "\"%s\" dauerhaft löschen? Der Ordner %s wird entfernt.", \
      "Permanently delete \"%s\"? The folder %s will be removed.") \
    X(HomebrewUninstallFailed, "Deinstallation fehlgeschlagen: %s", "Uninstall failed: %s") \
    X(HomebrewUninstalled, "\"%s\" deinstalliert.", "Uninstalled \"%s\".") \
    X(PriiloaderMigrateTitle, "Priiloader aktualisieren", "Update Priiloader") \
    X(PriiloaderMigrateBody, \
      "Im Priiloader ist noch eine alte Rivo-Datei statt des Forwarders installiert.\n" \
      "Jetzt auf den Forwarder umstellen, damit Updates nach dem Neustart aktiv bleiben?", \
      "Priiloader still has an old Rivo DOL installed instead of the forwarder.\n" \
      "Switch to the forwarder now so updates persist across reboots?") \
    X(PriiloaderMigrateBtn, "Aktualisieren", "Update") \
    X(PriiloaderMigrateOk, "Priiloader auf Forwarder umgestellt.", "Priiloader updated to forwarder.") \
    X(PriiloaderMigrateFail, "Priiloader konnte nicht aktualisiert werden.", "Could not update Priiloader.") \
    X(GridView, "Ansicht", "View Mode") \
    X(GridViewCompact, "Kompakt", "Compact") \
    X(GridViewNormal, "Normal", "Normal") \
    X(GridViewLarge, "Groß", "Large") \
    X(GridViewList, "Liste", "List") \
    X(ShowHidden, "Versteckte Spiele zeigen", "Show Hidden Games") \
    X(HideGame, "Ausblenden", "Hide") \
    X(UnhideGame, "Einblenden", "Unhide") \
    X(GameHiddenToast, "Spiel ausgeblendet", "Game hidden") \
    X(GameUnhiddenToast, "Spiel wieder eingeblendet", "Game unhidden") \
    X(HiddenTag, "Versteckt", "Hidden") \
    X(NewCategory, "+ Neue Kategorie", "+ New Category") \
    X(NewCategoryHint, "Kategoriename eingeben …", "Enter category name …") \
    X(CategoryCreated, "Kategorie erstellt", "Category created") \
    X(CategoryCreateFail, "Kategorie konnte nicht erstellt werden", "Could not create category") \
    X(RandomGame, "Zufall", "Random") \
    X(DeleteGame, "Löschen", "Delete") \
    X(DeleteGameTitle, "Spiel löschen?", "Delete Game?") \
    X(DeleteGameBody, "Spieldatei dauerhaft von SD/USB entfernen?\n%s", "Permanently remove game file from SD/USB?\n%s") \
    X(DeleteGameDone, "Spiel gelöscht", "Game deleted") \
    X(DeleteGameFail, "Spiel konnte nicht gelöscht werden", "Could not delete game")
// clang-format on

namespace nl::ui {

enum class Str : u16 {
#define NL_STR_ENUM(id, de, en) id,
    NL_STRINGS(NL_STR_ENUM)
#undef NL_STR_ENUM
        Count
};

enum class Lang : u8 { De, En };

const char* tr(Str s);  // Text in der aktiven Sprache, nie nullptr
void setLanguage(Lang l);
Lang language();
Lang resolveLanguage(Config::Language setting, bool systemGerman);
const char* langKey(Lang l);           // "de" / "en"
const char* weekdayName(int weekday0Mon);  // 0 = Montag
const char* monthName(int month1);         // 1 = Januar
Str netErrorText(NetError e);              // Klartext je Netzfehler (M11)
const char* genreLabel(u8 genre);          // Index in kGenres (M17); unbekannt → "Sonstiges"
const char* consoleLabel(Console c);       // lokalisierte Konsolenbezeichnung (Kanäle DE/EN)
// Text des Cover-Dialogs; bei failed > 0 und bekannter Ursache folgt der Klartext dazu in einer zweiten Zeile.
std::string coversSummaryText(u32 ok, u32 missing, u32 failed, NetError lastError);

}  // namespace nl::ui
