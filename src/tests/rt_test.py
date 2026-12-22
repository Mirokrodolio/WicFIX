from wicsim import sim
import sys
import math
report = []
from rt_case import CASE


def check(ok, text):
    if ok:
        report.append('ok   ' + text)
    else:
        report.append('FAIL ' + text)


# ---- a little more world than wicsim.py has ----
HILL = 0.0


def height(x, z, a=0, b=0):
    return 40.0 + HILL * math.sin(x / 90.0) * 10.0


sim.boot()
import base
base.GetY = height
import wicg
server = type(sys)('server')
sys.modules['server'] = server
exec 'from serverimports import *' in server.__dict__
server.OnInit()
import serverimports as si
sim.players[1].team = 1
types = {}
power = {'player': 1.0, 'enemy': 0.0}
MATE = None


def units(team):
    return [u for u in sim.units.values() if u.team == team]


hitAt = {}


def hit(uid, killer):
    u = sim.units[uid]
    if u.rank == 4 and u.team == W.S.foe:
        if hitAt.get(uid) == sim.now:
            return
        hitAt[uid] = sim.now
        if u.health > 500:
            u.health -= 500
            return
        sim.kill(uid, killer)
    else:
        sim.kill(uid, killer)


def fight():
    import random
    foes = units(W.S.foe)
    mine = [u for u in sim.units.values() if u.owner == 1 or sim.mates.has_key(u.owner)]
    for side, other, p in ((mine, foes, power['player']), (foes, mine, power['enemy'])):
        for u in side:
            if not sim.units.has_key(u.id) or random.random() > p:
                continue
            for o in other:
                if sim.units.has_key(o.id) and (o.pos[0] - u.pos[0]) ** 2 + (o.pos[2] - u.pos[2]) ** 2 < 110.0 ** 2:
                    sim.event('OnUnitUnderAttack', o.id, u.id)
                    hit(o.id, u.id)
                    break


def ask():
    global ack, head
    if MATE is None:
        a, b = W.poll(stamp, ack).split('|')
    else:
        a, b = W.poll(stamp, ack, MATE).split('|')
    head = [int(x) for x in a.split()]
    for m in b.split(';'):
        if m:
            m = [int(x) for x in m.split(':')]
            if m[0] > ack:
                ack = m[0]
                msgs.append((round(sim.now - t0, 1), m[1], m[2], m[3]))


def run(secs, every=1.0, stop=1):
    global peak, peakAll
    end = sim.now + secs
    while sim.now < end:
        sim.run(every)
        fight()
        ask()
        peak = max(peak, len(units(W.S.foe)))
        peakAll = max(peakAll, len(sim.units))
        if stop and head[1] >= 2 and head[11]:
            return


def boot():
    global W, stamp, ack, t0, msgs, peak, peakAll
    name = 'boot_' + BOOT
    if sys.modules.has_key(name):
        del sys.modules[name]
    __import__(name)
    W = sys.modules['wf_rt']
    ack = 0
    stamp = W.S.stamp
    msgs = []
    peak = peakAll = 0
    t0 = sim.now


BOOT = CASE.split('-')[0]
if CASE in ('two', 'twolate', 'twoleft', 'twostory'):
    sim.players[8].team = 1
if CASE.startswith('surv_ussr'):
    sim.players[1].team = 3
if CASE.startswith('surv_endless'):
    sim.difficulty = 2
    sim.players[1].team = 2
boot()
check(W.S.phase == 0 and W.poll(0, 0).split()[1] == '0', 'boot text runs, waits for the start')
server.OnGameStarted()
S = W.S
check(S.phase == 1 and not W.errors, 'started: side %d against %d, %s' % (S.me, S.foe, W.errors))
mine = [u for u in sim.units.values() if u.owner == 1]
check(len(mine) == len(S.mine) or len(mine) > 0, '%d own units at the start' % len(mine))
if not CASE.startswith('at'):
    check(sim.players[1].maxap == S.apStart and sim.players[1].ap == S.apStart, 'points %d' % sim.players[1].ap)
if CASE in ('two', 'twostory'):
    MATE = 8
    sim.mates[8] = 1
