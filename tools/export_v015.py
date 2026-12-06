"""Freeze, verify and export the separate 0.1.5 source and ASI."""
from __future__ import annotations
import argparse, hashlib, json, os, re, shutil, struct, time
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT = ROOT / 'build/v015-source.json'
TEST_LOG = ROOT / 'build/v015-tests.log'
BUILD_LOG = ROOT / 'build/v015-build.log'
ASI = ROOT / 'build/Release/NLBinder.asi'
DIRECTORIES = ('browser', 'docs', 'include', 'res', 'src', 'tests', 'third_party', 'tools')
TOP_FILES = ('.gitattributes', '.gitignore', 'Keybinder.rc', 'Keybinder.sln', 'Keybinder.vcxproj')
SKIP = {'.git', '.vs', '.aws', '.agents', '.codex', '.claude', '.idea', '__pycache__', 'build', 'output', 'debug', 'release', 'obj', 'cmakefiles', '.venv', 'venv'}
PRIVATE = {'keybinder.json', 'jobs_data.json', 'imgui.ini', 'gps.xml', 'sprays.xml', '.env', '.git-credentials', 'credentials', 'id_rsa', 'id_ed25519', 'nul'}
EXT = {'.obj', '.pdb', '.ilk', '.exp', '.log', '.pyc', '.suo', '.user', '.o', '.asi', '.exe', '.dll'}
TOKEN = re.compile(rb'(?:ghp_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}|-----BEGIN (?:RSA |OPENSSH )?PRIVATE KEY-----)')
KNOWN_BINARY = {'include/plugin-sdk/tools/premake/linux-clang-example/premake5': '2921a59e267bce1f3e5208b8e04881c94dc23f4849adf0d830875ded23634b1f'}

def require(ok, message):
    if not ok: raise ValueError(message)

def sha(path):
    with path.open('rb') as stream: return hashlib.file_digest(stream, 'sha256').hexdigest()

def is_link(path):
    try: return path.is_symlink() or bool(getattr(path.lstat(), 'st_file_attributes', 0) & 0x400)
    except FileNotFoundError: return False

def allowed(name):
    path = PurePosixPath(name)
    return bool(path.parts) and not path.is_absolute() and '..' not in path.parts and not (
        '\\' in name or ':' in name or any(part.lower() in SKIP for part in path.parts[:-1])
        or path.name.lower() in PRIVATE or path.suffix.lower() in EXT or name.startswith('docs/review/'))

def files_to_include():
    names = set(TOP_FILES)
    for folder in DIRECTORIES:
        for parent, dirs, filenames in os.walk(ROOT / folder, followlinks=False):
            parent = Path(parent)
            require(not is_link(parent), 'Umgeleitetes Quellverzeichnis: ' + str(parent))
            dirs[:] = [item for item in dirs if item.lower() not in SKIP and not (folder == 'docs' and parent == ROOT / 'docs' and item == 'review')]
            for item in dirs: require(not is_link(parent / item), 'Umgeleitetes Quellverzeichnis: ' + str(parent / item))
            for item in filenames:
                path = parent / item
                name = path.relative_to(ROOT).as_posix()
                if allowed(name): names.add(name)
    required = {'src/Main.cpp', 'src/JobParser.cpp', 'src/JobSkillsSync.cpp', 'src/WantedListTracker.cpp', 'include/DailyCaseTracker.h', 'src/ThemeManager.cpp', 'include/plugin-sdk/plugin_sa/Plugin_SA.vcxproj', 'docs/NLBinder-v0.1.5-DE.md', 'docs/CHANGELOG-KURZ-v0.1.5.txt', 'res/NLLogoChristmas.png', 'include/StreamedPlayerCount.h', 'tests/OnlineOverlayRendererTests.cpp'}
    require(required <= names, 'Quellen fehlen: ' + ', '.join(sorted(required - names)))
    result, folded = {}, set()
    for name in sorted(names):
        require(allowed(name), 'Unzulässiger Quellpfad: ' + name)
        source = ROOT / name
        require(source.is_file() and not is_link(source) and source.resolve().is_relative_to(ROOT.resolve()), 'Quelle fehlt oder ist umgeleitet: ' + name)
        require(name.casefold() not in folded, 'Windows-Namenskollision: ' + name)
        folded.add(name.casefold())
        require(source.stat().st_size < 90 * 1024 * 1024, 'Unerwartet große Datei: ' + name)
        if source.stat().st_size < 4 * 1024 * 1024:
            data = source.read_bytes()
            require(KNOWN_BINARY.get(name) == hashlib.sha256(data).hexdigest() or not TOKEN.search(data), 'Mögliches Zugangstoken in: ' + name)
        result[name] = sha(source)
    require(result['res/NLLogoChristmas.png'] == '86a3e46b7abcd7b0d4fd5e0e95200269365ed83c425ec2d3c539ab6ce9544ed9', 'Weihnachtslogo entspricht nicht der bereitgestellten Datei')
    return result

