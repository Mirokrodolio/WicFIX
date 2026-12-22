from wicsim import sim
import sys
report = []


def check(ok, text):
    if ok:
        report.append('ok   ' + text)
    else:
        report.append('FAIL ' + text)


sim.boot()
import base
import wicg
server = type(sys)('server')
sys.modules['server'] = server
exec 'from serverimports import *' in server.__dict__
server.OnInit()
import serverimports as si
SLOPE = 0.0
base.GetY = lambda x, z, a=0, b=0: 40.0 + SLOPE * x
from tanks_src import SRC as src
env = {}


def run():
    exec src in env
    return env['_wfcoop_r']


def put(name, x, z, owner, team):
    return wicg.CreateUnit(base.StringToInt(name), si.Position(x, 40.0, z), 0.0, owner, team)


def mates():
    return [u for u in sim.units.values() if u.owner == 8]


check(run() == 0 and not mates(), 'no units of the host: 0, nothing made')
put('USSR_T62', 900, 900, 2, 3)
check(run() == 0, 'only an enemy: 0')
put('US_M60A3', 300, 300, 1, 1)                 # alone
for i in range(5):
    put('US_M60A3', 700 + 12 * i, 650, 1, 1)
r = run()
m = mates()
check(r == 3 and len(m) == 3, 'three tanks, result %s' % r)
check([u for u in m if u.team == 1 and u.type == base.StringToInt('US_M60A3')] == m, 'side and type')
near = [u for u in m if abs(u.pos[0] - 724) < 90 and abs(u.pos[2] - 650) < 90]
check(len(near) == 3, 'at the big group, not at the single one: %s' % [(int(u.pos[0]), int(u.pos[2])) for u in m])


def apart():
    us = sim.units.values()
    for a in us:
        for b in us:
            if a is not b and abs(a.pos[0] - b.pos[0]) < 9 and abs(a.pos[2] - b.pos[2]) < 9:
                return 0
    return 1


check(apart(), 'nobody on top of another')
check(run() == 3 and len(mates()) == 6 and apart(), 'button again: three more, still apart')
cam = []
wicg.SetCamera = lambda pid, a, b: cam.append((pid, a.myX, a.myY, a.myZ, b.myX, b.myY, b.myZ))
again = src.replace(', 0)\n', ', 1)\n')
if again == src:
    again = src
exec again in env
check(env['_wfcoop_r'] == 3 and len(cam) == 1 and cam[0][0] == 8 and cam[0][2] == 100.0 and cam[0][5] == 40.0
      and cam[0][1] == cam[0][4] and abs(cam[0][3] - cam[0][6]) == 90, 'came later: his camera looks at the group %s' % cam)


# what fits the branch (own branch), all three sides
KITS = {
    'infantry': ("'*','*','US_Bradley_APC'", "'*','*','NATO_Warrior_APC'", "'*','*','USSR_Bmp_3'"),
    'support': ("'US_M88A1_Arv','US_M163','US_M125_Mortar'", "'NATO_Chieftain_AAVR_CHAARV','NATO_Gepard_AA','NATO_Mortar_Weasel'",
                "'USSR_VT55','USSR_ZSU_Shilka','USSR_2S9_Anona'"),
    'air': ("'US_AH1_Super_Cobra','US_OH_6A_Cayuse'", "'NATO_Gazelle_341','NATO_PAH_1_Bo105'", "'USSR_Mi28_Havoc','USSR_Ka-25_Hormone'")}
for branch in ('infantry', 'support', 'air'):
    for team in (1, 2, 3):
        kit = KITS[branch][team - 1]
        code = src.replace("['US_M60A3']", '[' + kit + ']').replace('_wfcoop(8, 1, ', '_wfcoop(8, %d, ' % team)
        old = mates()
        exec code in env
        new = [u for u in mates() if u not in old]
        want = eval('[' + kit + ']')
        names = [base.StringToInt(want[i % len(want)]) for i in range(3)]
        single = [u for u in new if u.type in names]
        men = [u for u in new if u.type not in names]
        ok = env['_wfcoop_r'] == 3 and not [u for u in new if u.team != team]
        if branch == 'infantry':
            squads = {}
            for u in men:
                squads.setdefault(u.squad, []).append(u)
            ok = ok and len(single) == 1 and len(men) == 12 and len(squads) == 2 and 0 not in squads
            for s in squads.values():
                ok = ok and len(s) == 6 and len(dict([(u.type, 1) for u in s])) == 5
                ok = ok and max([abs(u.pos[0] - s[0].pos[0]) + abs(u.pos[2] - s[0].pos[2]) for u in s]) < 8
        else:
            ok = ok and not men and [u.type for u in single] == names
        check(ok, '%s, side %d: %d made, %d units' % (branch, team, env['_wfcoop_r'], len(new)))
count = len(mates())
SLOPE = 5.0
check(run() in (-1, 1, 2, 3) and len(mates()) <= count + 3, 'steep hill: no error')
for l in report:
    print l
print '%d ok, %d failed' % (len([l for l in report if l[:2] == 'ok']), len([l for l in report if l[:2] != 'ok']))