BEGIN = dict([(r.gid, W.flat(r.g.GetPosition())) for r in S.recs])
check(sim.count('wicg.SetDropzone') == 1 and sim.count('wicg.SetCamera') == 1 and sim.count('wicg.FadeIn') == 1, 'drop zone, camera, fade')
run(5.0)
if CASE != 'atend':                     # over after a second
    check(sim.count('wicg.SetDropzone') == 2, 'drop zone set again after 3 s')


def show():
    for m in msgs[:40]:
        report.append('     %7.1f s  message %d (%d, %d)' % m)
    report.append('     head %s, most enemies %d, most units %d, errors %d' % (head, peak, peakAll, len(W.errors)))
    for e in W.errors[:10]:
        report.append('     ' + e)


if CASE in ('surv_easy', 'surv_hold', 'surv_ussr', 'surv_air', 'surv_art'):
    power['player'] = 0.5
    run(4000)
    done = [m for m in msgs if m[1] == 3]
    check(head[1] == 2 and head[11] == 1 and head[7] == S.waves, 'all %d waves beaten after %d s' % (S.waves, sim.now - t0))
    check(sim.over == S.me, 'EndGame for our side (%s)' % sim.over)
    check(len(done) == S.waves - 1 and sim.players[1].maxap > S.apStart, 'bonus points: %d of %d at the end' % (sim.players[1].ap, sim.players[1].maxap))
    check(not W.errors, 'no errors')
    show()
elif CASE == 'surv_endless':
    power['player'] = 0.15
    run(1500)
    check(peak <= W.MAX_ENEMIES + 6 and peakAll < 512, 'never more than %d enemies, %d units' % (peak, peakAll))
    power['player'] = 1.0
    run(5000)
    check(head[1] == 1 and S.wave >= 10, 'endless: wave %d after %d s' % (S.wave, sim.now - t0))
    check(sim.players[1].maxap <= 9900, 'points stay below 5 digits: %d' % sim.players[1].maxap)
    check(not W.errors, 'no errors')
    show()
elif CASE == 'surv_easy-stuck':
    sim.MoveUnit = lambda *a: 1
    wicg.MoveUnit = lambda *a: 1
    power['player'] = 0.0
    run(9000)
    check(head[1] == 2, 'waves end although nobody fights: phase %d after %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors')
    show()
elif CASE == 'surv_easy-dead':
    sim.players[1].ap = 0
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.kill(u.id)
    S.inc = 0
    S.incAcc = 0.0
    sim.players[1].ap = 0
    run(58)
    check(head[1] == 1 and head[8] >= 0, 'no units: warning, %d s left' % head[8])
    sim.players[1].ap = 800
    run(1.5)
    sim.players[1].ap = 100
    run(3)
    check(head[1] == 1 and S.noUnits < 5, 'units ordered in the last moment: the clock starts again (%.1f s)' % S.noUnits)
    run(110)
    check(head[1] == 3 and [m for m in msgs if m[1] == 4], 'lost without units after %d s' % (sim.now - t0))
    run(12, 1.0, 0)
    check(sim.over == 'failed', 'MissionFailed (%s)' % sim.over)
    show()
elif CASE == 'surv_hold-lost':
    power['player'] = 0.0
    z = S.pts[S.hold]
    for u in [u for u in sim.units.values() if u.owner == 1]:
        u.pos = (z[1] + 400.0, 40.0, z[3])
    run(900)
    check(head[1] == 3 and [m for m in msgs if m[1] == 5], 'zone lost after %d s' % (sim.now - t0))
    show()
elif CASE == 'surv_easy-restart':
    old = stamp
    run(80)
    n = len(sim.units)
    si.ExecuteClearSystem()
    for u in sim.units.values():
        sim.kill(u.id)
    server.OnUpdate = si.wf_update
    boot()
    server.OnGameStarted()
    run(60)
    check(stamp != old and W.S.wave == 1 and head[1] == 1 and not W.errors, 'second boot starts from the beginning (%d units before, wave %d)' % (n, W.S.wave))
    show()
