# Offline tests for WicFix-Setup.exe. Run after build.cmd, setup\build_setup.cmd and setup\build_setup.cmd test:
import ctypes, hashlib, io, json, os, re, shutil, stat, struct, subprocess, sys, winreg

SETUP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))          # wicfix\setup
DLL = os.path.join(os.path.dirname(SETUP), 'out', 'version.dll')              # wicfix\out\version.dll
WORK = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(os.environ['TEMP'], 'wicfix-setup-tests')
ORIG = os.environ.get('WICFIX_ORIG_EXE') or os.path.join(os.path.dirname(SETUP), 'backup_laa', 'wic.exe.original')
REL = os.path.join(WORK, 'rel')
GAMES = os.path.join(WORK, 'games')
os.makedirs(WORK, exist_ok=True)
OEM = 'cp%d' % ctypes.windll.kernel32.GetOEMCP()
MD5_GOG, MD5_LAA = 'bf7ed37ac029cc3dc503df13e4a83d99', '7a5b95b052e794429760f55321577a27'
fails = []
log = io.open(os.path.join(WORK, 'transcript.txt'), 'w', encoding='utf-8')

def md5(p): return hashlib.md5(open(p, 'rb').read()).hexdigest()
def out(s=''):
    print(s); log.write(s + '\n')
def check(name, cond, extra=''):
    out(('PASS ' if cond else 'FAIL ') + name + ((' - ' + extra) if extra and not cond else ''))
    if not cond: fails.append(name)

def make_exe(path, kind):
    b = bytearray(open(ORIG, 'rb').read())
    if kind in ('laa', 'otherlaa'): b[0x126] |= 0x20
    if kind == 'otherlaa': struct.pack_into('<I', b, 0x168, 0x00A72E4F)
    if kind == 'variant': b[0x500000] ^= 0xFF
    if kind == 'badstamp': struct.pack_into('<I', b, 0x110 + 8, 0x4A2F7510)
    open(path, 'wb').write(bytes(b))

