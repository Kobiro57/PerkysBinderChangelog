"""Prepare and export a separately named, verified v0.1.4 Voice Hotfix 2 bundle.

Run `prepare` before the final test and build, then `export` after both pass.
The source snapshot is checked again before and after the copy. Existing
Desktop folders, Git history, previous releases, and the GTA installation are
never changed. The publication repository is read only.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT / "build/github-publication/repository"
CHECKPOINT = ROOT / "build/voice-hotfix2-release-source.json"
TEST_LOG = ROOT / "build/revision31-tests.log"
BUILD_LOG = ROOT / "build/revision31-build.log"
ASI = ROOT / "build/Release/NLBinder.asi"
DIRECTORIES = {"browser", "docs", "include", "res", "src", "tests", "third_party", "tools"}
TOP_FILES = {".gitignore", ".gitattributes", "Keybinder.rc", "Keybinder.sln", "Keybinder.vcxproj"}
SCAN_DIRECTORIES = ("browser", "docs", "res", "src", "tests", "tools")
SKIP_PARTS = {".git", ".vs", ".aws", ".agents", ".codex", ".claude", ".idea", "__pycache__",
              "build", "output", "debug", "release", "obj", "cmakefiles", ".venv", "venv"}
SKIP_NAMES = {"keybinder.json", "jobs_data.json", "imgui.ini", "gps.xml", "sprays.xml", ".env",
              ".git-credentials", "credentials", "id_rsa", "id_ed25519", "nul"}
SKIP_SUFFIXES = {".obj", ".pdb", ".ilk", ".exp", ".log", ".pyc", ".suo", ".user", ".o", ".asi", ".exe", ".dll"}
TOKEN = re.compile(rb"(?:ghp_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}|-----BEGIN (?:RSA |OPENSSH )?PRIVATE KEY-----)")
# This already published third-party Linux executable embeds isolated OpenSSL
# PEM header strings, not key material. Exempt only its exact reviewed bytes;
# any change to the executable is scanned normally, as are all other files.
KNOWN_BINARY_MARKERS = {
    "include/plugin-sdk/tools/premake/linux-clang-example/premake5":
        "2921a59e267bce1f3e5208b8e04881c94dc23f4849adf0d830875ded23634b1f",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def allowed(name):
    path = PurePosixPath(name)
    return bool(path.parts) and not path.is_absolute() and ".." not in path.parts and not (
        "\\" in name or ":" in name or any(part.lower() in SKIP_PARTS for part in path.parts[:-1])
        or path.name.lower() in SKIP_NAMES or path.suffix.lower() in SKIP_SUFFIXES)


def is_link(path):
    try:
        attributes = getattr(path.lstat(), "st_file_attributes", 0)
        return path.is_symlink() or bool(attributes & 0x400)  # FILE_ATTRIBUTE_REPARSE_POINT
    except FileNotFoundError:
        return False


def source_for(name):
    # Prior generated comparisons belong to the previously published review
    # history.  The workspace can contain older copies: never replace the
    # published versions with those stale files.  New Voice comparisons are
    # generated independently against the staged index during publication.
    historical = re.fullmatch(r"docs/review/(?:REVISION\d+-DIFFSTAT\.txt|revision\d+-changes\.patch)", name)
    historical = historical or name in {
        "docs/review/DIFFSTAT.txt", "docs/review/first-party-changes.patch",
        "docs/review/SOURCE-COMPARISON.json", "docs/review/DATEIVERGLEICH.md",
        "docs/review/VOICE-CUMULATIVE-DIFFSTAT.txt", "docs/review/voice-cumulative-changes.patch",
        "docs/review/VOICE-SINCE-v0.1.3-DIFFSTAT.txt", "docs/review/voice-since-v0.1.3-changes.patch",
        "docs/review/VOICE-HOTFIX1-CUMULATIVE-DIFFSTAT.txt", "docs/review/voice-hotfix1-cumulative-changes.patch",
        "docs/review/VOICE-HOTFIX1-DIFFSTAT.txt", "docs/review/voice-hotfix1-changes.patch",
    }
    published = REPO / name
    if historical and published.is_file():
        return published
    return ROOT / name


def files_to_include():
    require(REPO.is_dir(), "Die vorhandene Veröffentlichungskopie fehlt")
    raw = subprocess.check_output(["git", "ls-files", "-z"], cwd=REPO)
    names = set()
    for data in raw.split(b"\0"):
        if not data:
            continue
        name = data.decode("utf-8")
        path = PurePosixPath(name)
        if (path.parts[0] in DIRECTORIES or name in TOP_FILES) and allowed(name):
            if source_for(name).is_file():
                names.add(name)
    # New first-party files created after the previous commit have no Git blob
    # yet. Dependency trees use the reviewed tracked list above.
    for directory in SCAN_DIRECTORIES:
        for parent, dirs, filenames in os.walk(ROOT / directory, followlinks=False):
            parent = Path(parent)
            require(not is_link(parent), "Umgeleitetes Quellverzeichnis: " + str(parent))
            dirs[:] = [item for item in dirs if item.lower() not in SKIP_PARTS]
            for item in dirs:
                require(not is_link(parent / item), "Umgeleitetes Quellverzeichnis: " + str(parent / item))
            for item in filenames:
                source = parent / item
                name = source.relative_to(ROOT).as_posix()
                if allowed(name):
                    names.add(name)
    for source in (ROOT / "include").glob("*.h"):
        names.add(source.relative_to(ROOT).as_posix())
    names.update(TOP_FILES)
    required = {"src/Main.cpp", "src/VoiceEngine.cpp", "include/VoiceEngine.h",
                "src/VoiceDispatchFlow.cpp", "src/VoiceDispatchBridge.cpp", "include/VoiceDispatchFlow.h",
                "include/VoiceWantedCatalog.h", "include/VoiceConfirmationLatch.h",
                "include/VoiceRecognitionPolicy.h", "include/VoiceRadioFilter.h", "src/VoiceRadioFilter.cpp",
                "include/VoiceActionPolicy.h",
                "tests/VoiceRadioFilterTests.cpp",
                "tests/VoiceDispatchFlowTests.cpp", "tests/VoiceEngineTests.cpp",
                "src/KeybindManager.cpp", "src/MainWindowUI.cpp", "src/SettingsManager.cpp"}
    require(required <= names, "Voice-Quellen fehlen: " + ", ".join(sorted(required - names)))
    folded = set()
    result = {}
    for name in sorted(names):
        require(allowed(name), "Nicht zulässiger Quellpfad: " + name)
        source = source_for(name)
        require(source.is_file() and not is_link(source) and source.resolve().is_relative_to(ROOT.resolve()),
                "Quelldatei fehlt oder ist umgeleitet: " + name)
        require(name.casefold() not in folded, "Windows-Dateinamenkollision: " + name)
        folded.add(name.casefold())
        require(source.stat().st_size < 90 * 1024 * 1024, "Unerwartet große Quelldatei: " + name)
        if source.stat().st_size < 4 * 1024 * 1024:
            data = source.read_bytes()
            exempt = KNOWN_BINARY_MARKERS.get(name) == hashlib.sha256(data).hexdigest()
            require(exempt or not TOKEN.search(data), "Mögliches Zugangstoken in: " + name)
        result[name] = sha(source)
    return result


def prepare():
    for name in ("docs/NLBinder-0.1.4-VOICE-HOTFIX2-DE.md", "docs/FORUM-CHANGELOG-v0.1.4-VOICE-HOTFIX2.txt"):
        require("ENTWURF-HOTFIX2" not in (ROOT / name).read_text(encoding="utf-8-sig"),
                "Hotfix-Dokumentation vor Abschlussprüfungen fertigstellen: " + name)
    sources = files_to_include()
    proof = {"created_ns": time.time_ns(), "source_count": len(sources), "files": sources}
    CHECKPOINT.parent.mkdir(parents=True, exist_ok=True)
    CHECKPOINT.write_text(json.dumps(proof, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Quellstand vor Abschlussprüfungen gesichert: {len(sources)} Dateien")
    print("Jetzt Gesamttests und Release-Build ausführen; danach export aufrufen.")


def verify_binary():
    data = ASI.read_bytes()
    require(len(data) > 1024 and data[:2] == b"MZ", "ASI ist keine Windows-DLL")
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    require(pe + 24 <= len(data) and data[pe:pe + 4] == b"PE\0\0", "Ungültiger PE-Header")
    machine, _, _, _, _, optional_size, flags = struct.unpack_from("<HHIIIHH", data, pe + 4)
    require(machine == 0x14c and flags & 0x2000 and optional_size >= 2
            and struct.unpack_from("<H", data, pe + 24)[0] == 0x10b, "ASI muss eine 32-Bit-DLL sein")
    require(b"NLBinder v.0.1.4 by perkys & edited by KOBiRO" in data, "Versions-/Credittext fehlt")
    return data


def export():
    require(CHECKPOINT.is_file(), "Zuerst prepare vor den abschließenden Prüfungen ausführen")
    proof = json.loads(CHECKPOINT.read_text(encoding="utf-8"))
    expected = proof["files"]
    require(files_to_include() == expected, "Der Quellstand hat sich nach prepare geändert; erneut vorbereiten und prüfen")
    for path in (TEST_LOG, BUILD_LOG, ASI):
        require(path.is_file() and path.stat().st_mtime_ns >= proof["created_ns"], "Prüfung/Build fehlt oder ist älter als prepare: " + path.name)
    test = TEST_LOG.read_text(encoding="utf-8-sig", errors="replace")
    build = BUILD_LOG.read_text(encoding="utf-8-sig", errors="replace")
    require(re.search(r"(?m)^Test exit code: 0\s*$", test) and "[FAIL]" not in test, "Gesamttests nicht erfolgreich")
    for suite in ("VoiceEngine", "VoiceDispatchFlow", "VoiceRadioFilter", "StartupStatsSync", "WantedListTracker"):
        require(re.search(re.escape(suite) + r"Tests: \d+ checks, 0 failures", test), "Voice-/Regressionstest fehlt: " + suite)
    require("RELEASE_BUILD_EXIT_CODE=0" in build, "Release-Build nicht erfolgreich")
    binary = verify_binary()
    desktop = (Path.home() / "Desktop").resolve(strict=True)
    require(ROOT.parent.resolve(strict=True) == desktop, "Unerwarteter Desktop-Pfad")
    target = desktop / "NLBinder-v0.1.4-Voice-Hotfix2"
    require(not target.exists() and not is_link(target) and target.resolve().parent == desktop,
            "Der neue Desktop-Ordner existiert bereits oder ist umgeleitet")
    doc = (ROOT / "docs/NLBinder-0.1.4-VOICE-HOTFIX2-DE.md").read_text(encoding="utf-8")
    old_history = (REPO / "docs/CHANGELOG-GESAMT.txt").read_text(encoding="utf-8-sig")
    target.mkdir()
    for name, digest in expected.items():
        destination = target / "Quellcode" / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source_for(name), destination)
        require(sha(destination) == digest, "Exportierte Datei weicht ab: " + name)
    (target / "NLBinder.asi").write_bytes(binary)
    (target / "LIESMICH-VOICE.txt").write_text(doc, encoding="utf-8-sig")
    (target / "CHANGELOG-GESAMT.txt").write_text(old_history.rstrip() + "\n\n" + (ROOT / "docs/FORUM-CHANGELOG-v0.1.4-VOICE-HOTFIX2.txt").read_text(encoding="utf-8-sig"), encoding="utf-8-sig")
    shutil.copyfile(ROOT / "docs/FORUM-CHANGELOG-v0.1.4-VOICE-HOTFIX2.txt", target / "FORUM-CHANGELOG.txt")
    for name in ("FORUM-INSTALLATION-DE.md", "FORUM-DATEILISTE.txt"):
        shutil.copyfile(ROOT / "docs" / name, target / name)
    require(files_to_include() == expected, "Quellstand während des Exports geändert; Paket nicht verwenden")
    report = {"revision": "v0.1.4-Voice-Hotfix2", "asi_sha256": hashlib.sha256(binary).hexdigest(),
              "source_count": len(expected), "sources": expected, "full_tests_passed": True,
              "tests_sha256": sha(TEST_LOG), "build_sha256": sha(BUILD_LOG),
              "gta_live_test_performed": False, "speech_live_test_performed": False}
    (target / "PRUEFBERICHT-VOICE.json").write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("Export erstellt: " + str(target))
    print("ASI SHA-256: " + report["asi_sha256"])
    print("Source-Dateien mit Hash geprüft: " + str(len(expected)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("prepare", "export"))
    command = parser.parse_args().mode
    prepare() if command == "prepare" else export()