elif CASE == 'surv_easy-errors':
    import random
    random.seed(5)
    real = wicg.MoveUnit
    create = wicg.CreateUnit

    def moody(*a):
        if random.random() < 0.03:
            raise RuntimeError('native says no')
        return real(*a)

    def stingy(*a):
        if random.random() < 0.1:
            return -1
        return create(*a)
    wicg.MoveUnit = moody
    wicg.CreateUnit = stingy

    def broken():
        raise ValueError('timer')
    si.Repeat(1.0, si.Action(broken))
    power['player'] = 0.5
    S.seed = 5
    S.nextWave = None
    run(4000)
    check(head[1] == 2 and len(W.errors) > 1, 'won in spite of %d errors' % len(W.errors))
    show()
elif CASE == 'surv_easy-plans':
    old = (W.S.strength, W.S.growth, W.S.diff, W.S.kinds)
    n = empty = 0
    most = 0
    for W.S.kinds in range(1, 32):
        for W.S.strength in (1, 3, 5):
            for W.S.growth in (0, 50, 100):
                for W.S.diff in (0, 1, 2):
                    for w in (1, 2, 4, 5, 6, 7, 8, 10, 13, 20, 40, 90):
                        res = W.plan(w)[0]
                        n += 1
                        if not res:
                            empty += 1
                        most = max(most, len(res))
    W.S.strength, W.S.growth, W.S.diff, W.S.kinds = old
    check(not empty, '%d waves planned, none empty (%d), at most %d groups' % (n, empty, most))
# ---- 2.3: preview, elite units, seed ----
elif CASE == 'boss':
    power['player'] = 0.5
    seen = {}
    real = sim.CreateUnit

    def note(utype, pos, heading, owner, team, squad=0, key=0):
        if team == S.foe:
            seen.setdefault(S.wave, []).append((utype, pos.myX, pos.myZ))
        return real(utype, pos, heading, owner, team, squad, key)
    wicg.CreateUnit = note
    kindOf = {}
    for k in W.ROLES.keys():
        if W.ROLES[k][3]:
            kindOf[base.StringToInt(W.ROLES[k][3][S.foe - 1])] = W.ROLES[k][0]
    told = {}
    marks = {}
    lost = {}
    low = 100
    before = after = None
    fired = 0
    for m in msgs:
        if m[1] == 8:
            told[m[2]] = m[3]
            marks[m[2]] = [v for v in sim.markers.values() if v[0] == 'WF_SURV']
    while head[1] == 1 and sim.now - t0 < 4000:
        n = len(msgs)
        lastWave = S.wave
        run(1, 1.0)
        for m in msgs[n:]:
            if m[1] == 8:
                told[m[2]] = m[3]
                marks[m[2]] = [v for v in sim.markers.values() if v[0] == 'WF_SURV']
            if m[1] == 10:
                lost[m[2]] = m[3]
            if m[1] == 11:
                after = (sim.players[1].ap, sim.players[1].ta, m[2], m[3], min([u.health for u in sim.units.values() if u.owner == 1]))
        if S.wave == 5 and S.wstate == 1:
            before = (sim.players[1].ap, sim.players[1].ta)
            fired = max(fired, len([v for v in sim.markers.values() if v[0].startswith('WF_BOSS')]))
            for u in sim.units.values():
                if u.owner == 1:
                    u.health = 300
            if head[13] >= 0:
                low = min(low, head[13])
    ok = 1
    for w in range(1, S.waves + 1):
        kinds = dirs = 0
        for t, x, z in seen.get(w, []):
            kinds |= kindOf.get(t, W.K_INF)
            near = min([((x - s[0]) ** 2 + (z - s[2]) ** 2, s) for s in S.spawns])
            dirs |= 1 << W.compass(near[1])
        if told.get(w, 0) & 31 != kinds or told.get(w, 0) >> 16 != dirs or len(marks[w]) != len([i for i in range(8) if dirs >> i & 1]):
            ok = 0
            report.append('     wave %d: told %x, came %x from %x, marks %s' % (w, told.get(w, 0), kinds, dirs, marks[w]))
    check(ok and len(told) == S.waves, 'the preview was right for all %d waves: kinds, directions, marks on the map' % len(told))
    check(told[5] & 512 and told[5] & 256 and not told[4] & 512, 'elite units only in wave 5')
    check(len(lost) == 2 and min(lost.values()) == 0 and fired == 2, 'two named units with a mark each, both are gone: %s' % lost)
    check(low < 60, 'their life goes down slowly: %d %%' % low)
    check(after and after[2] == 1000 and after[3] == 20 and after[4] == 1000, 'supply: points %s, all units repaired' % (after,))
    check(after and after[0] - before[0] >= 1000, 'points %s -> %s' % (before, after))
    check([c for c in sim.calls if c[0] == 'wicg.CreateUnitsWithSpawner' and c[1][2] == 1], 'a plane brings units for the player')
    o = [c[1] for c in sim.calls if c[0] in ('wicg.SetObjective', 'wicg.UpdateObjective') and c[1][1].startswith('WF_BOSS')]
    check(o[0][7] == 'new' and [x for x in o if x[-1] == 'completed'] and o[-1][-1] == 'removed', 'goal of the elite units: new, completed, gone')
    check(head[1] == 2 and not W.errors, 'won, no errors %s' % W.errors)
    check(not [v for v in sim.markers.values() if v[0].startswith('WF_BOSS')], 'no mark left over')
    show()
