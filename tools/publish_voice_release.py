"""Stage and publish the verified v0.1.4 Voice update without rewriting history.

Run only after export_voice_release.py has produced its verified Desktop bundle.
`prepare` stages an inspectable change; `publish` checks that exact staged tree,
the remote parent and the authenticated account, then pushes a new commit/tag and
creates a new release. Existing tags, releases and files are never replaced.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import urllib.error
import urllib.request
import zipfile

from export_voice_release import allowed, files_to_include, is_link, sha

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT / "build/github-publication/repository"
BUNDLE = Path.home() / "Desktop/NLBinder-v0.1.4-Voice"
PARENT = "eda715540bde1c8c21c294f76090fa5844a58a72"
URL = "https://github.com/Kobiro57/PerkysBinderChangelog"
API = "https://api.github.com/repos/Kobiro57/PerkysBinderChangelog"
TAG = "v0.1.4-voice"
DEST = "dist/NLBinder-v0.1.4-voice"
STATE = ROOT / "build/voice-github-prepared.json"
PUBLISHED = ROOT / "build/voice-github-published.json"
ARCHIVE = ROOT / "build/NLBinder-v0.1.4-voice.zip"
ENV = dict(os.environ, GCM_INTERACTIVE="Never", GIT_TERMINAL_PROMPT="0")
PROGRAM = ("src", "browser", "tests", "tools", "res", "include/*.h",
           "Keybinder.rc", "Keybinder.vcxproj", "Keybinder.sln")
BASELINE = "build-dependencies-baseline"
COMPARISONS = {
    "docs/review/VOICE-CUMULATIVE-DIFFSTAT.txt": (BASELINE, "--stat"),
    "docs/review/voice-cumulative-changes.patch": (BASELINE, "--binary"),
    "docs/review/VOICE-SINCE-v0.1.3-DIFFSTAT.txt": (PARENT, "--stat"),
    "docs/review/voice-since-v0.1.3-changes.patch": (PARENT, "--binary"),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def git(*args, data=None, check=True):
    result = subprocess.run(["git", *args], cwd=REPO, input=data,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=ENV)
    if check and result.returncode:
        raise RuntimeError("Git fehlgeschlagen: " + " ".join(args[:2]) + ": "
                           + result.stderr.decode("utf-8", "replace")[:1200])
    return result


def output(*args):
    return git(*args).stdout.decode("utf-8").strip()


def remote_refs():
    raw = output("ls-remote", "--refs", "origin", "refs/heads/main", "refs/tags/" + TAG)
    result = {}
    for line in raw.splitlines():
        oid, name = line.split("\t", 1)
        require(re.fullmatch(r"[0-9a-f]{40}", oid), "Ungültige Remote-Referenz")
        result[name] = oid
    require("refs/heads/main" in result, "Remote-Hauptbranch nicht erreichbar")
    return result


def credentials():
    result = git("credential", "fill", data=b"protocol=https\nhost=github.com\n\n")
    fields = dict(line.split("=", 1) for line in result.stdout.decode("utf-8").splitlines() if "=" in line)
    require(fields.get("password"), "GitHub-Anmeldung nicht verfügbar")
    return fields["password"]


def api(token, url, method="GET", data=None, mime="application/json"):
    require(url.startswith(("https://api.github.com/", "https://uploads.github.com/repos/Kobiro57/PerkysBinderChangelog/")),
            "Unerwartete GitHub-Adresse")
    payload = json.dumps(data).encode("utf-8") if data is not None and mime == "application/json" else data
    request = urllib.request.Request(url, data=payload, method=method, headers={
        "Authorization": "Bearer " + token, "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28", "User-Agent": "NLBinder-voice-authorized-release",
        "Content-Type": mime})
    try:
        with urllib.request.urlopen(request, timeout=300) as response:
            return json.load(response)
    except urllib.error.HTTPError as error:
        raise RuntimeError("GitHub antwortete mit HTTP " + str(error.code) + " für " + url.split("?")[0]) from None


def verify_bundle():
    require(BUNDLE.is_dir() and not is_link(BUNDLE), "Geprüfter Voice-Desktopordner fehlt")
    root = BUNDLE.resolve(strict=True)
    require(root.parent == (Path.home() / "Desktop").resolve(strict=True), "Unerwarteter Desktop-Pfad")
    report_file = root / "PRUEFBERICHT-VOICE.json"
    report = json.loads(report_file.read_text(encoding="utf-8"))
    checkpoint = json.loads((ROOT / "build/voice-release-source.json").read_text(encoding="utf-8"))
    require(report.get("revision") == "v0.1.4-Voice" and report.get("full_tests_passed") is True,
            "Geprüfter Voice-Stand fehlt")
    require(report.get("gta_live_test_performed") is False and report.get("speech_live_test_performed") is False,
            "Der Prüfumfang weicht vom dokumentierten Stand ab")
    sources = report.get("sources")
    require(isinstance(sources, dict) and sources == checkpoint.get("files")
            and report.get("source_count") == len(sources) and len(sources) > 4000,
            "Quellmanifest unvollständig oder nicht passend zum Prüfstand")
    require(files_to_include() == sources, "Aktueller Quellstand weicht vom geprüften Export ab")
    for name, digest in sources.items():
        require(isinstance(name, str) and allowed(name) and re.fullmatch(r"[0-9a-f]{64}", digest),
                "Nicht zulässiger Manifest-Eintrag")
        source = root / "Quellcode" / name
        require(source.is_file() and not is_link(source) and source.resolve().is_relative_to(root)
                and sha(source) == digest, "Exportierter Quellstand abweichend: " + name)
    required = {"src/Main.cpp", "src/VoiceEngine.cpp", "include/VoiceEngine.h",
                "src/VoiceDispatchBridge.cpp", "src/VoiceDispatchFlow.cpp", "include/VoiceConfirmationLatch.h",
                "include/VoiceRecognitionPolicy.h", "include/VoiceRadioFilter.h", "src/VoiceRadioFilter.cpp",
                "include/VoiceActionPolicy.h",
                "tests/VoiceRadioFilterTests.cpp",
                "docs/NLBinder-0.1.4-VOICE-DE.md", "docs/FORUM-CHANGELOG-v0.1.4-VOICE.txt"}
    require(required <= sources.keys(), "Voice-Quellen/Dokumentation unvollständig")
    asi = root / "NLBinder.asi"
    require(asi.is_file() and not is_link(asi) and sha(asi) == report.get("asi_sha256")
            and sha(asi) == sha(ROOT / "build/Release/NLBinder.asi"), "ASI unterscheidet sich vom geprüften Build")
    for name in ("CHANGELOG-GESAMT.txt", "FORUM-CHANGELOG.txt", "LIESMICH-VOICE.txt"):
        require((root / name).is_file() and not is_link(root / name), "Dokument fehlt: " + name)
    require((root / "LIESMICH-VOICE.txt").read_text(encoding="utf-8-sig") ==
            (root / "Quellcode/docs/NLBinder-0.1.4-VOICE-DE.md").read_text(encoding="utf-8"), "Voice-Anleitung weicht ab")
    require((root / "FORUM-CHANGELOG.txt").read_bytes() ==
            (root / "Quellcode/docs/FORUM-CHANGELOG-v0.1.4-VOICE.txt").read_bytes(), "Forumtext weicht ab")
    return report


def write(relative, data):
    path = REPO / relative
    require(path.resolve().is_relative_to(REPO.resolve()) and not is_link(path), "Ungültiger Veröffentlichungspfad: " + relative)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def normalized(data):
    # Git stores text with LF in this repository; binaries are not normalized.
    return data if b"\0" in data[:8000] else data.replace(b"\r\n", b"\n")


def comparison(reference, option):
    # Only first-party program paths; review artefacts do not include
    # themselves, generated release binaries or private runtime files.
    changed = git("diff", "--cached", "--name-only", "-z", reference, "--", *PROGRAM).stdout
    for raw in changed.split(b"\0"):
        if raw:
            name = raw.decode("utf-8")
            require(allowed(name), "Nicht zulässiger Vergleichspfad: " + name)
    result = git("diff", "--cached", option, reference, "--", *PROGRAM).stdout
    require(not re.search(rb"(?:ghp_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}|-----BEGIN (?:RSA |OPENSSH )?PRIVATE KEY-----)", result),
            "Mögliches Zugangstoken im Vergleich")
    return result


def create_archive():
    require(not ARCHIVE.exists(), "Release-ZIP existiert bereits; nichts wird überschrieben")
    files = ["NLBinder.asi", "LIESMICH-VOICE.txt", "FORUM-CHANGELOG.txt", "CHANGELOG-GESAMT.txt",
             "FORUM-INSTALLATION-DE.md", "FORUM-DATEILISTE.txt", "PRUEFBERICHT-VOICE.json"]
    with zipfile.ZipFile(ARCHIVE, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in files:
            archive.write(BUNDLE / name, "NLBinder-v0.1.4-Voice/" + name)
    with zipfile.ZipFile(ARCHIVE) as archive:
        require(archive.testzip() is None, "Release-ZIP ist beschädigt")
        for name in files:
            require(hashlib.sha256(archive.read("NLBinder-v0.1.4-Voice/" + name)).hexdigest() == sha(BUNDLE / name),
                    "ZIP-Datei weicht ab: " + name)
    return sha(ARCHIVE)


def prepare():
    report = verify_bundle()
    require(output("remote", "get-url", "origin").removesuffix(".git") == URL, "Falsches GitHub-Ziel")
    require(output("rev-parse", "HEAD") == PARENT and output("branch", "--show-current") == "main", "Unerwarteter lokaler Ausgangsstand")
    require(not output("status", "--porcelain=v1", "--untracked-files=all"), "Veröffentlichungskopie enthält bereits Änderungen")
    require(git("show-ref", "--verify", "--quiet", "refs/tags/" + TAG, check=False).returncode != 0, "Lokaler Tag existiert bereits")
    refs = remote_refs()
    require(refs["refs/heads/main"] == PARENT and "refs/tags/" + TAG not in refs, "Remote-Stand oder Tag hat sich geändert")
    require(not (REPO / DEST).exists(), "Voice-Veröffentlichungsordner existiert bereits")
    require(not STATE.exists(), "Eine vorbereitete Voice-Veröffentlichung existiert bereits")
    archive_digest = create_archive()
    source_root = BUNDLE / "Quellcode"
    for name in report["sources"]:
        source = source_root / name
        target = REPO / name
        require(target.resolve().is_relative_to(REPO.resolve()) and not is_link(target), "Umgeleiteter Zielpfad: " + name)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
    for name in ("NLBinder.asi", "LIESMICH-VOICE.txt", "FORUM-CHANGELOG.txt", "PRUEFBERICHT-VOICE.json"):
        write(DEST + "/" + name, (BUNDLE / name).read_bytes())
    write("docs/CHANGELOG-GESAMT.txt", (BUNDLE / "CHANGELOG-GESAMT.txt").read_bytes())
    readme = """# NLBinder – PerkysBinderChangelog

