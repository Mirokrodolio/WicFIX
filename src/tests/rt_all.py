"""Plays missions with the real runtime (py/wf_rt.py) on the game's Python with the simulator, all cases side by side.
python -I tests/rt_all.py <folder with the unpacked toolkit python/> [case ...]
Needs out/b20_M/missiontest.exe (tests/all_parallel.py builds and runs it); gen*, blocks also out/b20_E/editorreal.exe.
The small missions below are the ones that once went wrong."""
import concurrent.futures, os, re, subprocess, sys
W = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); M = os.path.join(W, 'out', 'b20_M')
WIC = r'E:\GOG\World in Conflict - Complete Edition\wic.exe'
py = sys.argv[1]
START, DEAD, BELOW, PIN, EIN, HOLDS, PDEAD, WAVE, TRIG, GIN = range(10)
SPAWN, ORDER, MSG, OADD, ODONE, OFAIL, PTS, TA, STRIKE, TIMER, CAM, WIN, LOSE = range(13)
T62 = "('USSR_T62', 2)"
def mission(groups, trig, **kw):
    d = dict(mode=0, team=1, west=1, diff=1, ap=4000, inc=0, ta=30, allTa=0, gt=1, waves=10, strength=2, growth=15, pause=60, kinds=31, hold=0)
    d.update(kw)
    s = ', '.join('%r: %r' % x for x in d.items()) + ",\n'area': (0.0, 0.0, 1536.0, 1536.0),\n'pts': [(1, 0, 660.0, 0.0, 462.0, 30.0), (2, 2, 760.0, 0.0, 520.0, 30.0), (3, 3, 1300.0, 0.0, 1300.0, 40.0)],\n'spawns': [],\n'groups': ["
    return s + ''.join("(%d, %d, %d, 0, 0, 0, 0, %d, [%s]),\n" % g for g in groups) + "],\n'trig': [" + ''.join('%r,\n' % (t,) for t in trig) + '],\n})\n'
ME = (1, 0, 1, 1, "('US_Tank_Abrahms', 3)")
CASES = {
    'self': mission([ME, (2, 2, 2, 1, T62), (3, 2, 2, 0, T62)], [(1, DEAD, -1, 0, 0, [(SPAWN, 3, 0, 0)]), (2, DEAD, -1, 0, 0, [(WIN, 0, 0, 0)])]),
    'never': mission([ME, (2, 2, 2, 1, T62), (3, 2, 2, 0, T62)], [(1, EIN, 3, 0, 0, [(SPAWN, 3, 0, 0)]), (2, DEAD, -1, 0, 0, [(WIN, 0, 0, 0)])]),
    'later': mission([ME, (2, 2, 2, 1, T62), (3, 2, 2, 0, T62)], [(1, START, 0, 90, 0, [(SPAWN, 3, 0, 0)]), (2, DEAD, -1, 0, 0, [(WIN, 0, 0, 0)])]),
    # 25 s after something that happens every 10 s
    'repeat': mission([ME], [(1, START, 0, 10, 1, [(MSG, 0, 0, 0)]), (2, TRIG, 1, 25, 0, [(WIN, 0, 0, 0)])]),
    # the message of the last wave
    'lastwave': mission([ME], [(1, WAVE, 0, 2, 0, [(MSG, 0, 0, 0)])], mode=1, waves=2, strength=1, growth=0, pause=5),
    # no units left, but new ones are ordered
    'order': mission([ME, (2, 2, 3, 1, T62)], [(1, PDEAD, 0, 15, 0, [(LOSE, 0, 0, 0)])]),
}
SURV = "'extras': 3, 'seed': 99, 'waves': 6, 'pause': 25.0, "
OTHER = {
    'boss': ('surv_easy', SURV), 'compass': ('surv_easy', ''), 'digest': ('surv_easy', "'extras': 3, 'strength': 3, 'growth': 20, "),
    'seed1': ('surv_easy', SURV + "'waves': 10, "), 'seed2': ('surv_easy', SURV + "'waves': 10, "),
    'two': ('surv_easy', SURV + "'duo': 1, "), 'twolate': ('surv_easy', SURV + "'duo': 1, "),
    'at130': ('ex1', "'at': 130, "),
    'atwave': ('surv_easy', "'extras': 3, 'seed': 5, 'waves': 10, 'at': 7000, 'trig': [(1, 7, 0, 2, 0, [(2, 0, 0, 0)])], "),
}
CASES['twostory'] = mission([ME, (2, 2, 2, 1, T62), (3, 2, 2, 1, "('USSR_T62', 3)")], [(1, PIN, 3, 0, 0, [(WIN, 0, 0, 0)])], duo=1)
CASES['atchain'] = mission([ME, (2, 2, 2, 0, T62)], [
    (1, START, 0, 10, 0, [(SPAWN, 2, 0, 0)]), (2, TRIG, 1, 20, 0, [(ORDER, 2, 3, 1)]), (3, START, 0, 25, 1, [(PTS, 0, 0, 100)]),
    (4, TRIG, 2, 15, 0, [(OADD, 3, 0, 0)]), (5, TRIG, 4, 30, 0, [(ODONE, 4, 0, 0)]), (6, TRIG, 2, 100, 0, [(MSG, 0, 0, 0)]),
    (7, PIN, 3, 0, 0, [(MSG, 0, 0, 0)]), (8, START, 0, 90, 0, [(MSG, 0, 0, 0)])], at=90, inc=30)