elif CASE == 'compass':
    x, z = S.start[1], S.start[3]
    got = [W.compass((x + d[0], 0.0, z + d[1])) for d in ((0, -9), (-9, -9), (-9, 0), (-9, 9), (0, 9), (9, 9), (9, 0), (9, -9))]
    check(got == range(8), 'north is -z and east is -x, as on the map in the corner: %s' % got)
elif CASE == 'digest':
    def digest(seed, waves):
        S.seed = seed
        return [[(q[0], tuple(q[1]), int(q[2][0]), int(q[2][2]), q[4], q[5]) for q in W.make_wave(w).queue] for w in range(1, waves + 1)]
    a = digest(4711, 30)
    import random
    random.seed(1)
    b = digest(4711, 30)
    c = digest(4712, 30)
    check(a == b, 'same seed, same 30 waves')
    check(a != c and len([1 for i in range(30) if a[i] == c[i]]) < 5, 'another seed, other waves')
    n = 0
    for ch in repr(a).replace(' ', ''):
        n = (n * 131 + ord(ch)) % 1000000007
    check(n == 658243094, 'the waves of version 1 of the challenge code: %d' % n)
    S.duo, S.kinds, S.diff = 1, 31, 2
    n = 0
    for ch in repr(digest(4711, 30)).replace(' ', ''):
        n = (n * 131 + ord(ch)) % 1000000007
    check(n == 706785657, 'the same for two, all kinds, hard: %d' % n)
elif CASE in ('seed1', 'seed2'):
    power['player'] = {'seed1': 1.0, 'seed2': 0.3}[CASE]
    for i in range({'seed1': 1, 'seed2': 77}[CASE]):
        import random
        random.random()
    real = sim.CreateUnit
    seen = {}

    def note2(utype, pos, heading, owner, team, squad=0, key=0):
        if team == S.foe:
            seen.setdefault(S.wave, []).append((utype, int(pos.myX), int(pos.myZ)))
        return real(utype, pos, heading, owner, team, squad, key)
    wicg.CreateUnit = note2
    run(6000)
    check(head[1] == 2 and head[14] == 99, 'game over after %d s, seed %d' % (sim.now - t0, head[14]))
    for w in range(1, S.waves + 1):
        report.append('SEEN %d %s' % (w, seen.get(w)))
