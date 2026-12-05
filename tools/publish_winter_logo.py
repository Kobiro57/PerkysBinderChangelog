"""Prepare/review/publish a new Winter release while preserving prior history."""
from __future__ import annotations
import argparse, hashlib, json, os, re, shutil, subprocess, urllib.error, urllib.request, zipfile
from pathlib import Path
from export_winter_logo import allowed, files_to_include, is_link, sha

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent / 'github-publication/repository'
BUNDLE = Path.home() / 'Desktop/NLBinder-v0.1.4-Winter-Logo'
PARENT = 'e3d88ba574923e5b074be1125ed2be9d15a95c25'
URL = 'https://github.com/Kobiro57/PerkysBinderChangelog'
API = 'https://api.github.com/repos/Kobiro57/PerkysBinderChangelog'
TAG, DEST = 'v0.1.4-winter-logo', 'dist/NLBinder-v0.1.4-winter-logo'
STATE, ARCHIVE = ROOT / 'build/winter-logo-github-prepared.json', ROOT / 'build/NLBinder-v0.1.4-winter-logo.zip'
ENV = dict(os.environ, GCM_INTERACTIVE='Never', GIT_TERMINAL_PROMPT='0')
PROGRAM = ('src', 'browser', 'tests', 'tools', 'res', 'include/*.h', 'Keybinder.rc', 'Keybinder.vcxproj', 'Keybinder.sln')
RETIRED = {
    'include/VoiceActionPolicy.h', 'include/VoiceConfirmationLatch.h', 'include/VoiceDispatchFlow.h', 'include/VoiceEngine.h',
    'include/VoiceRadioFilter.h', 'include/VoiceRecognitionPolicy.h', 'include/VoiceWantedCatalog.h',
    'src/VoiceDispatchBridge.cpp', 'src/VoiceDispatchFlow.cpp', 'src/VoiceEngine.cpp', 'src/VoiceRadioFilter.cpp',
    'tests/VoiceDispatchFlowTests.cpp', 'tests/VoiceEngineTests.cpp', 'tests/VoiceRadioFilterTests.cpp', 'tests/VoiceSapiStreamTests.cpp',
    'tools/export_voice_release.bat', 'tools/export_voice_release.py', 'tools/publish_voice_release.bat', 'tools/publish_voice_release.py',
    'tools/export_voice_hotfix1.bat', 'tools/export_voice_hotfix1.py', 'tools/publish_voice_hotfix1.bat', 'tools/publish_voice_hotfix1.py',
    'tools/export_voice_hotfix2.bat', 'tools/export_voice_hotfix2.py', 'tools/publish_voice_hotfix2.bat', 'tools/publish_voice_hotfix2.py',
}
COMPARE = {'docs/review/winter-logo-changes.patch': '--binary', 'docs/review/WINTER-LOGO-DIFFSTAT.txt': '--stat'}

def require(ok, message):
    if not ok: raise ValueError(message)

def git(*args, data=None, check=True):
    result = subprocess.run(['git', *args], cwd=REPO, input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=ENV)
    if check and result.returncode: raise RuntimeError('Git fehlgeschlagen: ' + ' '.join(args[:2]) + ': ' + result.stderr.decode('utf-8', 'replace')[:1200])
    return result

def output(*args): return git(*args).stdout.decode('utf-8').strip()

def remote_refs():
    refs = {}
    for line in output('ls-remote', '--refs', 'origin', 'refs/heads/main', 'refs/tags/' + TAG).splitlines():
        oid, name = line.split('\t', 1); require(re.fullmatch(r'[0-9a-f]{40}', oid), 'Ungültige Remote-Referenz'); refs[name] = oid
    require('refs/heads/main' in refs, 'Remote-Hauptbranch nicht erreichbar')
    return refs

def credentials():
    result = git('credential', 'fill', data=b'protocol=https\nhost=github.com\n\n')
    fields = dict(line.split('=', 1) for line in result.stdout.decode('utf-8').splitlines() if '=' in line)
    require(fields.get('password'), 'GitHub-Anmeldung nicht verfügbar')
    return fields['password']

