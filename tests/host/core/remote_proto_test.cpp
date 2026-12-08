#include "core/remote_proto.hpp"
#include <doctest/doctest.h>
#include <string>
#include <vector>
using namespace nl;

TEST_CASE("parseRemoteLine: einfache Befehle ohne Argumente, Groß/klein egal, CR am Ende") {
    CHECK(parseRemoteLine("HELLO").value().cmd == RemoteCmd::Hello);
    CHECK(parseRemoteLine("log\r").value().cmd == RemoteCmd::Log);
    CHECK(parseRemoteLine("Shot").value().cmd == RemoteCmd::Shot);
    CHECK(parseRemoteLine("STATE").value().cmd == RemoteCmd::State);
    CHECK(parseRemoteLine("GAMES").value().cmd == RemoteCmd::Games);
    CHECK(parseRemoteLine("RESTART").value().cmd == RemoteCmd::Restart);
    CHECK(parseRemoteLine("EXIT").value().cmd == RemoteCmd::Exit);
    CHECK_FALSE(parseRemoteLine("").isOk());
    CHECK_FALSE(parseRemoteLine("FORMAT sd:").isOk());
}

TEST_CASE("parseRemoteLine: KEY mit Tasten und optionaler Dauer in Frames") {
    const auto k = parseRemoteLine("KEY a");
    REQUIRE(k.isOk());
    CHECK(k.value().cmd == RemoteCmd::Key);
    CHECK(k.value().buttons == RawButtons::A);
    CHECK(k.value().frames == kRemoteDefaultKeyFrames);

    const auto combo = parseRemoteLine("KEY one,two 30");
    REQUIRE(combo.isOk());
    CHECK(combo.value().buttons == (RawButtons::One | RawButtons::Two));
    CHECK(combo.value().frames == 30);

    CHECK_FALSE(parseRemoteLine("KEY").isOk());
    CHECK_FALSE(parseRemoteLine("KEY turbo").isOk());
    CHECK_FALSE(parseRemoteLine("KEY a 0").isOk());
    CHECK_FALSE(parseRemoteLine("KEY a 100000").isOk());  // höchstens kRemoteMaxKeyFrames
}

TEST_CASE("parseRemoteButtons: alle Namen der Wiimote und des GC-Pads") {
    CHECK(parseRemoteButtons("up,down,left,right").value() ==
          (RawButtons::DUp | RawButtons::DDown | RawButtons::DLeft | RawButtons::DRight));
    CHECK(parseRemoteButtons("minus,plus,home,b").value() ==
          (RawButtons::Minus | RawButtons::Plus | RawButtons::HomeBtn | RawButtons::B));
    CHECK(parseRemoteButtons("gc_a,gc_start,gc_z,gc_r").value() ==
          (RawButtons::GcA | RawButtons::GcStart | RawButtons::GcZ | RawButtons::GcR));
    CHECK_FALSE(parseRemoteButtons("").has_value());
    CHECK_FALSE(parseRemoteButtons("a,,b").has_value());
}

TEST_CASE("parseRemoteLine: LAUNCH nimmt den Rest der Zeile als Spielschlüssel (mit Leerzeichen)") {
    const auto l = parseRemoteLine("LAUNCH nes:Super Mario Bros. (Europe)");
    REQUIRE(l.isOk());
    CHECK(l.value().cmd == RemoteCmd::Launch);
    CHECK(l.value().text == "nes:Super Mario Bros. (Europe)");
    CHECK_FALSE(parseRemoteLine("LAUNCH").isOk());
}

TEST_CASE("parseRemoteLine: PUT <größe> <crc32-hex> <pfad>") {
    const auto p = parseRemoteLine("PUT 1024 deadbeef sd:/apps/newlauncher/boot.dol");
    REQUIRE(p.isOk());
    CHECK(p.value().cmd == RemoteCmd::Put);
    CHECK(p.value().size == 1024);
    CHECK(p.value().crc == 0xdeadbeefu);
    CHECK(p.value().text == "sd:/apps/newlauncher/boot.dol");
    CHECK_FALSE(parseRemoteLine("PUT 1024 deadbeef").isOk());
    CHECK_FALSE(parseRemoteLine("PUT x deadbeef sd:/a").isOk());
    CHECK_FALSE(parseRemoteLine("PUT 10 xyz sd:/a").isOk());
    CHECK_FALSE(parseRemoteLine("PUT 0 0 sd:/apps/newlauncher/a").isOk());
    CHECK_FALSE(parseRemoteLine("PUT 99999999 0 sd:/apps/newlauncher/a").isOk());  // über kRemoteMaxPut
}

TEST_CASE("remotePutAllowed: nur unter apps/newlauncher und dem Datenordner, ohne ..") {
    CHECK(remotePutAllowed("sd:/apps/newlauncher/boot.dol", "sd:/newlauncher"));
    CHECK(remotePutAllowed("sd:/apps/newlauncher/meta.xml", "sd:/newlauncher"));
    CHECK(remotePutAllowed("sd:/newlauncher/config.ini", "sd:/newlauncher"));
    CHECK(remotePutAllowed("usb:/newlauncher/themes/x.ini", "usb:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/apps/newlauncher/", "sd:/newlauncher"));          // kein Dateiname
    CHECK_FALSE(remotePutAllowed("sd:/apps/newlauncherx/boot.dol", "sd:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/apps/newlauncher/../fceugx/boot.dol", "sd:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/newlauncher/../SYSCONF", "sd:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/bootmii/armboot.bin", "sd:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/newlauncher/a\\b", "sd:/newlauncher"));
    CHECK_FALSE(remotePutAllowed("sd:/newlauncher/x.ini", ""));                         // ohne Datenordner nur apps/
}