# ---- 2.3: two players ----
elif CASE == 'two':
    his = [u for u in sim.units.values() if u.owner == 8]
    a = [u.type for u in sim.units.values() if u.owner == 1]
    b = [u.type for u in his]
    a.sort()
    b.sort()
    check(a == b and len(a) > 4, 'the partner has the same %d units' % len(b))
    near = max([min([math.hypot(u.pos[0] - v.pos[0], u.pos[2] - v.pos[2]) for v in sim.units.values() if v.owner == 1]) for u in his])
    check(near < 70, 'beside the first player: at most %d m away' % near)
    apart = min([math.hypot(u.pos[0] - v.pos[0], u.pos[2] - v.pos[2]) for u in his for v in sim.units.values() if v.owner == 1])
    check(apart > 3, 'nobody stands in somebody else: %.1f m' % apart)
    check(sim.players[8].ta == sim.players[1].ta and sim.players[8].maxta == sim.players[1].maxta, 'same aid points: %s' % sim.players[8].ta)
    total = {}
    for duo in (0, 1):
        S.duo = duo
        n = 0
        for seed in range(40):
            S.seed = seed + 1
            for w in (1, 3, 6, 9, 12):
                q = W.make_wave(w)
                for r in q.queue:
                    if W.ROLES[r[0]][0] == W.K_INF:
                        n += W.ROLES[r[0]][1]
                    else:
                        n += W.ROLES[r[0]][1] * len(r[1])
        total[duo] = n
    S.duo = 1
    S.seed = 7
    S.nextWave = None
    check(1.5 < total[1] / float(total[0]) < 1.7, '%.2f times the enemies for two' % (total[1] / float(total[0])))
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.kill(u.id)
    S.inc = 0
    sim.players[1].ap = sim.players[8].ap = 0
    run(75)
    check(head[1] == 1 and head[8] < 0, 'the first player has no units, but the partner has: goes on')
    for u in [u for u in sim.units.values() if u.owner == 8]:
        sim.kill(u.id)
    sim.players[1].ap = sim.players[8].ap = 0
    run(40)
    check(head[1] == 1 and head[8] >= 0, 'nobody has units any more: warning')
    sim.players[1].ap = sim.players[8].ap = 0
    run(40)
    check(head[1] == 3, 'both without units: lost')
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'twolate':
    check(S.duo and S.mate == 0 and not [u for u in sim.units.values() if u.owner == 8], 'two were planned, the partner is not there yet')
    MATE = 0
    run(5)
    check(not S.duo, 'he does not come: the usual number of enemies')
    n = len([m for m in msgs if m[1] == 8])
    for u in sim.units.values():
        u.pos = (u.pos[0] + 300.0, u.pos[1], u.pos[2])
    run(3)
    MATE = 8
    sim.mates[8] = 1
    run(3)
    his = [u for u in sim.units.values() if u.owner == 8]
    host = [u for u in sim.units.values() if u.owner == 1]
    check(len(his) == len(host), 'now he is there and gets his %d units' % len(his))
    check(min([math.hypot(u.pos[0] - host[0].pos[0], u.pos[2] - host[0].pos[2]) for u in his]) < 60, 'where the others are now')
    check(S.duo and len([m for m in msgs if m[1] == 8]) == n + 1, 'the preview comes again with the bigger wave')
    MATE = 0
    run(3)
    MATE = 8
    run(3)
    check(len([u for u in sim.units.values() if u.owner == 8]) == len(his), 'back after a break: no second set of units')
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'twostory':
    foes = len([r for r in S.recs if r.side != 0 for n in r.names])
    check(foes == 3 + 5, 'enemy groups of 2 and 3 become %d' % foes)
    check(len([u for u in sim.units.values() if u.owner == 8]) == 3, 'his start units')
    z = W.point(3)
    for u in [u for u in sim.units.values() if u.owner == 8]:
        sim.MoveUnit(u.id, si.Position(z[1], 0, z[3]), 0.0, 20.0)
    power['player'] = 0.0
    run(90)
    check(head[1] == 2, 'the partner alone reaches the zone: won')
    check(not W.errors, 'no errors %s' % W.errors)
