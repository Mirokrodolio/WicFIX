"""Two players in the real mission scripts, offline (local only: needs the unpacked scripts of the game).
python -I tests/mission2.py <folder with python/ maps/ cutscenes/>   after tests/coop_only.cmd (it writes out/coop/fix_*.py)
Every mission runs twice, without and with the additions of cocount.c: without them it must fail, or they are not needed."""
import concurrent.futures, os, shutil, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__)); out = os.path.join(here, 'out', 'coop')
src = sys.argv[1]; WIC = r'E:\GOG\World in Conflict - Complete Edition\wic.exe'
def run(a):
    name, fix = a
    d = os.path.join(out, 'm2_%s_%d' % (name, fix)); py = os.path.join(d, 'py')
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(os.path.join(src, 'python'), py, ignore=shutil.ignore_patterns('_debugger', '*.dis', '*.pdc'))
    for p in (os.path.join(src, 'maps', name, 'python'), os.path.join(src, 'cutscenes', 'maps', name, 'python')):
        for f in os.listdir(p) if os.path.isdir(p) else ():
            if f.endswith('.pyo') and f != 'client.pyo' and not os.path.exists(os.path.join(py, f)): shutil.copy(os.path.join(p, f), py)
    s = open(os.path.join(out, 'fix_%s.py' % name)).read() if fix else ''
    f = os.path.join(d, 'fixsrc.py'); open(f, 'w', newline='\n').write('MAP = %r\nSRC = %r\n' % (name, s))
    try:
        r = subprocess.run([os.path.join(here, 'out', 'pytest.exe'), 'script', WIC, py, os.path.join(here, 'wicsim.py'), f, os.path.join(here, 'mission2_rt.py')],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=100)
        return name, fix, r.stdout.decode('latin-1')
    except subprocess.TimeoutExpired as e:
        return name, fix, (e.stdout or b'').decode('latin-1') + '\nFAIL timeout'
bad = 0
with concurrent.futures.ThreadPoolExecutor(6) as ex:
    for name, fix, o in ex.map(run, [(m, f) for m in ('usfarmland5', 'newyork1', 'seattle3') for f in (0, 1)]):
        l = [x.strip() for x in o.splitlines()]; ok = [x for x in l if x.startswith('ok ')]; f = [x for x in l if 'FAIL' in x and 'no FAIL' not in x or 'Traceback' in x]
        good = bool(f) != bool(fix) and any('wner' in x for x in ok); bad += not good
        print('%s %s %s: %d ok, %d not' % ('ok  ' if good else 'BAD ', name, 'with the additions' if fix else 'without', len(ok), len(f)))
        if not fix or not good: print('\n'.join('       ' + x[:190] for x in (f if good else l[-40:])))
sys.exit(bad != 0)