def api(token, url, method='GET', data=None, mime='application/json'):
    require(url.startswith(('https://api.github.com/', 'https://uploads.github.com/repos/Kobiro57/PerkysBinderChangelog/')), 'Unerwartete GitHub-Adresse')
    payload = json.dumps(data).encode('utf-8') if data is not None and mime == 'application/json' else data
    request = urllib.request.Request(url, data=payload, method=method, headers={'Authorization': 'Bearer ' + token,
        'Accept': 'application/vnd.github+json', 'X-GitHub-Api-Version': '2022-11-28', 'User-Agent': 'NLBinder-authorized-release', 'Content-Type': mime})
    try:
        with urllib.request.urlopen(request, timeout=300) as response: return json.load(response)
    except urllib.error.HTTPError as error: raise RuntimeError('GitHub antwortete mit HTTP ' + str(error.code) + ' für ' + url.split('?')[0]) from None

def verify_bundle():
    require(BUNDLE.is_dir() and not is_link(BUNDLE) and BUNDLE.resolve().parent == (Path.home() / 'Desktop').resolve(strict=True), 'Geprüfter Desktop-Ordner fehlt')
    report = json.loads((BUNDLE / 'PRUEFBERICHT.json').read_text(encoding='utf-8'))
    checkpoint = json.loads((ROOT / 'build/winter-logo-source.json').read_text(encoding='utf-8'))
    sources = report.get('sources')
    require(report.get('revision') == 'v0.1.4-Winter-Logo' and report.get('full_tests_passed') is True and report.get('gta_live_test_performed') is False, 'Prüfbericht ungültig')
    require(isinstance(sources, dict) and sources == checkpoint.get('files') == files_to_include() and len(sources) > 4000, 'Quellmanifest weicht ab')
    for name, digest in sources.items():
        path = BUNDLE / 'Quellcode' / name
        require(allowed(name) and re.fullmatch(r'[0-9a-f]{64}', digest) and path.is_file() and not is_link(path)
                and path.resolve().is_relative_to(BUNDLE.resolve()) and sha(path) == digest, 'Quellstand weicht ab: ' + name)
    require(sha(BUNDLE / 'NLBinder.asi') == report['asi_sha256'] == sha(ROOT / 'build/Release/NLBinder.asi'), 'ASI unterscheidet sich vom Build')
    for package, source in [('LIESMICH.txt', 'docs/NLBinder-WINTER-LOGO-DE.md'), ('FORUM-CHANGELOG.txt', 'docs/FORUM-CHANGELOG-WINTER-LOGO.txt')]:
        require((BUNDLE / package).read_bytes() == (BUNDLE / 'Quellcode' / source).read_bytes(), 'Dokument weicht ab: ' + package)
    return report

def write(relative, data):
    path = REPO / relative
    require(path.resolve().is_relative_to(REPO.resolve()) and not is_link(path), 'Ungültiger Zielpfad: ' + relative)
    path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(data)

def normalized(data): return data if b'\0' in data[:8000] else data.replace(b'\r\n', b'\n')

def comparison(option):
    value = git('diff', '--cached', option, PARENT, '--', *PROGRAM).stdout
    require(value and not re.search(rb'(?:ghp_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}|-----BEGIN (?:RSA |OPENSSH )?PRIVATE KEY-----)', value), 'Leerer Vergleich oder mögliches Token')
    return value