# ---- 2.3: start in the middle ----
elif CASE == 'at130':
    check(S.t0 == t0 - 130.0 or abs(S.t0 - t0 + 130.0) < 1.0, 'the clock stands at %d s' % (sim.now - S.t0))
    power['player'] = 0.0
    check(len(S.spawned) == 3, 'three groups are there')
    a = [r for r in S.recs if r.gid == 2][0]
    b = [r for r in S.recs if r.gid == 3][0]
    da = W.dist(BEGIN[2], S.start[1:4])
    db = W.dist(BEGIN[3], S.start[1:4])
    check(250 < da < 340, 'the first one has walked 90 s from 618 m on, %d m are left' % da)
    check(330 < db < 456, 'the second one has driven 10 s, %d m are left' % db)
    check(sim.players[1].ap == S.apStart + 1500, 'its points were given: %d' % sim.players[1].ap)
    check(not [m for m in msgs if m[1] == 1] and not sim.count('wicg.DeploySupportWeapon'), 'no messages, no strikes')
    o = [c[1] for c in sim.calls if c[0] == 'wicg.SetObjective']
    check(len(o) == 1 and o[0][1] == 'WF_1_1' and o[0][7] == 'new', 'the goal is shown')
    check(head[5] == 2 and 220 < head[6] < 232, 'countdown: %d s left' % head[6])
    power['player'] = 1.0
    run(400)
    check(head[1] == 2 and 228 < sim.now - t0 < 240, 'won at 6:03 of the mission, %d s after the start' % (sim.now - t0))
    check([m for m in msgs if m[1] == 1] and sim.count('wicg.DeploySupportWeapon') == 1, 'what comes later comes with message and strike')
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'atchain':
    power['player'] = 0.0
    t = dict([(x.id, x) for x in S.trigs])
    check([t[i].fired for i in range(1, 8)] == [1, 1, 3, 1, 1, 0, 0], 'fired before: %s' % [t[i].fired for i in range(1, 8)])
    check([m for m in msgs if m[1] == 1 and m[2] == 8] and t[8].fired == 1, 'the event of this very second happens for real')
    msgs[:] = []
    check(sim.players[1].ap == S.apStart + 300 + 45, 'three times 100 points and the income: %d' % (sim.players[1].ap - S.apStart))
    r = [r for r in S.recs if r.gid == 2][0]
    p = W.flat(r.g.GetPosition())
    z = W.point(3)
    check(r.target[0] == z[1] and 250 < W.dist(p, z[1:4]) < 700, 'the group is on its way to where the later order sent it, %d m are left' % W.dist(p, z[1:4]))
    check(not sim.count('wicg.SetObjective'), 'a goal that was reached is not shown any more')
    run(25)
    check(t[3].fired == 4, 'the repeated event goes on in its rhythm')
    check(not [m for m in msgs if m[1] == 1], 'the message is still to come')
    run(30)
    m = [m for m in msgs if m[1] == 1]
    check(len(m) == 1 and 38 < m[0][0] < 44, 'it comes 100 s after its event: %s' % m)
    check(t[7].fired == 0 and not W.errors, 'no errors %s' % W.errors)
elif CASE == 'atend':
    check(not [r for r in S.recs if r.gid == 3], 'nothing happens behind the end of the mission')
    run(20)
    check(head[1] == 2, 'the start is right before the victory: %d s' % (sim.now - t0))
elif CASE == 'atwave':
    check(S.wave == 6 and head[7] == 6, 'six waves count as beaten')
    n = 0
    for w in range(1, 7):
        n += W.bonus_points(w)
    check(sim.players[1].ap == min(9900, S.apStart + n + 1000), 'their points: %d' % sim.players[1].ap)
    m = [m for m in msgs if m[1] == 8]
    check(len(m) == 1 and m[0][2] == 7, 'the preview tells about wave 7')
    c = [x[1] for x in sim.calls if x[0] == 'wicg.UpdateObjective']
    check(len(c) == 1 and c[0][4] == 6 or 6 in c[0], 'the counter of the goal stands at 6: %s' % (c,))
    check(S.trigs[0].fired == 1 and not [m for m in msgs if m[1] == 1], 'the event of wave 2 is done without a message')
    power['player'] = 1.0
    run(400, 1.0)
    check(S.wave >= 7 and [m for m in msgs if m[1] == 2][0][2] == 7, 'wave 7 is the first one')
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'ex1':
    power['player'] = 1.0
    run(500)
    check(head[1] == 2 and sim.now - t0 < 380 and len([m for m in msgs if m[1] == 1]) == 3, 'bridge held: %d s' % (sim.now - t0))
    check(sim.count('wicg.DeploySupportWeapon') == 1, 'strike %s' % (sim.last('wicg.DeploySupportWeapon')[0],))
    o = [c[1] for c in sim.calls if c[0] == 'wicg.SetObjective']
    check(len(o) == 2 and o[0][1] == 'WF_1_1' and o[1][7] == 'completed', 'objective added and completed')
    check(not W.errors, 'no errors')
    show()
elif CASE == 'ex1-lost':
    power['enemy'] = 1.0
    power['player'] = 0.0
    run(500)
    check(head[1] == 3, 'bridge lost: %d s' % (sim.now - t0))
    check(not W.errors, 'no errors')
    show()