Aktueller Stand: **NLBinder v0.1.4 Voice by perkys & edited by KOBiRO**.

Der aktuelle Quellcode enthält Offline-Sprachsteuerung, opt-in Voice-Binds und
SAPD Voice Dispatch mit verpflichtender Bestätigung. Außerdem umfasst der Stand
das neue Wantedoverlay, Hafenarbeiter und Happy-Hour-Lohnmeldungen.

- [Anleitung und bekannte Einschränkungen](docs/NLBinder-0.1.4-VOICE-DE.md)
- [Gesamter Changelog](docs/CHANGELOG-GESAMT.txt)
- [Kopierbarer Forum-Changelog](docs/FORUM-CHANGELOG-v0.1.4-VOICE.txt)
- [Aktuelle ASI](dist/NLBinder-v0.1.4-voice/NLBinder.asi)
- [Automatischer Prüfnachweis](dist/NLBinder-v0.1.4-voice/PRUEFBERICHT-VOICE.json)
- [Forum-Installation und Speicherorte](docs/FORUM-INSTALLATION-DE.md)
- [Kumulativer Codevergleich seit der Basis](docs/review/voice-cumulative-changes.patch)
- [Änderungen in diesem Update](docs/review/voice-since-v0.1.3-changes.patch)
- [Übersicht des kumulativen Vergleichs](docs/review/VOICE-CUMULATIVE-DIFFSTAT.txt)
- [Übersicht der Änderungen seit v0.1.3](docs/review/VOICE-SINCE-v0.1.3-DIFFSTAT.txt)
- [Änderungen gegenüber v0.1.3](https://github.com/Kobiro57/PerkysBinderChangelog/compare/v0.1.3...v0.1.4-voice)

Ein tatsächlicher Mikrofon-, Funkfilter- und GTA-Livetest steht noch aus;
das Ende der Mikrofonaufnahme nach dem Loslassen erfolgt asynchron.
Frühere Versionen und ihre Historie bleiben erhalten.
"""
    write("README.md", readme.encode("utf-8"))
    git("add", "--all")
    # Generate new comparisons from the staged, verified source rather than
    # overwriting or reusing the historical review documents.
    git("rev-parse", "--verify", BASELINE + "^{commit}")
    for name, (reference, option) in COMPARISONS.items():
        require(not (REPO / name).exists(), "Voice-Vergleich existiert bereits: " + name)
        data = comparison(reference, option)
        require(data, "Leerer Codevergleich: " + name)
        write(name, data)
    git("add", "--", *COMPARISONS)
    for name, (reference, option) in COMPARISONS.items():
        expected = comparison(reference, option)
        require(git("show", ":" + name).stdout == normalized(expected),
                "Generierter Vergleich stimmt nicht mit dem Index überein: " + name)
    tracked = {item.decode("utf-8") for item in git("ls-files", "-z").stdout.split(b"\0") if item}
    require(set(report["sources"]) <= tracked, "Git ignoriert exportierte Quelldateien")
    changed = [item.decode("utf-8") for item in git("diff", "--cached", "--name-only", "-z").stdout.split(b"\0") if item]
    allowed_changes = set(report["sources"]) | {"README.md", "docs/CHANGELOG-GESAMT.txt"}
    allowed_changes.update(COMPARISONS)
    allowed_changes.update(DEST + "/" + name for name in ("NLBinder.asi", "LIESMICH-VOICE.txt", "FORUM-CHANGELOG.txt", "PRUEFBERICHT-VOICE.json"))
    require(set(changed) <= allowed_changes and changed, "Nicht erwartete Änderungen im Git-Index")
    # Verify each changed source against the exact exported bytes. Git converts
    # CRLF text to LF in its index; binary blobs retain their bytes.
    for name in changed:
        if name in {"README.md", "docs/CHANGELOG-GESAMT.txt"} or name in COMPARISONS or name.startswith(DEST + "/"):
            expected = (REPO / name).read_bytes()
        else:
            expected = (source_root / name).read_bytes()
        indexed = git("show", ":" + name).stdout
        require(indexed == normalized(expected), "Index stimmt nicht mit geprüftem Paket überein: " + name)
    git("diff", "--cached", "--check", "--", ".", ":(exclude)*.patch", ":(exclude)third_party",
        ":(exclude)include/plugin-sdk", ":(exclude)include/SAMP-API", ":(exclude)include/imgui-1.92.7")
    require(not output("diff", "--name-only") and not output("ls-files", "--others", "--exclude-standard"),
            "Nicht vorbereitete Änderungen im Checkout")
    verify_bundle()
    state = {"parent": PARENT, "tree": output("write-tree"), "tag": TAG, "asi_sha256": report["asi_sha256"],
             "report_sha256": sha(BUNDLE / "PRUEFBERICHT-VOICE.json"), "archive_sha256": archive_digest,
             "changed_paths": len(changed), "review_command": "git diff --cached --stat"}
    STATE.write_text(json.dumps(state, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(state, indent=2))


def publish():
    state = json.loads(STATE.read_text(encoding="utf-8"))
    report = verify_bundle()
    require(state.get("parent") == PARENT and state.get("tag") == TAG
            and report["asi_sha256"] == state["asi_sha256"]
            and sha(BUNDLE / "PRUEFBERICHT-VOICE.json") == state["report_sha256"]
            and sha(ARCHIVE) == state["archive_sha256"], "Vorbereiteter Stand hat sich geändert")
    token = credentials()
    user = api(token, "https://api.github.com/user")
    require(user.get("login", "").casefold() == "kobiro57", "Angemeldeter GitHub-Account stimmt nicht")
    head = output("rev-parse", "HEAD")
    refs = remote_refs()
    if head == PARENT:
        require(refs["refs/heads/main"] == PARENT and "refs/tags/" + TAG not in refs, "Remote-Stand hat sich geändert")
        require(output("write-tree") == state["tree"] and not output("diff", "--name-only")
                and not output("ls-files", "--others", "--exclude-standard"), "Index nach Prüfung verändert")
        email = str(user["id"]) + "+" + user["login"] + "@users.noreply.github.com"
        git("-c", "user.name=" + user["login"], "-c", "user.email=" + email, "commit", "-m",
            "v0.1.4 voice: add offline speech and confirmed SAPD dispatch")
        head = output("rev-parse", "HEAD")
    require(output("rev-parse", "HEAD^") == PARENT and output("rev-parse", "HEAD^{tree}") == state["tree"]
            and not output("status", "--porcelain=v1", "--untracked-files=all"), "Commit weicht vom geprüften Index ab")
    tag = git("rev-parse", "--verify", "refs/tags/" + TAG, check=False)
    if tag.returncode:
        git("tag", TAG, head)
    require(output("rev-parse", "refs/tags/" + TAG + "^{commit}") == head, "Lokaler Tag zeigt auf anderen Commit")
    refs = remote_refs()
    if refs["refs/heads/main"] == PARENT and "refs/tags/" + TAG not in refs:
        git("push", "--atomic", "origin", "HEAD:main", "refs/tags/" + TAG)
    else:
        require(refs["refs/heads/main"] == head and refs.get("refs/tags/" + TAG) == head,
                "Remote-Stand hat sich unabhängig geändert; kein Überschreiben")
    require(api(token, API + "/commits/main")["sha"] == head, "Remote-Commit weicht ab")
    releases = api(token, API + "/releases?per_page=100")
    release = next((item for item in releases if item["tag_name"] == TAG), None)
    if release is None:
        body = (BUNDLE / "FORUM-CHANGELOG.txt").read_text(encoding="utf-8-sig")
        body += "\nASI SHA-256: `" + state["asi_sha256"] + "`\nZIP SHA-256: `" + state["archive_sha256"] + "`\n"
        release = api(token, API + "/releases", "POST", {"tag_name": TAG, "target_commitish": head,
            "name": "NLBinder v0.1.4 Voice by perkys & edited by KOBiRO", "body": body,
            "draft": False, "prerelease": False})
    require(release.get("tag_name") == TAG, "Release-Tag stimmt nicht")
    assets = api(token, API + "/releases/" + str(release["id"]) + "/assets")
    asset = next((item for item in assets if item["name"] == ARCHIVE.name), None)
    if asset is None:
        upload = "https://uploads.github.com/repos/Kobiro57/PerkysBinderChangelog/releases/" + str(release["id"]) + "/assets?name=" + ARCHIVE.name
        asset = api(token, upload, "POST", ARCHIVE.read_bytes(), "application/zip")
    require(asset.get("state") == "uploaded" and asset.get("size") == ARCHIVE.stat().st_size
            and asset.get("digest") == "sha256:" + state["archive_sha256"], "Release-Asset konnte nicht verifiziert werden")
    result = {"published": True, "repository": URL, "commit": head, "tag": TAG,
              "commit_url": URL + "/commit/" + head, "release_url": release["html_url"],
              "download_url": asset["browser_download_url"], "asi_sha256": state["asi_sha256"],
              "archive_sha256": state["archive_sha256"]}
    PUBLISHED.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("prepare", "publish"))
    args = parser.parse_args()
    prepare() if args.mode == "prepare" else publish()