def prepare():
    files = files_to_include()
    for path in (TEST_LOG, BUILD_LOG, ASI): require(path.is_file(), 'Test, Build oder ASI fehlt: ' + path.name)
    test = TEST_LOG.read_text(encoding='utf-8-sig', errors='replace')
    build = BUILD_LOG.read_text(encoding='utf-8-sig', errors='replace')
    require(re.search(r'(?m)^Test exit code: 0\s*$', test) and '[FAIL]' not in test, 'Gesamttests nicht erfolgreich')
    require('V015_RELEASE_BUILD_EXIT_CODE=0' in build and 'NLBinder.asi' in build and not re.search(r'(?im)\b(?:fatal error|error C\d+|error LNK\d+|build failed)\b', build), 'Release-Build nicht erfolgreich')
    tested_ns = TEST_LOG.stat().st_mtime_ns
    built_ns = BUILD_LOG.stat().st_mtime_ns
    require(built_ns >= tested_ns and ASI.stat().st_mtime_ns <= built_ns, 'Reihenfolge der Abschlussprüfungen unerwartet')
    for name in files:
        # Documentation and packaging scripts may be written after the tests;
        # every compiled/tested source and test runner must predate the run.
        if name.startswith(('src/', 'include/', 'tests/', 'res/')) or name in ('Keybinder.rc', 'Keybinder.vcxproj', 'tools/run_tests.bat'):
            require((ROOT / name).stat().st_mtime_ns <= tested_ns, 'Quelle ist neuer als der Testlauf: ' + name)
        if name in ('tools/BrowserSetup.cpp', 'tools/ReconnectHelper.cpp', 'tools/build_release.bat', 'tools/build_plugin_sdk.bat'):
            require((ROOT / name).stat().st_mtime_ns <= built_ns, 'Buildquelle ist neuer als der Build: ' + name)
    verify_binary()
    CHECKPOINT.parent.mkdir(parents=True, exist_ok=True)
    CHECKPOINT.write_text(json.dumps({'created_ns': time.time_ns(), 'files': files, 'tests_sha256': sha(TEST_LOG),
        'build_sha256': sha(BUILD_LOG), 'asi_sha256': sha(ASI)}, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    print(f'Quellstand und vorhandene Abschlussprüfungen gesichert: {len(files)} Dateien.')

def verify_binary():
    data = ASI.read_bytes()
    require(len(data) > 1024 and data[:2] == b'MZ', 'ASI ist keine Windows-DLL')
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    require(pe + 24 <= len(data) and data[pe:pe+4] == b'PE\0\0', 'Ungültiger PE-Header')
    machine, _, _, _, _, optional, flags = struct.unpack_from('<HHIIIHH', data, pe+4)
    require(machine == 0x14c and flags & 0x2000 and optional >= 2 and struct.unpack_from('<H', data, pe+24)[0] == 0x10b, 'ASI muss eine 32-Bit-DLL sein')
    require(b'NLBinder v.0.1.5 by perkys & edited by KOBiRO' in data, 'Versions-/Credittext fehlt')
    return data

def export():
    proof = json.loads(CHECKPOINT.read_text(encoding='utf-8'))
    expected = proof['files']
    require(files_to_include() == expected, 'Quellstand nach Checkpoint geändert: erneut vorbereiten und prüfen')
    for path, key in ((TEST_LOG, 'tests_sha256'), (BUILD_LOG, 'build_sha256'), (ASI, 'asi_sha256')):
        require(path.is_file() and sha(path) == proof[key], 'Prüfung/Build nach Checkpoint geändert: ' + path.name)
    test = TEST_LOG.read_text(encoding='utf-8-sig', errors='replace')
    build = BUILD_LOG.read_text(encoding='utf-8-sig', errors='replace')
    require(re.search(r'(?m)^Test exit code: 0\s*$', test) and '[FAIL]' not in test, 'Gesamttests nicht erfolgreich')
    require('V015_RELEASE_BUILD_EXIT_CODE=0' in build and 'NLBinder.asi' in build and not re.search(r'(?im)\b(?:fatal error|error C\d+|error LNK\d+|build failed)\b', build), 'Release-Build nicht erfolgreich')
    binary = verify_binary()
    desktop = (Path.home() / 'Desktop').resolve(strict=True)
    target = desktop / 'NLBinder-v0.1.5'
    require(not target.exists() and not is_link(target) and target.resolve().parent == desktop, 'Neuer Desktop-Ordner existiert bereits oder ist umgeleitet')
    target.mkdir()
    for name, digest in expected.items():
        dst = target / 'Quellcode' / name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, dst)
        require(sha(dst) == digest, 'Exportierte Datei weicht ab: ' + name)
    (target / 'NLBinder.asi').write_bytes(binary)
    shutil.copyfile(ROOT / 'docs/NLBinder-v0.1.5-DE.md', target / 'LIESMICH.txt')
    shutil.copyfile(ROOT / 'docs/CHANGELOG-KURZ-v0.1.5.txt', target / 'FORUM-CHANGELOG.txt')
    shutil.copyfile(ROOT / 'docs/CHANGELOG-KURZ-v0.1.5.txt', target / 'CHANGELOG-KURZ.txt')
    require(files_to_include() == expected, 'Quellstand während des Exports geändert; Paket nicht verwenden')
    report = {'revision': 'v0.1.5', 'asi_sha256': hashlib.sha256(binary).hexdigest(), 'source_count': len(expected), 'sources': expected,
              'full_tests_passed': True, 'tests_sha256': sha(TEST_LOG), 'build_sha256': sha(BUILD_LOG), 'gta_live_test_performed': False}
    (target / 'PRUEFBERICHT.json').write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    print('Export erstellt: ' + str(target)); print('ASI SHA-256: ' + report['asi_sha256'])

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__); parser.add_argument('mode', choices=('prepare', 'export'))
    prepare() if parser.parse_args().mode == 'prepare' else export()