CASES['atend'] = mission([ME, (2, 2, 2, 1, T62), (3, 2, 2, 0, T62)], [(1, START, 0, 50, 0, [(WIN, 0, 0, 0)]), (2, START, 0, 60, 0, [(SPAWN, 3, 0, 0)])], at=70)
ALL = ['surv_easy', 'surv_hold', 'surv_endless', 'surv_ussr', 'surv_air', 'surv_art', 'surv_easy-stuck', 'surv_easy-dead', 'surv_hold-lost', 'surv_easy-restart',
       'surv_easy-errors', 'surv_easy-plans', 'ex1', 'ex1-lost', 'ex2', 'ex2-lost', 'ex3', 'genhold', 'genhold-lost', 'genattack', 'genconvoy', 'genconvoy-lost',
       'genraid', 'gensurvival', 'genempty', 'blocks'] + sorted(CASES) + sorted(OTHER)
def run(case):
    b = case.split('-')[0]; d = os.path.join(M, 'rt', case); os.makedirs(d, exist_ok=True); boot = os.path.join(M, 'boot_%s.py' % b)
    if b in CASES:
        src = open(os.path.join(M, 'boot_ex1.py'), encoding='utf-8').read(); src = src[:src.index("').boot({") + len("').boot({")] + '\n' + CASES[b]
        boot = os.path.join(d, 'boot_%s.py' % b); open(boot, 'w', encoding='utf-8', newline='\n').write(src)
    if b in OTHER:
        src = open(os.path.join(M, 'boot_%s.py' % OTHER[b][0]), encoding='utf-8').read(); k = src.rindex('})')
        boot = os.path.join(d, 'boot_%s.py' % b); open(boot, 'w', encoding='utf-8', newline='\n').write(src[:k] + OTHER[b][1] + src[k:])
    open(os.path.join(d, 'rt_case.py'), 'w', newline='\n').write("CASE = '%s'\n" % case)
    try:
        r = subprocess.run([os.path.join(W, 'out', 'b20_P', 'pytest.exe'), 'script', WIC, py, os.path.join(W, 'tests', 'wicsim.py'), os.path.join(d, 'rt_case.py'), boot,
                            os.path.join(W, 'tests', 'rt_test.py')], cwd=W, capture_output=True, timeout=100)
        o = (r.stdout + r.stderr).decode('utf-8', 'replace')
    except subprocess.TimeoutExpired:
        o = 'FAIL timeout'
    return case, o
bad = 0; seen = {}
with concurrent.futures.ThreadPoolExecutor(12) as ex:
    for case, o in ex.map(run, sys.argv[2:] or ALL):
        ok = len(re.findall(r'^\s*ok  ', o, re.M)); f = [l for l in o.splitlines() if re.search(r'^\s*FAIL|Traceback|failed: ', l)]
        print('%-18s %3d ok, %d failed' % (case, ok, len(f))); bad += bool(f) or not ok
        for l in f[:6]: print('      ' + l.strip()[:200])
        seen[case] = [l for l in o.splitlines() if 'SEEN' in l]
        if not ok: print('      ' + o[-600:])
if 'seed1' in seen and 'seed2' in seen:
    same = seen['seed1'] == seen['seed2'] and len(seen['seed1']) == 10
    print('%-4s two different games with the same seed get the same 10 waves at the same places' % ('ok' if same else 'FAIL')); bad += not same
print('%d cases with errors' % bad); sys.exit(bad != 0)