TEST_CASE("remoteReplyHeader: OK/ERR mit Länge und Info in einer Zeile") {
    CHECK(remoteReplyHeader(true, 0, "") == "OK 0\n");
    CHECK(remoteReplyHeader(true, 12, "640 480") == "OK 12 640 480\n");
    CHECK(remoteReplyHeader(false, 0, "nicht\nerlaubt") == "ERR 0 nicht erlaubt\n");
}

TEST_CASE("hasRemoteFlag: --remote an jeder Stelle, auch argv[0] (wiiload schickt keinen Dateinamen mit)") {
    const char* withFlag[] = {"sd:/apps/newlauncher/boot.dol", "--remote"};
    const char* wiiload[] = {"--remote"};
    const char* other[] = {"sd:/apps/newlauncher/boot.dol", "--remotex"};
    CHECK(hasRemoteFlag(2, withFlag));
    CHECK(hasRemoteFlag(1, wiiload));
    CHECK_FALSE(hasRemoteFlag(2, other));
    CHECK_FALSE(hasRemoteFlag(0, nullptr));
}

TEST_CASE("parseRemoteLine: WAD management commands") {
    CHECK(parseRemoteLine("WAD_FILES").value().cmd == RemoteCmd::WadFiles);
    CHECK(parseRemoteLine("WAD_STATUS").value().cmd == RemoteCmd::WadStatus);

    const auto insp = parseRemoteLine("WAD_INSPECT sd:/wad/My Game.wad");
    REQUIRE(insp.isOk());
    CHECK(insp.value().cmd == RemoteCmd::WadInspect);
    CHECK(insp.value().text == "sd:/wad/My Game.wad");

    const auto titles = parseRemoteLine("WAD_TITLES sysnand");
    REQUIRE(titles.isOk());
    CHECK(titles.value().cmd == RemoteCmd::WadTitles);
    CHECK(titles.value().wadTarget == WadTarget::SysNand);
    CHECK_FALSE(parseRemoteLine("WAD_TITLES bogus").isOk());

    const auto wput = parseRemoteLine("WAD_PUT 20000000 1234abcd sd:/wad/big.wad");
    REQUIRE(wput.isOk());
    CHECK(wput.value().cmd == RemoteCmd::WadPut);
    CHECK(wput.value().size == 20000000u);
    CHECK(wput.value().crc == 0x1234abcdu);
    CHECK(wput.value().text == "sd:/wad/big.wad");
    CHECK_FALSE(parseRemoteLine("WAD_PUT 70000000 0 sd:/wad/too_big.wad").isOk());

    const auto inst = parseRemoteLine("WAD_INSTALL emunand sd:/wad/Super Mario.wad");
    REQUIRE(inst.isOk());
    CHECK(inst.value().cmd == RemoteCmd::WadInstall);
    CHECK(inst.value().wadTarget == WadTarget::EmuNand);
    CHECK_FALSE(inst.value().forceCios);
    CHECK(inst.value().text == "sd:/wad/Super Mario.wad");

    const auto instCios = parseRemoteLine("WAD_INSTALL sysnand FORCE_CIOS sd:/wad/d2x249.wad");
    REQUIRE(instCios.isOk());
    CHECK(instCios.value().wadTarget == WadTarget::SysNand);
    CHECK(instCios.value().forceCios);
    CHECK(instCios.value().text == "sd:/wad/d2x249.wad");

    const auto uninst = parseRemoteLine("WAD_UNINSTALL sysnand 00010001554e4c41 --force-cios");
    REQUIRE(uninst.isOk());
    CHECK(uninst.value().cmd == RemoteCmd::WadUninstall);
    CHECK(uninst.value().wadTarget == WadTarget::SysNand);
    CHECK(uninst.value().text == "00010001554e4c41");
    CHECK(uninst.value().forceCios);
    CHECK_FALSE(parseRemoteLine("WAD_UNINSTALL sysnand short").isOk());

    const auto nbDefault = parseRemoteLine("NAND_BACKUP");
    REQUIRE(nbDefault.isOk());
    CHECK(nbDefault.value().cmd == RemoteCmd::NandBackup);
    CHECK(nbDefault.value().text.empty());

    const auto nbCustom = parseRemoteLine("NAND_BACKUP sd:/nand-backups/my_backup");
    REQUIRE(nbCustom.isOk());
    CHECK(nbCustom.value().cmd == RemoteCmd::NandBackup);
    CHECK(nbCustom.value().text == "sd:/nand-backups/my_backup");
}

TEST_CASE("remoteWadPutAllowed: restricts streaming WAD uploads to external /wad/*.wad paths") {
    CHECK(remoteWadPutAllowed("sd:/wad/test.wad", "sd:/newlauncher"));
    CHECK(remoteWadPutAllowed("usb:/wad/sub/Game.WAD", "sd:/newlauncher"));
    CHECK(remoteWadPutAllowed("usb2:/wad/x.wad", ""));
    CHECK(remoteWadPutAllowed("sd:/newlauncher/wad/x.wad", "sd:/newlauncher"));
    CHECK_FALSE(remoteWadPutAllowed("nand:/wad/x.wad", "sd:/newlauncher"));
    CHECK_FALSE(remoteWadPutAllowed("sd:/wad/notawad.dol", "sd:/newlauncher"));
    CHECK_FALSE(remoteWadPutAllowed("sd:/wad/../apps/evil.wad", "sd:/newlauncher"));
    CHECK_FALSE(remoteWadPutAllowed("sd:/apps/newlauncher/boot.wad", "sd:/newlauncher"));
    CHECK_FALSE(remoteWadPutAllowed("sd:/wad/a\\b.wad", "sd:/newlauncher"));
}