def make_game(name, kind='orig', lang='english'):
    d = os.path.join(GAMES, name)
    if os.path.exists(d):
        for root, dirs, files in os.walk(d):
            for f in files: os.chmod(os.path.join(root, f), stat.S_IWRITE)
        shutil.rmtree(d)
    os.makedirs(d)
    make_exe(os.path.join(d, 'wic.exe'), kind)
    with io.open(os.path.join(d, 'goggame-1438332414.info'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('{\n\t"version" : 1,\n\t"gameId" : "1438332414",\n\t"language"         : "%s",\n\t"name"             : "World in Conflict: Complete Edition"\n}\n' % lang)
    return d

def listing(d):
    r = {}
    for root, dirs, files in os.walk(d):
        for f in files:
            p = os.path.join(root, f)
            r[os.path.relpath(p, d)] = (md5(p), bool(os.stat(p).st_file_attributes & stat.FILE_ATTRIBUTE_READONLY))
    return r

def state(d):
    p = os.path.join(d, 'WicFix-Backup', 'setup-state.ini')
    if not os.path.exists(p): return None
    s = {}
    for l in io.open(p, encoding='utf-8').read().splitlines():
        if '=' in l and not l.startswith(';'): k, v = l.split('=', 1); s[k] = v
    return s

def rmtree_rw(d):
    if not os.path.exists(d): return
    for root, dirs, files in os.walk(d):
        for f in files: os.chmod(os.path.join(root, f), stat.S_IWRITE)
    shutil.rmtree(d)

HOME, ONEDRIVE = os.path.join(WORK, 'home'), os.path.join(WORK, 'onedrive')
rmtree_rw(HOME); rmtree_rw(ONEDRIVE)
os.makedirs(os.path.join(HOME, 'Documents')); os.makedirs(ONEDRIVE)
ENV = dict(os.environ, USERPROFILE=HOME, OneDrive=ONEDRIVE)
REALDOCS = [os.path.join(os.environ.get('USERPROFILE', 'C:\\nope'), 'Documents', 'World in Conflict')]
if os.environ.get('OneDrive'):
    REALDOCS += [os.path.join(os.environ['OneDrive'], s, 'World in Conflict') for s in ('Documents', 'Dokumente')]
def real_logs():
    return {p: md5(p) for d in REALDOCS for p in (os.path.join(d, 'wicfix.log'), os.path.join(d, 'wicdebug.log')) if os.path.exists(p)}
REAL0 = real_logs()

def run(args, stdin=None, script=None, title='', env=None):
    cmd = [script or os.path.join(REL, 'WicFix-Setup.exe')] + args
    p = subprocess.run(cmd, input=(stdin or '').encode(OEM), capture_output=True, timeout=300, env=dict(ENV, **(env or {})))
    text = p.stdout.decode(OEM, 'replace') + p.stderr.decode(OEM, 'replace')
    out('---- %s  [%s] exit %d' % (title, ' '.join(args), p.returncode))
    for l in text.splitlines():
        if l.strip(): out('   | ' + l.rstrip())
    return p.returncode, text

def base(g, extra=()):
    return ['-GamePath', g, '-Yes', '-NoRegistry'] + list(extra)

# ---------------------------------------------------------------- release folder
if os.path.exists(REL): shutil.rmtree(REL)
os.makedirs(REL)
for f in ('WicFix-Setup.exe', 'WicFix-Setup-test.exe'): shutil.copy(os.path.join(os.path.dirname(DLL), f), REL)
DLLMD5 = md5(DLL)
VER = re.search(r'Ver = "([\d.]+)"', io.open(os.path.join(SETUP, 'Engine.cs'), encoding='utf-8').read()).group(1)
check('version.dll and setup have the same version', VER.encode('utf-16-le') in open(DLL, 'rb').read(), VER)
out('release folder %s, version.dll md5 %s' % (REL, DLLMD5))

# ---------------------------------------------------------------- 1-6: normal GOG exe: check, install, update, uninstall, reinstall
g = make_game('gog')
before = listing(g)
rc, t = run(['-Mode', 'Check'] + base(g), title='T1 check fresh')
check('T1 exit 0', rc == 0); check('T1 GOG without LAA', 'supported, without 4 GB patch' in t); check('T1 not installed', 'WicFix is not installed' in t)
check('T1 nothing changed', listing(g) == before)

rc, t = run(['-Mode', 'Install'] + base(g), title='T2 install')
s = state(g)
check('T2 exit 0', rc == 0, str(rc))
check('T2 exe md5 = GOG+LAA', md5(os.path.join(g, 'wic.exe')) == MD5_LAA)
check('T2 backup = GOG original', md5(os.path.join(g, 'WicFix-Backup', 'wic.exe.orig')) == MD5_GOG)
check('T2 version.dll copied', md5(os.path.join(g, 'version.dll')) == DLLMD5)
check('T2 no wicfix.ini written', not os.path.exists(os.path.join(g, 'wicfix.ini')))
check('T2 state', s and s.get('laaBySetup') == '1' and s.get('exeMd5Before') == MD5_GOG and s.get('exeMd5After') == MD5_LAA
      and s.get('readOnlyBefore') == '0' and s.get('versionDll') == '1' and s.get('setupVersion') == VER and s.get('exeBackup') == 'wic.exe.orig', str(s))
check('T2 GPU skipped', 'GPU preference: skipped (-NoRegistry)' in t)

rc, t = run(['-Mode', 'Check'] + base(g), title='T3 check installed')
check('T3 exit 0 + installed + LAA by setup', rc == 0 and 'is installed (version.dll)' in t and '4 GB patch set by the setup' in t)

snap = listing(g); s_before = state(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T4 install again (update, nothing to do)')
s2 = state(g); s2.pop('date', None); s_before.pop('date', None)
snap2 = listing(g); snap2.pop(os.path.join('WicFix-Backup', 'setup-state.ini')); snap.pop(os.path.join('WicFix-Backup', 'setup-state.ini'))
check('T4 exit 0, files unchanged, state unchanged', rc == 0 and snap == snap2 and s2 == s_before, str(s2))
check('T4 reports already set/installed', 'already set' in t and 'already installed' in t)

open(os.path.join(g, 'wicfix.ini'), 'w').write('[WicFix]\nLanguage=auto\n')
open(os.path.join(g, 'wicfix.log'), 'w').write('log\n')
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T5 uninstall (keep ini = default)')
after = listing(g)
check('T5 exit 0', rc == 0)
check('T5 exe restored to GOG original', md5(os.path.join(g, 'wic.exe')) == MD5_GOG)
check('T5 version.dll gone, backup folder gone', not os.path.exists(os.path.join(g, 'version.dll')) and not os.path.exists(os.path.join(g, 'WicFix-Backup')))
check('T5 ini+log kept', os.path.exists(os.path.join(g, 'wicfix.ini')) and os.path.exists(os.path.join(g, 'wicfix.log')))
check('T5 no DocumentsFolder hint without the setting', 'DocumentsFolder' not in t)
after.pop('wicfix.ini'); after.pop('wicfix.log')
check('T5 folder = before install (+ini/log)', after == before)

rc, t = run(['-Mode', 'Install'] + base(g), title='T6 reinstall')
check('T6 exit 0 + LAA again', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA)
# uninstall interactively: confirm folder = y, keep ini/logs = n
rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-NoRegistry'], stdin='y\nn\n', title='T6b uninstall, answers y / n (delete ini+logs)')
check('T6b exit 0, ini+log deleted, exe original', rc == 0 and not os.path.exists(os.path.join(g, 'wicfix.ini'))
      and not os.path.exists(os.path.join(g, 'wicfix.log')) and md5(os.path.join(g, 'wic.exe')) == MD5_GOG)
check('T6b folder = before install', listing(g) == before)

# ---------------------------------------------------------------- 7: exe already LAA
g = make_game('laa', 'laa')
check('T7 test exe md5 = 7a5b95b0', md5(os.path.join(g, 'wic.exe')) == MD5_LAA)
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T7 install on an LAA exe')
s = state(g)
check('T7 exit 0, exe unchanged, no backup', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA and not os.path.exists(os.path.join(g, 'WicFix-Backup', 'wic.exe.orig')))
check('T7 state laaBySetup=0', s and s.get('laaBySetup') == '0', str(s))
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T7b uninstall')
check('T7b exe still LAA (not set by setup), folder = before', rc == 0 and listing(g) == before)

g = make_game('otherlaa', 'otherlaa')
rc, t = run(['-Mode', 'Check'] + base(g), title='T8 check exe from another LAA tool')
check('T8 recognised as GOG changed by another tool', rc == 0 and 'header changed by another tool' in t and 'with 4 GB patch' in t)

# ---------------------------------------------------------------- 9: one changed byte elsewhere (warn path)
g = make_game('variant', 'variant')
vmd5 = md5(os.path.join(g, 'wic.exe'))
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T9 install on a changed exe with -Yes (default = no)')
check('T9 exit 1, warned, nothing changed', rc == 1 and 'not the tested GOG file' in t and 'nothing was changed' in t and listing(g) == before)
rc, t = run(['-Mode', 'Install', '-GamePath', g, '-NoRegistry'], stdin='y\ny\ny\n', title='T9b same, answers y (folder) / y (install anyway) / y (LAA)')
b = bytearray(open(os.path.join(g, 'wic.exe'), 'rb').read()); b[0x126] &= 0xDF
check('T9b exit 0, LAA set, only bit 0x20 at 0x126 differs', rc == 0 and open(os.path.join(g, 'wic.exe'), 'rb').read()[0x126] == 0x23
      and hashlib.md5(bytes(b)).hexdigest() == vmd5 and md5(os.path.join(g, 'WicFix-Backup', 'wic.exe.orig')) == vmd5)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T9c uninstall')
check('T9c restored, folder = before', rc == 0 and listing(g) == before)

# ---------------------------------------------------------------- 10: wrong TimeDateStamp (abort)
g = make_game('badstamp', 'badstamp')
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T10 install on an exe with another TimeDateStamp')
check('T10 exit 1, unsupported, nothing changed', rc == 1 and 'not supported (TimeDateStamp 0x4A2F7510' in t and listing(g) == before)
rc, t = run(['-Mode', 'Check'] + base(g), title='T10b check')
check('T10b check exit 1', rc == 1)

# ---------------------------------------------------------------- 11: foreign version.dll
g = make_game('foreign')
sysdll = os.path.join(os.environ['SystemRoot'], 'SysWOW64', 'version.dll')
shutil.copy(sysdll, os.path.join(g, 'version.dll'))
fmd5 = md5(sysdll)
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T11 install over a foreign version.dll')
check('T11 exit 0, foreign moved to backup, WicFix in place', rc == 0 and md5(os.path.join(g, 'WicFix-Backup', 'version.dll.foreign')) == fmd5
      and md5(os.path.join(g, 'version.dll')) == DLLMD5 and state(g).get('foreignVersionDll') == 'version.dll.foreign')
check('T11 warned', 'Another program' in t and 'Microsoft' in t)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T11b uninstall')
check('T11b foreign version.dll restored, folder = before', rc == 0 and listing(g) == before)
# answer "no" to the foreign question: nothing may change
rc, t = run(['-Mode', 'Install', '-GamePath', g, '-NoRegistry'], stdin='y\nn\n', title='T11c install, answer n to the foreign version.dll')
check('T11c exit 1, nothing changed', rc == 1 and listing(g) == before)

# ---------------------------------------------------------------- 12: read-only wic.exe
g = make_game('readonly')
os.chmod(os.path.join(g, 'wic.exe'), stat.S_IREAD)
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T12 install with a read-only wic.exe')
ro = bool(os.stat(os.path.join(g, 'wic.exe')).st_file_attributes & stat.FILE_ATTRIBUTE_READONLY)
check('T12 exit 0, LAA, read-only kept, state readOnlyBefore=1', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA and ro and state(g).get('readOnlyBefore') == '1')
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T12b uninstall')
check('T12b folder = before (exe original + read-only)', rc == 0 and listing(g) == before)

# ---------------------------------------------------------------- 13: setup started from the game folder
g = make_game('ingame')
shutil.copy(os.path.join(REL, 'WicFix-Setup.exe'), g)
rc, t = run(['-Mode', 'Install', '-Yes', '-NoRegistry'], script=os.path.join(g, 'WicFix-Setup.exe'), title='T13 install, setup inside the game folder (no -GamePath)')
check('T13 exit 0, found its own folder, dll in place, LAA', rc == 0 and ('Game folder: ' + g) in t and md5(os.path.join(g, 'version.dll')) == DLLMD5 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA)
rc, t = run(['-Mode', 'Uninstall', '-Yes', '-NoRegistry'], script=os.path.join(g, 'WicFix-Setup.exe'), title='T13b uninstall from the game folder')
check('T13b exit 0, dll removed', rc == 0 and not os.path.exists(os.path.join(g, 'version.dll')))

# ---------------------------------------------------------------- 14: German texts from goggame-*.info
g = make_game('german', lang='german')
rc, t = run(['-Mode', 'Check'] + base(g), title='T14 check, game language german')
check('T14 German output with umlauts', rc == 0 and 'Nur geprüft: nichts wurde geändert.' in t and 'unterstützt' in t, t[-300:])

# ---------------------------------------------------------------- 15: GOG repair after install, then a "GOG update"
g = make_game('repair')
rc, t = run(['-Mode', 'Install'] + base(g), title='T15 install')
make_exe(os.path.join(g, 'wic.exe'), 'orig')
rc, t = run(['-Mode', 'Install'] + base(g), title='T15b install again after a repair')
check('T15b LAA again, backup reused', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA and 'Backup present' in t
      and sorted(os.listdir(os.path.join(g, 'WicFix-Backup'))) == ['setup-state.ini', 'wic.exe.orig'])
make_exe(os.path.join(g, 'wic.exe'), 'variant')
newmd5 = md5(os.path.join(g, 'wic.exe'))
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T15c uninstall after the exe was replaced')
check('T15c exe left alone, backup + state kept, dll removed', rc == 0 and md5(os.path.join(g, 'wic.exe')) == newmd5 and 'never replaced' in t
      and os.path.exists(os.path.join(g, 'WicFix-Backup', 'wic.exe.orig')) and state(g) is not None and not os.path.exists(os.path.join(g, 'version.dll')))

# ---------------------------------------------------------------- 16: registry steps on fake paths only (HKCU)
GPUK = r'Software\Microsoft\DirectX\UserGpuPreferences'
LAYK = r'Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers'
def regget(key, name):
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, key) as k: return winreg.QueryValueEx(k, name)[0]
    except FileNotFoundError: return None
def regset(key, name, v):
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, key) as k:
        if v is None:
            try: winreg.DeleteValue(k, name)
            except FileNotFoundError: pass
        else: winreg.SetValueEx(k, name, 0, winreg.REG_SZ, v)
g = make_game('registry')
exe = os.path.join(g, 'wic.exe')
check('T16 fake path has no values yet', regget(GPUK, exe) is None and regget(LAYK, exe) is None)
regset(GPUK, exe, 'AppStatus=0;'); regset(LAYK, exe, '~ WINXPSP3 HIGHDPIAWARE')
try:
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T16 install with registry steps (fake path)')
    s = state(g)
    check('T16 GPU merged', regget(GPUK, exe) == 'AppStatus=0;GpuPreference=2;', str(regget(GPUK, exe)))
    check('T16 foreign layer removed, GOG + marker kept', regget(LAYK, exe) == '~ HIGHDPIAWARE', str(regget(LAYK, exe)))
    check('T16 state', s.get('gpuPrefOld') == 'AppStatus=0;' and s.get('gpuPrefNew') == 'AppStatus=0;GpuPreference=2;'
          and s.get('layersHKCUOld') == '~ WINXPSP3 HIGHDPIAWARE' and s.get('layersHKCUNew') == '~ HIGHDPIAWARE', str(s))
    rc, t = run(['-Mode', 'Check', '-GamePath', g, '-Yes'], title='T16b check with registry')
    check('T16b check shows high performance', 'uses the high-performance graphics chip' in t)
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T16c uninstall with registry')
    check('T16c registry restored exactly', regget(GPUK, exe) == 'AppStatus=0;' and regget(LAYK, exe) == '~ WINXPSP3 HIGHDPIAWARE')
    check('T16c backup folder gone', not os.path.exists(os.path.join(g, 'WicFix-Backup')))
    regset(GPUK, exe, 'GpuPreference=1;'); regset(LAYK, exe, None)
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T16d install, existing GpuPreference=1')
    check('T16d GpuPreference=1 kept, nothing recorded', regget(GPUK, exe) == 'GpuPreference=1;' and 'gpuPrefNew' not in state(g))
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T16e uninstall')
    check('T16e GpuPreference=1 still there', regget(GPUK, exe) == 'GpuPreference=1;')
    regset(GPUK, exe, None)
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T16f install, no GPU value before')
    check('T16f created GpuPreference=2;', regget(GPUK, exe) == 'GpuPreference=2;' and state(g).get('gpuPrefOld') == '(none)')
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T16g uninstall')
    check('T16g value deleted again', regget(GPUK, exe) is None)
finally:
    regset(GPUK, exe, None); regset(LAYK, exe, None)
    check('T16 cleanup: fake values deleted', regget(GPUK, exe) is None and regget(LAYK, exe) is None)

g = make_game('child')
before = listing(g)
req = os.path.join(WORK, 'child-req.json'); res = os.path.join(WORK, 'child-res.txt')
json.dump({'Mode': 'Install', 'Game': g, 'De': False, 'Plan': {'Laa': True}, 'State': {'date': '', 'setupVersion': ''}}, open(req, 'w', encoding='utf-8'))
if os.path.exists(res): os.remove(res)
rc, t = run(['-Elevated', '-RequestFile', req, '-ResultFile', res], title='T17 elevated part: Install')
r = io.open(res, encoding='utf-8').read() if os.path.exists(res) else ''
out('   result file: ' + r.replace('\n', ' / ')[:600])
check('T17 rc 0, result file #rc=0, LAA + dll', rc == 0 and r.startswith('#rc=0') and md5(os.path.join(g, 'wic.exe')) == MD5_LAA and md5(os.path.join(g, 'version.dll')) == DLLMD5)
json.dump({'Mode': 'Uninstall', 'Game': g, 'De': True, 'Plan': {'KeepIni': True}, 'State': state(g)}, open(req, 'w', encoding='utf-8'))
os.remove(res)
rc, t = run(['-Elevated', '-RequestFile', req, '-ResultFile', res], title='T17b elevated part: Uninstall (German)')
r = io.open(res, encoding='utf-8').read() if os.path.exists(res) else ''
out('   result file: ' + r.replace('\n', ' / ')[:600])
check('T17b rc 0, German result, folder = before', rc == 0 and r.startswith('#rc=0') and 'wiederhergestellt' in r and listing(g) == before)
os.remove(req); os.remove(res)

g = make_game('launcher')
rc, t = run(['-Yes', '-NoRegistry'], title='T18c -Yes without -Mode')
check('T18c exit 1', rc == 1 and 'WicFix-Setup -Mode Install|Uninstall|Check' in t)
shutil.copy(DLL, os.path.join(g, 'version.dll'))
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T18d uninstall without a state file (manual install)')
check('T18d dll removed, exe untouched, no backup folder', rc == 0 and 'No setup file' in t and not os.path.exists(os.path.join(g, 'version.dll'))
      and md5(os.path.join(g, 'wic.exe')) == MD5_GOG and not os.path.exists(os.path.join(g, 'WicFix-Backup')))
rc, t = run(['-Mode', 'Install', '-GamePath', os.path.join(GAMES, 'nope'), '-Yes', '-NoRegistry'], title='T18e wrong -GamePath')
check('T18e exit 1', rc == 1 and 'No wic.exe in' in t)

g = make_game('running')
fp = os.path.join(WORK, 'fakeproc'); os.makedirs(fp, exist_ok=True)
fake = os.path.join(fp, 'wic_ds.exe'); shutil.copy(os.path.join(os.environ['SystemRoot'], 'System32', 'cmd.exe'), fake)
before = listing(g)
proc = subprocess.Popen([fake, '/c', 'ping -n 60 127.0.0.1 >nul'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    rc, t = run(['-Mode', 'Install'] + base(g), title='T19 install while a process named wic_ds.exe runs')
    check('T19 exit 1, refused, nothing changed', rc == 1 and 'still running (wic_ds.exe)' in t and listing(g) == before)
    rc, t = run(['-Mode', 'Check'] + base(g), title='T19b check while it runs')
    check('T19b check only warns', rc == 0 and 'The game is running (wic_ds.exe)' in t)
finally:
    subprocess.run(['taskkill', '/F', '/T', '/PID', str(proc.pid)], capture_output=True); proc.wait()

g = make_game('locked')
before = listing(g)
h = open(os.path.join(g, 'wic.exe'), 'rb')
try:
    rc, t = run(['-Mode', 'Install'] + base(g), title='T20 install while wic.exe is held open (LAA write fails)')
finally:
    h.close()
s = state(g)
check('T20 exit 2, LAA failed, exe unchanged, dll installed, laaBySetup=0', rc == 2 and '4 GB patch failed' in t and 'wic.exe is unchanged' in t
      and md5(os.path.join(g, 'wic.exe')) == MD5_GOG and md5(os.path.join(g, 'version.dll')) == DLLMD5 and s.get('laaBySetup') == '0', str(s))
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T20b uninstall')
check('T20b folder = before (redundant exe backup removed)', rc == 0 and listing(g) == before)

# ---------------------------------------------------------------- 21: read-only checks + an existing wicfix.ini stays untouched
g = make_game('checks')
ini = os.path.join(g, 'wicfix.ini')
with io.open(ini, 'w', encoding='utf-8', newline='\r\n') as f: f.write('[WicFix]\nLanguage=auto\nDocumentsFolder=UserData\n')
inimd5 = md5(ini)
optd = os.path.join(g, 'UserData', 'World in Conflict'); os.makedirs(optd)
optf = os.path.join(optd, 'Game Options.txt'); open(optf, 'w').write('x'); os.chmod(optf, stat.S_IREAD)
open(os.path.join(g, 'wic_cl_hook.dll'), 'wb').write(b'MZ'); open(os.path.join(g, 'dbghelp_old.dll'), 'wb').write(b'MZ')
rc, t = run(['-Mode', 'Check'] + base(g), title='T21 check: Nukem9 files, read-only Game Options.txt (DocumentsFolder), wicfix.ini')
check('T21 warnings shown', rc == 0 and 'wic_cl_hook.dll found' in t and 'dbghelp_old.dll found' in t and 'Game Options.txt" is read-only' in t and 'wicfix.ini present' in t)
rc, t = run(['-Mode', 'Install'] + base(g), title='T21b install keeps the existing wicfix.ini')
check('T21b wicfix.ini untouched', rc == 0 and md5(ini) == inimd5)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T21c uninstall (keep = default)')
check('T21c wicfix.ini untouched, Game Options.txt still read-only', rc == 0 and md5(ini) == inimd5 and not os.access(optf, os.W_OK))

def write_ini(g, text):
    with io.open(os.path.join(g, 'wicfix.ini'), 'w', encoding='mbcs', newline='\r\n') as f: f.write(text)
def ro_options(docs):
    d = os.path.join(docs, 'World in Conflict'); os.makedirs(d, exist_ok=True)
    f = os.path.join(d, 'Game Options.txt'); open(f, 'w').write('x'); os.chmod(f, stat.S_IREAD)
    return f
def flat(t): return ' '.join(t.split())
NOMOVE = 'does not move any files'

DOCS = os.path.join(WORK, 'docs with space'); rmtree_rw(DOCS)
docs = os.path.join(DOCS, 'My Saves')
optq = ro_options(docs)
g = make_game('quoted')
write_ini(g, '[WicFix]\nLanguage=auto\nDocumentsFolder="%s"\n' % docs)
rc, t = run(['-Mode', 'Check'] + base(g), title='T22 check, quoted DocumentsFolder with spaces')
check('T22 check exit 0, no error, read-only Game Options.txt found in the quoted folder',
      rc == 0 and 'Unexpected error' not in t and ('read-only (%s)' % optq) in flat(t), t[-400:])
rc, t = run(['-Mode', 'Install'] + base(g), title='T22b install, quoted DocumentsFolder')
check('T22b install exit 0, dll installed', rc == 0 and 'Unexpected error' not in t and md5(os.path.join(g, 'version.dll')) == DLLMD5)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T22c uninstall, quoted DocumentsFolder elsewhere')
check('T22c uninstall names the data folder, moves nothing', rc == 0 and os.path.dirname(optq) in flat(t) and NOMOVE in flat(t)
      and os.path.exists(optq) and not os.access(optq, os.W_OK))
g = make_game('envvar')
write_ini(g, "[WicFix]\nDocumentsFolder = '%WICTEST_DOCS%\\My Saves\\' \n")
rc, t = run(['-Mode', 'Check'] + base(g), title='T22d check, DocumentsFolder with an environment variable', env={'WICTEST_DOCS': DOCS})
check('T22d env var expanded', rc == 0 and ('read-only (%s)' % optq) in flat(t), t[-400:])
g = make_game('othersection')
write_ini(g, '[Other]\nDocumentsFolder=%s\n[WicFix]\nLanguage=auto\n' % docs)
rc, t = run(['-Mode', 'Check'] + base(g), title='T22e check, DocumentsFolder only in another section')
check('T22e other section ignored', rc == 0 and optq not in flat(t))
write_ini(g, '[WicFix]\nDocumentsFolder="D:\\a|b<c>"\n')
rc, t = run(['-Mode', 'Check'] + base(g), title='T22f check, invalid DocumentsFolder')
rc2, t2 = run(['-Mode', 'Install'] + base(g), title='T22g install, invalid DocumentsFolder')
check('T22f/g invalid value: check and install still run', rc == 0 and rc2 == 0 and 'Unexpected error' not in t + t2)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T22h uninstall, invalid DocumentsFolder')
check('T22h uninstall exit 0, no hint', rc == 0 and NOMOVE not in flat(t))

g = make_game('docmove')
write_ini(g, '[WicFix]\nLanguage=auto\nDocumentsFolder=UserData\n')
ud = os.path.join(g, 'UserData', 'World in Conflict'); os.makedirs(os.path.join(ud, 'Savegames'))
open(os.path.join(ud, 'Player Profile.txt'), 'w').write('p'); open(os.path.join(ud, 'Savegames', 'a.sav'), 'w').write('s')
udl = listing(os.path.join(g, 'UserData'))
target = os.path.join(HOME, 'Documents', 'World in Conflict')
run(['-Mode', 'Install'] + base(g), title='T23 install')
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T23b uninstall (keep ini), DocumentsFolder=UserData')
check('T23b warns: data in UserData, game uses Documents again, copy to ..., nothing moved',
      rc == 0 and ('are in %s' % ud) in flat(t) and target in flat(t) and NOMOVE in flat(t) and 'wicfix.ini keeps the setting' in flat(t)
      and listing(os.path.join(g, 'UserData')) == udl and os.path.exists(os.path.join(g, 'wicfix.ini')), t[-700:])
run(['-Mode', 'Install'] + base(g), title='T23c install again')
rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-NoRegistry'], stdin='y\nn\n', title='T23d uninstall, delete ini (answers y / n)')
check('T23d hint still shown after the ini is deleted, nothing moved', rc == 0 and ('are in %s' % ud) in flat(t) and NOMOVE in flat(t)
      and 'wicfix.ini keeps the setting' not in flat(t) and not os.path.exists(os.path.join(g, 'wicfix.ini')) and listing(os.path.join(g, 'UserData')) == udl)
g = make_game('docmove-empty')
write_ini(g, '[WicFix]\nDocumentsFolder=UserData\n')
run(['-Mode', 'Install'] + base(g), title='T23e install, DocumentsFolder without a World in Conflict folder')
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T23f uninstall')
check('T23f no hint when that folder holds no game data', rc == 0 and NOMOVE not in flat(t))

def dll_with_major(dst, major):
    b = bytearray(open(DLL, 'rb').read())
    i = b.find(b'\xbd\x04\xef\xfe')            # VS_FIXEDFILEINFO.dwSignature
    ms = struct.unpack_from('<I', b, i + 8)[0]
    old, minor = ms >> 16, ms & 0xFFFF
    assert i > 0 and old < 10 and major < 10
    for off in (8, 16): struct.pack_into('<I', b, i + off, (major << 16) | minor)   # dwFileVersionMS, dwProductVersionMS
    o, n = ('%d.%d.' % (old, minor)).encode('utf-16-le'), ('%d.%d.' % (major, minor)).encode('utf-16-le')
    hits = bytes(b).count(o)
    open(dst, 'wb').write(bytes(b).replace(o, n))
    return hits, '%d.%d.' % (major, minor)
g = make_game('newer')
hits, nv = dll_with_major(os.path.join(g, 'version.dll'), 9)
newmd5 = md5(os.path.join(g, 'version.dll'))
check('T24 test dll patched (FileVersion string %s...)' % nv, hits >= 1 and newmd5 != DLLMD5)
rc, t = run(['-Mode', 'Install'] + base(g), title='T24b install with -Yes over a newer WicFix')
check('T24b newer dll kept (default no), exit 0, LAA done', rc == 0 and md5(os.path.join(g, 'version.dll')) == newmd5
      and 'is newer than the one of this setup' in t and 'newer WicFix 9.' in t and 'stays installed' in t and md5(os.path.join(g, 'wic.exe')) == MD5_LAA, t[-600:])
rc, t = run(['-Mode', 'Check'] + base(g), title='T24c check shows the newer one')
check('T24c check: installed is newer', rc == 0 and 'is newer than the one of this setup' in t)
rc, t = run(['-Mode', 'Install', '-GamePath', g, '-NoRegistry'], stdin='y\ny\n', title='T24d install, answers y (folder) / y (replace newer)')
bk = [f for f in os.listdir(os.path.join(g, 'WicFix-Backup')) if f.startswith('version.dll.wicfix-')]
check('T24d replaced only on yes, newer saved to WicFix-Backup first', rc == 0 and md5(os.path.join(g, 'version.dll')) == DLLMD5
      and len(bk) == 1 and bk[0].startswith('version.dll.wicfix-9.') and md5(os.path.join(g, 'WicFix-Backup', bk[0])) == newmd5, str(bk))
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T24e uninstall (the saved newer dll stays in WicFix-Backup)')
check('T24e uninstall exit 0, saved dll kept', rc == 0 and md5(os.path.join(g, 'WicFix-Backup', bk[0])) == newmd5 and md5(os.path.join(g, 'wic.exe')) == MD5_GOG)
g = make_game('older')
dll_with_major(os.path.join(g, 'version.dll'), 0)
rc, t = run(['-Mode', 'Install'] + base(g), title='T24f install over an older WicFix (normal update, no question)')
check('T24f older one updated without a question', rc == 0 and md5(os.path.join(g, 'version.dll')) == DLLMD5 and 'WicFix updated: 0.' in t and 'newer' not in t)

g = make_game('layers')
exe = os.path.join(g, 'wic.exe')
check('T25 fake path has no values yet', regget(GPUK, exe) is None and regget(LAYK, exe) is None)
try:
    regset(LAYK, exe, '~ RUNASADMIN WIN7RTM DISABLEDXMAXIMIZEDWINDOWEDMODE DPIUNAWARE GDIDPISCALING')
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T25 install, Layers with a mode and user flags')
    check('T25 only WIN7RTM removed; RUNASADMIN, fullscreen and DPI flags kept', rc == 0 and
          regget(LAYK, exe) == '~ RUNASADMIN DISABLEDXMAXIMIZEDWINDOWEDMODE DPIUNAWARE GDIDPISCALING' and 'These flags stay in any case' in t, str(regget(LAYK, exe)))
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T25b uninstall')
    check('T25b restored', rc == 0 and regget(LAYK, exe) == '~ RUNASADMIN WIN7RTM DISABLEDXMAXIMIZEDWINDOWEDMODE DPIUNAWARE GDIDPISCALING')
    regset(LAYK, exe, '~ RUNASADMIN HIGHDPIAWARE DISABLEDXMAXIMIZEDWINDOWEDMODE DPIUNAWARE')
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T25c install, only harmless flags')
    check('T25c nothing removed or recorded, shown as info', rc == 0 and regget(LAYK, exe) == '~ RUNASADMIN HIGHDPIAWARE DISABLEDXMAXIMIZEDWINDOWEDMODE DPIUNAWARE'
          and 'layersHKCUNew' not in state(g) and 'no compatibility mode' in t)
    run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T25d uninstall')
    regset(LAYK, exe, '256COLOR 640X480 HIGHDPIAWARE WINXPSP2')
    rc, t = run(['-Mode', 'Install', '-GamePath', g, '-Yes'], title='T25e install, colour/resolution modes + XP')
    check('T25e 256COLOR 640X480 WINXPSP2 removed', rc == 0 and regget(LAYK, exe) == 'HIGHDPIAWARE', str(regget(LAYK, exe)))
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-Yes'], title='T25f uninstall')
    check('T25f restored', rc == 0 and regget(LAYK, exe) == '256COLOR 640X480 HIGHDPIAWARE WINXPSP2')
finally:
    regset(GPUK, exe, None); regset(LAYK, exe, None)
    check('T25 cleanup: fake values deleted', regget(GPUK, exe) is None and regget(LAYK, exe) is None)

FB1 = os.path.join(HOME, 'Documents', 'World in Conflict'); FB2 = os.path.join(ONEDRIVE, 'Dokumente', 'World in Conflict')
def done(g, admin, title):
    return run(['-Done', '-GamePath', g] + (['-Admin'] if admin else []), script=os.path.join(REL, 'WicFix-Setup-test.exe'), title=title)
g = make_game('adminpath')
rc, t = done(g, True, 'T26 Done text after the administrator path (not run elevated: function called directly)')
check('T26 admin path: no promise of ini/log in the game folder, log in Documents\\World in Conflict', rc == 0
      and 'in the game folder' not in t and os.path.join(FB1, 'wicfix.log') in flat(t) and 'There is no wicfix.ini' in flat(t), t)
rc, t = done(g, False, 'T26b Done text, normal path')
check('T26b normal path keeps the game-folder text', rc == 0 and 'wicfix.ini (settings) and wicfix.log in the game folder' in flat(t))
os.makedirs(FB1, exist_ok=True); os.makedirs(FB2, exist_ok=True)
try:
    for d, names in ((FB1, ('wicfix.log', 'wicdebug.log', 'Player Profile.txt')), (FB2, ('wicfix.log',))):
        for n in names: open(os.path.join(d, n), 'w').write(n)
    run(['-Mode', 'Install'] + base(g), title='T26c install')
    rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T26d uninstall, keep logs (default)')
    check('T26d fallback logs listed and kept', rc == 0 and 'WicFix logs in Documents' in t and os.path.join(FB2, 'wicfix.log') in flat(t)
          and all(os.path.exists(os.path.join(FB1, n)) for n in ('wicfix.log', 'wicdebug.log')) and os.path.exists(os.path.join(FB2, 'wicfix.log')))
    run(['-Mode', 'Install'] + base(g), title='T26e install again')
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-NoRegistry'], stdin='y\nn\n', title='T26f uninstall, delete ini+logs (answers y / n)')
    check('T26f fallback logs deleted, other game files kept', rc == 0 and not os.path.exists(os.path.join(FB1, 'wicfix.log'))
          and not os.path.exists(os.path.join(FB1, 'wicdebug.log')) and not os.path.exists(os.path.join(FB2, 'wicfix.log'))
          and os.path.exists(os.path.join(FB1, 'Player Profile.txt')))
    new = ['wicfix2.log', 'wicdebug2.log', 'WicFix-Protokolle/wicfix_2026-12-20_15-30-12.log', 'WicFix-Protokolle/wicdebug2_2026-12-20_15-30-12_2.log',
           'WicFix-Protokolle/WicFix-Bericht_2026-12-20_15-30-12.txt', 'WicFix-Logs/wicfix_2026-12-22_10-00-00.log', 'WicFix-Logs/WicFix-Report_2026-12-22_10-00-00.txt']
    def make_new(d, more=()):
        for n in list(new) + list(more):
            p = os.path.join(d, n); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'w').write(n)
    left = lambda d: [n for n in new if os.path.exists(os.path.join(d, n))]
    make_new(g, ['WicFix-Protokolle/notes.txt']); make_new(FB1, ['WicFix/Missions/mine.wicmission'])
    run(['-Mode', 'Install'] + base(g), title='T26h install')
    rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T26i uninstall, keep logs (default)')
    check('T26i everything kept, own missions named', rc == 0 and left(g) == new and left(FB1) == new and os.path.join(FB1, 'WicFix', 'Missions') in flat(t), t)
    run(['-Mode', 'Install'] + base(g), title='T26j install')
    rc, t = run(['-Mode', 'Uninstall', '-GamePath', g, '-NoRegistry'], stdin='y\nn\n', title='T26k uninstall, delete logs (answers y / n)')
    check('T26k logs of 2.x deleted, foreign file and own missions kept', rc == 0 and not left(g) and not left(FB1)
          and os.path.exists(os.path.join(g, 'WicFix-Protokolle', 'notes.txt')) and not os.path.exists(os.path.join(FB1, 'WicFix-Protokolle'))
          and not os.path.exists(os.path.join(g, 'WicFix-Logs')) and not os.path.exists(os.path.join(FB1, 'WicFix-Logs'))
          and os.path.exists(os.path.join(FB1, 'WicFix', 'Missions', 'mine.wicmission')), t)
finally:
    rmtree_rw(FB1); rmtree_rw(os.path.join(ONEDRIVE, 'Dokumente'))
os.makedirs(FB2)
try:
    rc, t = done(g, True, 'T26g Done text, only %OneDrive%\\Dokumente\\World in Conflict exists')
    check('T26g log path = the folder WicFix picks', rc == 0 and os.path.join(FB2, 'wicfix.log') in flat(t), t)
finally:
    rmtree_rw(os.path.join(ONEDRIVE, 'Dokumente'))

g = make_game('repaircheck')
run(['-Mode', 'Install'] + base(g), title='T27 install')
make_exe(os.path.join(g, 'wic.exe'), 'orig')   # Galaxy "Verify / Repair"
snap = listing(g)
rc, t = run(['-Mode', 'Check'] + base(g), title='T27b check after the repair')
check('T27b no "set by the setup" under "without 4 GB patch", asks to run Install again, nothing changed', rc == 0
      and 'without 4 GB patch' in t and 'set by the setup (backup' not in t and 'Please run Install again' in flat(t) and listing(g) == snap)
run(['-Mode', 'Install'] + base(g), title='T27c install again')
rc, t = run(['-Mode', 'Check'] + base(g), title='T27d check after the new install')
check('T27d set by the setup again', rc == 0 and '4 GB patch set by the setup (backup' in t and 'Install again' not in t)
make_exe(os.path.join(g, 'wic.exe'), 'otherlaa')
olmd5 = md5(os.path.join(g, 'wic.exe'))
rc, t = run(['-Mode', 'Check'] + base(g), title='T27e check, exe replaced by one with LAA from elsewhere')
check('T27e not claimed as the setup\'s patch', rc == 0 and 'set by the setup (backup' not in t and 'from elsewhere' in t)
rc, t = run(['-Mode', 'Install'] + base(g), title='T27f install reconciles the state file')
s = state(g)
check('T27f state: laaBySetup=0 for the foreign LAA exe, exe untouched', rc == 0 and s.get('laaBySetup') == '0' and s.get('exeMd5After') == olmd5
      and md5(os.path.join(g, 'wic.exe')) == olmd5, str(s))
rc, t = run(['-Mode', 'Check'] + base(g), title='T27g check: consistent now')
check('T27g no LAA state lines any more', rc == 0 and 'set by the setup (backup' not in t and 'from elsewhere' not in t and 'Install again' not in t)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T27h uninstall leaves the foreign LAA exe alone')
check('T27h exe untouched', rc == 0 and md5(os.path.join(g, 'wic.exe')) == olmd5)

g = make_game('foreign-ro')
shutil.copy(sysdll, os.path.join(g, 'version.dll')); os.chmod(os.path.join(g, 'version.dll'), stat.S_IREAD)
before = listing(g)
rc, t = run(['-Mode', 'Install'] + base(g), title='T28 install over a read-only foreign version.dll')
bf = os.path.join(g, 'WicFix-Backup', 'version.dll.foreign')
check('T28 moved with its read-only flag', rc == 0 and md5(bf) == fmd5 and not os.access(bf, os.W_OK) and md5(os.path.join(g, 'version.dll')) == DLLMD5)
rc, t = run(['-Mode', 'Uninstall'] + base(g), title='T28b uninstall')
check('T28b folder = before (foreign dll back, still read-only)', rc == 0 and listing(g) == before and before['version.dll'][1])

# ---------------------------------------------------------------- 29: the window, off screen
g = make_game('window')
before = listing(g)
shots = os.path.join(WORK, 'shots'); rmtree_rw(shots); os.makedirs(shots)
def window(what, title): return run(['-GamePath', g, '-NoRegistry', '-Shots', what], script=os.path.join(REL, 'WicFix-Setup-test.exe'), title=title)
rc, t = window(shots, 'T29 all pages in both languages, install and uninstall twice')
check('T29 14 pictures, folder = before', rc == 0 and len(os.listdir(shots)) == 14 and listing(g) == before, str(os.listdir(shots)))
rc, t = window('switches-off', 'T29b 4 GB patch switched off, install, check')
check('T29b exe untouched, dll in place, state laaBySetup=0', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_GOG
      and md5(os.path.join(g, 'version.dll')) == DLLMD5 and state(g).get('laaBySetup') == '0')
open(os.path.join(g, 'wicfix.ini'), 'w').write('[WicFix]\n')
rc, t = window('remove-all', 'T29c uninstall with "keep settings" switched off')
check('T29c folder = before, wicfix.ini deleted', rc == 0 and listing(g) == before)

# ---------------------------------------------------------------- 30: the whole way through the second copy with administrator rights
if ctypes.windll.shell32.IsUserAnAdmin():
    g = make_game('via admin')
    before = listing(g)
    tst, force = os.path.join(REL, 'WicFix-Setup-test.exe'), {'FORCE_ADMIN': '1'}
    rc, t = run(['-Mode', 'Install'] + base(g), script=tst, env=force, title='T30 install through the administrator copy')
    check('T30 exit 0, LAA + dll, messages came back', rc == 0 and md5(os.path.join(g, 'wic.exe')) == MD5_LAA and md5(os.path.join(g, 'version.dll')) == DLLMD5
          and 'administrator rights)' in t and '4 GB patch (LAA) set' in t and 'not writable for your Windows account' in flat(t), t)
    rc, t = run(['-Mode', 'Uninstall'] + base(g), script=tst, env=force, title='T30b uninstall through the administrator copy')
    check('T30b exit 0, folder = before', rc == 0 and 'wic.exe restored' in t and listing(g) == before, t)
else:
    out('SKIP T30: not started as administrator')

rmtree_rw(DOCS)
check('real Documents\\World in Conflict logs untouched', real_logs() == REAL0)
out('')
out('FAILED: %s' % fails if fails else 'ALL PASSED')
log.close()
sys.exit(1 if fails else 0)