def prepare():
    report = verify_bundle()
    require(output('remote', 'get-url', 'origin').removesuffix('.git') == URL and output('rev-parse', 'HEAD') == PARENT
            and output('branch', '--show-current') == 'main', 'Unerwarteter Ausgangsstand')
    require(not output('status', '--porcelain=v1', '--untracked-files=all'), 'Veröffentlichungskopie enthält Änderungen')
    refs = remote_refs()
    require(refs['refs/heads/main'] == PARENT and 'refs/tags/' + TAG not in refs and git('show-ref', '--verify', '--quiet', 'refs/tags/' + TAG, check=False).returncode != 0, 'Remote-Stand oder Tag geändert')
    require(not (REPO / DEST).exists() and not STATE.exists() and not ARCHIVE.exists(), 'Ziel existiert bereits')
    with zipfile.ZipFile(ARCHIVE, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name in ('NLBinder.asi', 'LIESMICH.txt', 'FORUM-CHANGELOG.txt', 'PRUEFBERICHT.json'): z.write(BUNDLE / name, 'NLBinder-v0.1.4-Winter-Logo/' + name)
    with zipfile.ZipFile(ARCHIVE) as z:
        require(z.testzip() is None, 'ZIP beschädigt')
        for name in ('NLBinder.asi', 'LIESMICH.txt', 'FORUM-CHANGELOG.txt', 'PRUEFBERICHT.json'):
            require(hashlib.sha256(z.read('NLBinder-v0.1.4-Winter-Logo/' + name)).hexdigest() == sha(BUNDLE / name), 'ZIP weicht ab')
    sources = report['sources']
    for name in sources:
        target = REPO / name
        require(target.resolve().is_relative_to(REPO.resolve()) and not is_link(target), 'Umgeleiteter Zielpfad: ' + name)
        target.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(BUNDLE / 'Quellcode' / name, target)
    tracked = {x.decode('utf-8') for x in git('ls-files', '-z').stdout.split(b'\0') if x}
    retired = sorted(RETIRED & tracked)
    require(not (RETIRED & sources.keys()), 'Entfernte Sprachdateien noch im Paket')
    require(not retired, 'Unerwartete alte Sprachdateien im Hauptzweig; keine automatische Entfernung')
    for name in ('NLBinder.asi', 'LIESMICH.txt', 'FORUM-CHANGELOG.txt', 'PRUEFBERICHT.json'): write(DEST + '/' + name, (BUNDLE / name).read_bytes())
    readme = ('# NLBinder – PerkysBinderChangelog\n\nAktuell: **NLBinder v0.1.4 Winter-Logo**.\n\n'
              '- [Anleitung und Grenzen](docs/NLBinder-WINTER-LOGO-DE.md)\n- [Forum-Changelog](docs/FORUM-CHANGELOG-WINTER-LOGO.txt)\n'
              '- [Aktuelle ASI](dist/NLBinder-v0.1.4-winter-logo/NLBinder.asi)\n- [Prüfbericht](dist/NLBinder-v0.1.4-winter-logo/PRUEFBERICHT.json)\n'
              '- [Änderungen](docs/review/winter-logo-changes.patch)\n- [Änderungsübersicht](docs/review/WINTER-LOGO-DIFFSTAT.txt)\n\nFrühere Versionen und ihre Historie bleiben erhalten.\n')
    write('README.md', readme.encode('utf-8'))
    # Explicit, vetted pathspec list handles ignored generated SDK project
    # files without staging unrelated data or previous release artefacts.
    staged = sorted(sources) + ['README.md'] + [DEST + '/' + x for x in ('NLBinder.asi', 'LIESMICH.txt', 'FORUM-CHANGELOG.txt', 'PRUEFBERICHT.json')]
    git('add', '-f', '--pathspec-from-file=-', '--pathspec-file-nul', data=b''.join(x.encode('utf-8') + b'\0' for x in staged))
    for name, option in COMPARE.items():
        require(not (REPO / name).exists(), 'Vergleich existiert bereits: ' + name); write(name, comparison(option))
    git('add', '--', *COMPARE)
    for name, option in COMPARE.items(): require(git('show', ':' + name).stdout == normalized(comparison(option)), 'Vergleich weicht ab: ' + name)
    changed = [x.decode('utf-8') for x in git('diff', '--cached', '--name-only', '-z').stdout.split(b'\0') if x]
    permitted = set(sources) | set(retired) | set(COMPARE) | set(staged)
    require(changed and set(changed) <= permitted, 'Unerwartete Änderungen im Git-Index')
    for name in changed:
        if name in retired: continue
        expected = (REPO / name).read_bytes() if name in COMPARE or name == 'README.md' or name.startswith(DEST + '/') else (BUNDLE / 'Quellcode' / name).read_bytes()
        require(git('show', ':' + name).stdout == normalized(expected), 'Index weicht ab: ' + name)
    require(not output('diff', '--name-only') and not output('ls-files', '--others', '--exclude-standard'), 'Nicht vorbereitete Änderungen im Checkout')
    verify_bundle()
    state = {'parent': PARENT, 'tree': output('write-tree'), 'tag': TAG, 'asi_sha256': report['asi_sha256'],
             'report_sha256': sha(BUNDLE / 'PRUEFBERICHT.json'), 'archive_sha256': sha(ARCHIVE), 'changed_paths': len(changed)}
    STATE.write_text(json.dumps(state, indent=2) + '\n', encoding='utf-8'); print(json.dumps(state, indent=2))

def publish():
    state = json.loads(STATE.read_text(encoding='utf-8')); report = verify_bundle()
    require(state.get('parent') == PARENT and state.get('tag') == TAG and state['asi_sha256'] == report['asi_sha256']
            and state['report_sha256'] == sha(BUNDLE / 'PRUEFBERICHT.json') and state['archive_sha256'] == sha(ARCHIVE), 'Vorbereiteter Stand geändert')
    token = credentials(); user = api(token, 'https://api.github.com/user')
    require(user.get('login', '').casefold() == 'kobiro57', 'Falscher GitHub-Account')
    head, refs = output('rev-parse', 'HEAD'), remote_refs()
    if head == PARENT:
        require(refs['refs/heads/main'] == PARENT and 'refs/tags/' + TAG not in refs and output('write-tree') == state['tree']
                and not output('diff', '--name-only') and not output('ls-files', '--others', '--exclude-standard'), 'Remote oder Index geändert')
        email = str(user['id']) + '+' + user['login'] + '@users.noreply.github.com'
        git('-c', 'user.name=' + user['login'], '-c', 'user.email=' + email, 'commit', '-m', 'v0.1.4 winter: update logo, NPC filter and wanted overlay')
        head = output('rev-parse', 'HEAD')
    require(output('rev-parse', 'HEAD^') == PARENT and output('rev-parse', 'HEAD^{tree}') == state['tree'] and not output('status', '--porcelain=v1', '--untracked-files=all'), 'Commit weicht ab')
    if git('show-ref', '--verify', '--quiet', 'refs/tags/' + TAG, check=False).returncode: git('tag', TAG, head)
    require(output('rev-parse', 'refs/tags/' + TAG + '^{commit}') == head, 'Tag weicht ab')
    refs = remote_refs()
    if refs['refs/heads/main'] == PARENT and 'refs/tags/' + TAG not in refs: git('push', '--atomic', 'origin', 'HEAD:main', 'refs/tags/' + TAG)
    else: require(refs['refs/heads/main'] == head and refs.get('refs/tags/' + TAG) == head, 'Remote unabhängig geändert')
    require(api(token, API + '/commits/main')['sha'] == head, 'Remote-Commit weicht ab')
    release = next((x for x in api(token, API + '/releases?per_page=100') if x['tag_name'] == TAG), None)
    if release is None:
        body = (BUNDLE / 'FORUM-CHANGELOG.txt').read_text(encoding='utf-8-sig') + '\nASI SHA-256: `' + state['asi_sha256'] + '`\n'
        release = api(token, API + '/releases', 'POST', {'tag_name': TAG, 'target_commitish': head, 'name': 'NLBinder v0.1.4 Winter-Logo', 'body': body, 'draft': False, 'prerelease': False})
    assets = api(token, API + '/releases/' + str(release['id']) + '/assets')
    asset = next((x for x in assets if x['name'] == ARCHIVE.name), None)
    if asset is None:
        url = 'https://uploads.github.com/repos/Kobiro57/PerkysBinderChangelog/releases/' + str(release['id']) + '/assets?name=' + ARCHIVE.name
        asset = api(token, url, 'POST', ARCHIVE.read_bytes(), 'application/zip')
    require(asset.get('state') == 'uploaded' and asset.get('size') == ARCHIVE.stat().st_size and asset.get('digest') == 'sha256:' + state['archive_sha256'], 'Asset nicht verifiziert')
    result = {'published': True, 'commit': head, 'tag': TAG, 'release_url': release['html_url'], 'download_url': asset['browser_download_url'], 'asi_sha256': state['asi_sha256']}
    (ROOT / 'build/winter-logo-github-published.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8'); print(json.dumps(result, indent=2))

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__); parser.add_argument('mode', choices=('prepare', 'publish'))
    prepare() if parser.parse_args().mode == 'prepare' else publish()
