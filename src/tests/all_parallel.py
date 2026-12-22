"""Builds and runs everything of build_tests.cmd, but side by side (that file stays the list of the tests).
python -I tests/all_parallel.py  -> one line per test, the full output in tests/out/par/<test>.txt"""
import concurrent.futures, os, re, subprocess, sys, time
here = os.path.dirname(os.path.abspath(__file__)); out = os.path.join(here, 'out'); par = os.path.join(out, 'par')
os.makedirs(par, exist_ok=True)
VC = r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat'
env = {}
p = subprocess.run('call "%s" x86 >nul && set' % VC, shell=True, capture_output=True, text=True, errors='replace')
for l in p.stdout.splitlines():
    if '=' in l: k, v = l.split('=', 1); env[k] = v
WIC = r'E:\GOG\World in Conflict - Complete Edition\wic.exe'
env['WIC'] = WIC
lines = [l.strip() for l in open(os.path.join(here, 'build_tests.cmd'), encoding='utf-8')]
build = [l for l in lines if l.startswith('cl ')]; other = [l for l in lines if l.startswith('call ..')]
for d in ('coop', 'lobby', 'net'): os.makedirs(os.path.join(out, d), exist_ok=True)
def run(cmd, cwd, name, t=280):
    t0 = time.time()
    try:
        r = subprocess.run(cmd, shell=True, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=t)
        o, c = r.stdout.decode('utf-8', 'replace'), r.returncode
    except subprocess.TimeoutExpired as e:
        o, c = (e.stdout or b'').decode('utf-8', 'replace') + '\nTIMEOUT', -1
    open(os.path.join(par, name + '.txt'), 'a', encoding='utf-8').write('> %s\n%s\n' % (cmd, o))
    return cmd, c, o, time.time() - t0
for f in os.listdir(par): os.remove(os.path.join(par, f))
t0 = time.time(); bad = 0
with concurrent.futures.ThreadPoolExecutor(6) as ex:
    for i, (cmd, c, o, dt) in enumerate(ex.map(lambda a: run(a[1].replace(' || exit /b 1', ''), here, 'build%02d' % a[0]), enumerate(build + other))):
        w = [l for l in o.splitlines() if re.search(r'(error|warning) [CL]\w+\d+|fatal', l)]
        if c or w: bad += c != 0; print('BUILD %s: %s\n  %s' % ('FAILED' if c else 'warnings', re.search(r'/Fe(\S+)', cmd).group(1) if '/Fe' in cmd else cmd, '\n  '.join(w[:6])))
print('built in %.0f s' % (time.time() - t0)); sys.stdout.flush()
if bad: sys.exit('build failed')
for f in ('peer2', 'peer3'):
    open(os.path.join(out, 'lobby', f + '.dll'), 'wb').write(open(os.path.join(out, 'lobby', 'peer1.dll'), 'rb').read())
a = lines.index('pushd out'); groups = {}
pre = []
for l in lines[a + 1:lines.index('popd')]:
    l = re.sub(r'^if exist "[^"]+" ', '', l) if not l.startswith('for') else l
    m = re.match(r'\.\\(\w+)\.exe', l)
    if m: k = m.group(1) if ' part ' not in l else l[2:].replace('.exe', '').replace(' ', '_'); groups.setdefault('wictest' if k == 'settingstest' else k, []).append(l)
    elif l.startswith(('for ', '>', 'rmdir', 'del ')): groups.setdefault('wictest', []).append(l.replace('%%', '%'))
t0 = time.time()
def group(kv):
    r = []
    for c in kv[1]:
        r.append(run(c.replace('%WIC%', WIC), out, kv[0]))
    return kv[0], r
with concurrent.futures.ThreadPoolExecutor(12) as ex:
    for k, r in ex.map(group, sorted(groups.items(), key=lambda kv: not kv[0].startswith(('sharetest', 'lobbytest', 'editortest', 'nettest')))):
        for cmd, c, o, dt in r:
            if cmd.startswith('.'):
                f = [l for l in o.splitlines() if re.search(r'\bFAIL\b|FAILED|TIMEOUT|exception', l) and not re.search(r'\b0 (failed|FAILED)|FAIL(ED)?:? 0', l)]
                last = [l for l in o.splitlines() if l.strip()][-1:] or ['(no output)']
                print('%-4s %5.1fs %-46s %s' % ('ok' if c == 0 else 'rc%d' % c, dt, cmd[2:48], last[0].strip()[:90]))
                if c: bad += 1; print('\n'.join('       ' + x.strip()[:170] for x in f[:12]))
print('tests ran in %.0f s, %d with errors' % (time.time() - t0, bad))
sys.exit(bad != 0)