elif CASE == 'ex2':
    power['player'] = 1.0
    run(20)
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(630, 0, 900), 0.0, 12.0)
    run(400)
    check(head[1] == 2, 'convoy destroyed on its way past the start: phase %d, %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors')
    show()
elif CASE == 'ex2-lost':
    power['player'] = 0.0
    run(400)
    check(head[1] == 3, 'a truck got through: phase %d, %d s' % (head[1], sim.now - t0))
    show()
elif CASE == 'ex3':
    power['player'] = 1.0
    run(20)
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(S.pts[2][1], 0, S.pts[2][3]), 0.0, 12.0)
    run(400)
    codes = [m[2] for m in msgs if m[1] == 1]
    check(head[1] == 2 and 4 in codes, 'guns destroyed: phase %d, %d s, texts of blocks %s' % (head[1], sim.now - t0, codes))
    check(sim.count('wicg.CreateUnitsWithSpawner') >= 1, 'paratroopers came by air')
    check(not W.errors, 'no errors')
    show()
elif CASE == 'self':
    power['player'] = 1.0
    run(200)
    check(S.spawned.has_key(3) and head[1] == 2, 'the group called by "all destroyed" comes, then it is won: phase %d after %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'never':
    power['player'] = 1.0
    run(200)
    check(not S.spawned.has_key(3) and head[1] == 2, 'nobody waits for a group that can never come: phase %d after %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'later':
    power['player'] = 1.0
    run(60)
    check(head[1] == 1, 'one group is still to come: not won yet')
    run(200)
    check(S.spawned.has_key(3) and head[1] == 2 and sim.now - t0 > 90, 'won after the last one, %d s' % (sim.now - t0))
elif CASE == 'repeat':
    run(120)
    check(head[1] == 2 and 30 < sim.now - t0 < 50, '25 s after something that comes every 10 s: %d s' % (sim.now - t0))
elif CASE == 'lastwave':
    power['player'] = 1.0
    run(1500)
    check(head[1] == 2 and [m for m in msgs if m[1] == 1], 'the event of the last wave happens before it is over: %s' % [m[1] for m in msgs])
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'order':
    power['enemy'] = 0.0
    run(5)
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.kill(u.id)
    run(8)
    sim.players[1].ap = 1000                # units ordered
    run(25)
    check(head[1] == 1, 'units are on their way: not lost after %d s' % (sim.now - t0))
    run(40)
    check(head[1] == 3, 'none came: lost after %d s' % (sim.now - t0))
elif CASE == 'genhold':
    power['player'] = 1.0
    run(400)
    check(head[1] == 2 and abs(sim.now - t0 - 240) < 8, 'held for 4 minutes: phase %d, %d s' % (head[1], sim.now - t0))
    check(len(S.spawned) >= 3 and sim.players[1].ap > 4000, 'three attacks, supplies came (%d points)' % sim.players[1].ap)
    check(sim.count('wicg.SetObjective') == 2, 'goal shown and done')
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'genhold-lost':
    power['player'] = 0.0
    power['enemy'] = 1.0
    run(400)
    check(head[1] == 3, 'position lost: phase %d, %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'genattack':
    power['player'] = 1.0
    check(len(units(S.foe)) >= 4, '%d defenders from the beginning' % len(units(S.foe)))
    run(60)
    check(head[1] == 1, 'nothing is won by waiting')
    z = W.point([tr for tr in S.trigs if tr.cond == 5][0].ref)
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(z[1], 0, z[3]), 0.0, 12.0)
    run(500)
    check(head[1] == 2, 'taken and held: phase %d, %d s' % (head[1], sim.now - t0))
    check(len([m for m in msgs if m[1] == 1]) >= 2, 'messages %s' % [m for m in msgs if m[1] == 1])
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE.startswith('genconvoy'):
    lost = CASE.endswith('lost')
    power['player'] = 1.0
    run(50)
    trucks = [u for u in sim.units.values() if u.owner != 1 and u.team == S.me]
    check(len(trucks) == 4, '%d trucks' % len(trucks))
    start = [(u.id, u.pos[0], u.pos[2]) for u in trucks]
    arrive = W.point([tr for tr in S.trigs if tr.cond == 9][0].n)
    if not lost:
        for u in [u for u in sim.units.values() if u.owner == 1]:
            sim.MoveUnit(u.id, si.Position(565, 0, 464), 0.0, 20.0)
        run(60)
        check(head[1] == 1, 'under way')
        run(900)
        there = [u for u in trucks if sim.units.has_key(u.id) and W.inside(u.pos, arrive)]
        check(head[1] == 2 and len(there) >= 2, 'arrived: phase %d, %d s, %d trucks there' % (head[1], sim.now - t0, len(there)))
        check(len([m for m in msgs if m[1] == 1]) >= 3, 'start, leaving, halfway')
    else:
        sim.kill(trucks[0].id, 0)
        run(10)
        check(head[1] == 1, 'one truck lost: goes on')
        sim.kill(trucks[1].id, 0)
        run(10)
        check(head[1] == 3, 'half of the trucks lost: phase %d' % head[1])
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'genraid':
    power['player'] = 1.0
    n = len(units(S.foe))
    check(n >= 4, 'guns with guards: %d' % n)
    g = units(S.foe)[0].pos
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(g[0], 0, g[2]), 0.0, 12.0)
    run(400)
    check(head[1] == 2, 'guns destroyed: phase %d, %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'gensurvival':
    power['player'] = 1.0
    run(5)
    z = W.point(S.hold)
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(z[1], 0, z[3]), 0.0, 12.0)
    run(2500)
    check(head[1] == 2 and S.done == 5, '5 waves beaten: phase %d, %d s' % (head[1], sim.now - t0))
    check(not W.errors, 'no errors %s' % W.errors)
elif CASE == 'blocks':
    def of(side, order):
        return [r for r in S.recs if r.side == side and r.order == order and r.gid]

    def texts():
        return len([m for m in msgs if m[1] == 1])
    power['player'] = 0.0
    trap = of(2, 0)[0]
    friends = of(1, 0)[0]
    patrol = of(2, 2)[0]
    trapAt = BEGIN[trap.gid]
    a, b = BEGIN[patrol.gid], patrol.target
    far = 0.0
    seen = []
    run(40)
    check(trap.order == 0 and abs(W.flat(trap.g.GetPosition())[0] - trapAt[0]) + abs(W.flat(trap.g.GetPosition())[2] - trapAt[2]) < 40.0, 'the ambush waits at its place')
    for i in range(110):
        run(3)
        p = W.flat(patrol.g.GetPosition())
        k = ((p[0] - a[0]) * (b[0] - a[0]) + (p[2] - a[2]) * (b[2] - a[2])) / ((b[0] - a[0]) ** 2 + (b[2] - a[2]) ** 2)
        seen.append(k)
    up = [i for i in range(len(seen)) if seen[i] > 0.85]
    check(up and min(seen[up[0]:]) < 0.15, 'the patrol drives to the end and back: %.2f, later %.2f' % (max(seen), min(seen[(up or [0])[0]:])))
    check(friends.order == 3, 'the trap of the friends snaps when the patrol comes: %d' % friends.order)
    check(sim.count('wicg.CreateUnitsWithSpawner') >= 1 and len(S.spawned) >= 1, 'paratroopers came by air')
    check(sim.count('wicg.DeploySupportWeapon') == 1 and 'Napalmstrike' in str(sim.last('wicg.DeploySupportWeapon')[0]), 'the planes attack')
    check(trap.order == 0, 'nobody was in the trap yet')
    n = texts()
    for u in [u for u in sim.units.values() if u.owner == 1]:
        sim.MoveUnit(u.id, si.Position(trapAt[0], 0, trapAt[2]), 0.0, 12.0)
    run(150)
    check(trap.order == 3 and texts() == n + 1, 'the ambush attacks when the player comes: order %d, messages %d, before %d' % (trap.order, texts(), n))
    check(not W.errors, 'no errors %s' % W.errors)
    show()
elif CASE == 'genempty':
    run(120)
    check(head[1] == 1 or head[1] == 3, 'no enemies at all: not won by that, phase %d' % head[1])
    check(not W.errors, 'no errors %s' % W.errors)
