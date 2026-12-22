# Runs the missions of mission.c. Python 2.4, ASCII only.
import sys
import math
import random
import base
import wicg
import unit
import serverimports as si

PLAYER, ALLY, ENEMY = 0, 1, 2                                                        # WS_*
P_START, P_DROPZONE, P_SPAWN, P_ZONE, P_WAY = 0, 1, 2, 3, 4                          # WP_*
O_HOLD, O_ATTACK, O_PATROL, O_HUNT, O_FOLLOW = 0, 1, 2, 3, 4                         # WO_*
(C_START, C_GROUP_DEAD, C_GROUP_BELOW, C_PLAYER_IN, C_ENEMY_IN, C_PLAYER_HOLDS, C_PLAYER_DEAD, C_WAVE_DONE,
 C_TRIGGER, C_GROUP_IN) = range(10)                                                  # WC_*
(T_SPAWN, T_ORDER, T_MESSAGE, T_OBJ_ADD, T_OBJ_DONE, T_OBJ_FAIL, T_POINTS, T_TA_POINTS, T_STRIKE, T_TIMER, T_CAMERA, T_WIN,
 T_LOSE) = range(13)                                                                 # WT_*
K_INF, K_VEH, K_TANK, K_AIR, K_ART = 1, 2, 4, 8, 16                                  # WK_*

# message codes for mission.c (WFM_*)
M_TEXT, M_WAVE, M_WAVE_DONE, M_NO_UNITS, M_ZONE_LOST, M_ZONE_BACK, M_LAST_WAVE = 1, 2, 3, 4, 5, 6, 7
M_NEXT, M_BOSS, M_BOSS_DEAD, M_SUPPLY = 8, 9, 10, 11
BIG, ELITE = 256, 512

X_PREVIEW, X_BOSS = 1, 2                # WX_*: extras of the survival mode

MAX_ENEMIES = 120
MAX_SLOTS = 440
MAX_STRIKES = 12
MAX_WAVE = 240
MAX_AP = 9900
ZONE_LOST = 30.0
NO_UNITS = 60.0
ON_THE_WAY = 40.0
DUO = 1.6               # enemies for two players
NAMES = 10

ROLES = {
    'inf': (K_INF, 650, 6, None),
    'at': (K_INF, 800, 6, None),
    'jeep': (K_VEH, 550, 3, ('US_HUMWEE', 'NATO_LandRover', 'USSR_UAZ469')),
    'amph': (K_VEH, 650, 3, ('US_AAVP7A1', 'NATO_Recon_Luchs', 'USSR_Btr80')),
    'apc': (K_VEH, 750, 3, ('US_Bradley_APC', 'NATO_Warrior_APC', 'USSR_Bmp_3')),
    'maa': (K_VEH, 650, 2, ('US_M163', 'NATO_Gepard_AA', 'USSR_ZSU_Shilka')),
    'haa': (K_VEH, 900, 2, ('US_M730A2_AA', 'NATO_Marder_Roland', 'USSR_SA13_Gopher')),
    'ltank': (K_TANK, 600, 4, ('US_Sheridan', 'NATO_AMX30', 'USSR_Bmp_R')),
    'mtank': (K_TANK, 800, 3, ('US_M60A3', 'NATO_Chieftain_MkV', 'USSR_T62')),
    'htank': (K_TANK, 1200, 3, ('US_Tank_Abrahms', 'NATO_Tank_Leopard2', 'USSR_T80U')),
    'scout': (K_AIR, 600, 2, ('US_OH_6A_Cayuse', 'NATO_PAH_1_Bo105', 'USSR_Ka-25_Hormone')),
    'mheli': (K_AIR, 900, 2, ('US_AH1_Super_Cobra', 'NATO_Gazelle_341', 'USSR_Mi28_Havoc')),
    'hheli': (K_AIR, 1200, 2, ('US_AH_Apache', 'NATO_Mangusta', 'USSR_AH_MI24')),
    'mart': (K_ART, 1000, 2, ('US_M125_Mortar', 'NATO_Mortar_Weasel', 'USSR_2S9_Anona')),
    'hart': (K_ART, 1900, 1, ('US_M270', 'NATO_LARS_SF_2', 'USSR_2S7_Pion')),
}
# from wave n on: how often each role is drawn
STAGES = [
    (1, {'inf': 5, 'jeep': 3, 'amph': 2}),
    (3, {'inf': 4, 'at': 1, 'jeep': 2, 'amph': 2, 'apc': 2, 'ltank': 3, 'scout': 1, 'maa': 1}),
    (5, {'inf': 3, 'at': 1, 'apc': 3, 'amph': 1, 'ltank': 2, 'mtank': 3, 'maa': 1, 'scout': 1, 'mheli': 1, 'mart': 1}),
    (8, {'inf': 2, 'at': 2, 'apc': 3, 'mtank': 3, 'htank': 2, 'maa': 1, 'haa': 1, 'mheli': 2, 'mart': 1}),
    (12, {'inf': 2, 'at': 2, 'apc': 2, 'mtank': 2, 'htank': 4, 'haa': 1, 'mheli': 1, 'hheli': 2, 'mart': 1, 'hart': 1}),
]
CHEAPEST = {K_INF: 'inf', K_VEH: 'jeep', K_TANK: 'ltank', K_AIR: 'scout', K_ART: 'mart'}
MEN = {
    1: ('F1_Marine', 'US_AntiTank', 'US_AA_Infantry', 'US_Machine_Gunner', 'US_Medic'),
    2: ('NATO_Marine', 'NATO_AntiTank', 'NATO_AA_Infantry', 'NATO_Machine_Gunner', 'NATO_Medic'),
    3: ('USSR_Marine', 'USSR_AntiTank', 'USSR_AA_Infantry', 'USSR_Machine_Gunner', 'USSR_Medic'),
}
SQUAD_INF = (0, 0, 2, 3, 1, 4)
SQUAD_AT = (1, 0, 1, 0, 4, 1)
NATION = {1: 'US', 2: 'NATO', 3: 'USSR'}
BASIC_UNITS = {
    1: ('US_Squad_Infantry', 'US_Squad_Mechanized', 'US_Engineer', 'US_HUMWEE', 'US_AAVP7A1', 'US_Bradley_APC', 'US_Sheridan',
        'US_M60A3', 'US_Tank_Abrahms', 'US_M163', 'US_M730A2_AA', 'US_M125_Mortar', 'US_M88A1_Arv', 'US_AH1_Super_Cobra'),
    2: ('NATO_Squad_Infantry', 'NATO_Squad_Mechanized', 'NATO_Engineer', 'NATO_LandRover', 'NATO_Recon_Luchs', 'NATO_Warrior_APC',
        'NATO_AMX30', 'NATO_Chieftain_MkV', 'NATO_Tank_Leopard2', 'NATO_Gepard_AA', 'NATO_Marder_Roland', 'NATO_Mortar_Weasel',
        'NATO_Chieftain_AAVR_CHAARV', 'NATO_Gazelle_341'),
    3: ('USSR_Squad_Infantry', 'USSR_Squad_Mechanized', 'USSR_Engineer', 'USSR_REBALANCED_UAZ469', 'USSR_REBALANCED_Btr80',
        'USSR_REBALANCED_Bmp_3', 'USSR_REBALANCED_Bmp_R', 'USSR_REBALANCED_T62', 'USSR_REBALANCED_T80U',
        'USSR_REBALANCED_ZSU_Shilka', 'USSR_REBALANCED_SA13_Gopher', 'USSR_REBALANCED_2S9_Anona', 'USSR_REBALANCED_VT55',
        'USSR_REBALANCED_Mi28_Havoc'),
}
BASIC_TA = ('LightArtilleryBarrage_', 'HeavyArtilleryBarrage_', 'Tankbuster_', 'Napalmstrike_', 'ClusterBomb_', 'AntiAirstrike_')
STRIKES = ('LightArtilleryBarrage_', 'HeavyArtilleryBarrage_', 'Napalmstrike_')

errors = []
S = None


class State:
    pass


# ---------------------------------------------------------------- errors
def fail(where):
    t, v, tb = sys.exc_info()
    line = 0
    while tb:
        if tb.tb_frame.f_globals is globals():
            line = tb.tb_lineno
        tb = tb.tb_next
    if len(errors) < 60:
        s = ('%s (line %d): %s: %s' % (where, line, getattr(t, '__name__', t), v))[:200]
        if s not in errors:
            errors.append(s)


def safe(func, *args):
    try:
        return func(*args)
    except:
        fail(getattr(func, '__name__', '?'))
    return None


def error_text(i):
    if 0 <= i < len(errors):
        return errors[i]
    return ''


def repair():
    tb = sys.exc_info()[2]
    timer = None
    grp = None
    while tb:
        loc = tb.tb_frame.f_locals
        if loc.has_key('currGroup'):
            grp = loc['currGroup']
        if tb.tb_frame.f_code.co_name == 'PostEvent' and loc.has_key('timer'):
            timer = loc['timer']
        tb = tb.tb_next
    del tb
    r = si.theReactions
    r._Reactions__EventData[:] = []
    if grp is not None:
        for kind in (si.CMD_ATTACK, si.CMD_PRIMARY, si.CMD_BASE):
            grp.ClearCommands(kind)
        si.theGroups._Groups__CurrentUpdateIndex += 1
    elif timer is not None:
        r.RemoveReaction(timer)
        if timer.myRepeating:
            timer.myTime = base.GetCurrentTime() + max(1.0, timer.myRepeatTime)
            r.AddTimer(timer)


def on_update():
    try:
        si.wf_update()
    except:
        fail('toolkit')
        safe(repair)
    try:
        tick()
    except:
        fail('tick')
    return 1


# ---------------------------------------------------------------- little helpers
def now():
    return base.GetCurrentTime()


def ground(x, z):
    try:
        return float(base.GetY(x, z))
    except:
        return 0.0


def pos(p):
    return si.Position(p[0], ground(p[0], p[2]), p[2])


def dist(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[2] - b[2]) ** 2)


def flat(p):
    return (float(p.myX), float(p.myY), float(p.myZ))


def say(code, a=0, b=0):
    S.msgid += 1
    S.out.append((S.msgid, code, int(a), int(b)))
    if len(S.out) > 64:
        del S.out[0]


def point(i):
    return S.pts.get(i)


def inside(p, zone):
    return zone is not None and (p[0] - zone[1]) ** 2 + (p[2] - zone[3]) ** 2 <= zone[4] ** 2


def team_of(side):
    if side == ENEMY:
        return S.foe
    return S.me


def men(nation, which):
    r = []
    for i in which:
        r.append(MEN[nation][i])
    return r


def expand(name):
    for n in (1, 2, 3):
        p = NATION[n] + '_'
        if name[:len(p)] == p:
            if name == p + 'Squad_Infantry':
                return men(n, SQUAD_INF)
            if name == p + 'Squad_Mechanized':
                return men(n, SQUAD_AT)
    return None


def is_squad(name):
    return expand(name) is not None


def is_soldier(name):
    if is_squad(name):
        return True
    for n in (1, 2, 3):
        if name in MEN[n] or name in (NATION[n] + '_Engineer', NATION[n] + '_Sniper'):
            return True
    return False


def places(x, z, r, n):
    y0 = ground(x, z)
    r = max(6.0, min(float(r), 26.0 + 2.0 * n))
    res = [(x, y0, z)]
    ring = 1
    while ring * 13.0 <= r and len(res) < n:
        k = 6 * ring
        for i in range(k):
            a = 2.0 * math.pi * i / k + ring * 0.5
            px = x + math.cos(a) * ring * 13.0
            pz = z + math.sin(a) * ring * 13.0
            if S.area[0] + 6 < px < S.area[2] - 6 and S.area[1] + 6 < pz < S.area[3] - 6:
                y = ground(px, pz)
                if abs(y - y0) < 3.0 * ring:
                    res.append((px, y, pz))
        ring += 1
    i = 0
    while len(res) < n:
        res.append(res[i])
        i += 1
    return res[:n]


# ---------------------------------------------------------------- units on the map
def scan():
    mine = []
    foes = []
    friends = []
    total = 0
    get = wicg.GetUnitMember
    unknown = unit.UnknownUnitException
    for i in range(512):
        try:
            owner = get(i, 'owner')
            team = get(i, 'team')
            p = flat(get(i, 'position'))
        except unknown:
            continue
        total += 1
        if team == S.foe:
            foes.append((i, p))
        elif owner == si.PLAYER_HUMAN:
            mine.append((i, p))
        elif team == S.me:
            friends.append((i, p))
    for r in S.recs:
        total += max(0, r.size() - r.g.Size())
        if r.adopt and now() < r.adopt:
            total += max(0, r.total - r.size())
    S.mine = mine
    S.foes = foes
    S.friends = friends
    S.total = total
    if mine:
        S.hadUnits = 1


def is_air(uid):
    try:
        return si.common.IsAir(uid)
    except:
        return 0


def count_in(units, zone, groundOnly=0):
    n = 0
    for u in units:
        if inside(u[1], zone) and not (groundOnly and is_air(u[0])):
            n += 1
    return n


def nearest(units, p):
    best = None
    bd = 1e9
    for u in units:
        d = dist(u[1], p)
        if d < bd:
            bd = d
            best = u
    return best


# ---------------------------------------------------------------- groups
class Rec:
    def __init__(self, gid, side, names, spawn, r):
        self.gid = gid
        self.side = side
        self.names = names
        self.spawn = spawn              # (x, y, z)
        self.r = r
        self.order = O_HOLD
        self.target = None
        self.behave = 0
        self.air = 0
        self.wave = 0
        self.next = 0.0
        self.seen = 0
        self.total = 0
        self.born = now()
        self.last = None
        self.stuck = 0
        self.near = 45.0
        self.adopt = 0.0
        self.todo = 0
        self.art = 0
        self.still = 0
        self.zone = 0
        self.elite = {}
        self.shared = 0
        S.gcount += 1
        self.g = si.CreateGroup('WF_%d' % S.gcount, [], None, owner_of(side), team_of(side))

    def size(self):
        return self.g.Size(True)


def owner_of(side):
    if side == PLAYER:
        return si.PLAYER_HUMAN
    return si.PLAYER_SCRIPT


def type_ids(names):
    return [base.StringToInt(n) for n in names]


def create(r):
    soldiers = []
    others = []
    squads = []
    fresh = 1
    for n in r.names:
        if is_squad(n):
            if r.air and r.side == PLAYER:
                squads.append(n)
            else:
                soldiers.append(expand(n))
        elif is_soldier(n):
            if fresh or len(soldiers[-1]) >= 6:
                soldiers.append([n])
                fresh = 0
            else:
                soldiers[-1].append(n)
        else:
            others.append([n])
            if n in S.artNames:
                r.art = 1
        if is_squad(n):
            fresh = 1
    if r.air:
        packs = []
        for o in others:
            if packs and len(packs[-1]) < 3:
                packs[-1].append(o[0])
            else:
                packs.append([o[0]])
        others = packs
    chunks = soldiers + others
    spots = places(r.spawn[0], r.spawn[2], r.r, max(1, len(chunks) + len(squads)))
    i = 0
    for c in chunks:
        p = si.Position(spots[i][0], spots[i][1], spots[i][2])
        i += 1
        try:
            if r.air:
                r.g.DropUnitsAtPosition(type_ids(c), p)
            else:
                r.g.CreateUnitsAtPosition(type_ids(c), p)
        except:
            fail('create %s' % c[0])
    for n in squads:
        p = si.Position(spots[i][0], spots[i][1], spots[i][2])
        i += 1
        try:
            wicg.CreateUnitsWithSpawner(type_ids([n]), p, si.PLAYER_HUMAN, S.me, 0, 0, si.Position(-1, -1, -1))
            r.adopt = now() + 45.0
        except:
            fail('drop %s' % n)
    r.total = r.g.Size(True) + 6 * len(squads)
    if r.side == PLAYER and S.mate > 0:
        safe(share, r)
    return r.total > 0


def share(r):
    r.shared = 1
    packs = []
    for n in r.names:
        if is_squad(n):
            packs.append(expand(n))
        elif is_soldier(n) and packs and len(packs[-1]) < 6 and packs[-1][0] in (n, MEN[S.me][0]):
            packs[-1].append(n)
        else:
            packs.append([n])
    x, z = r.spawn[0], r.spawn[2]
    u = nearest(S.mine, r.spawn)
    if u and dist(u[1], r.spawn) > 150.0:
        x, z = u[1][0], u[1][2]
    spots = places(x, z, 60.0, 2 * len(packs) + 1)[-len(packs):]
    i = 0
    for c in packs:
        try:
            r.g.CreateUnitsAtPosition(type_ids(c), si.Position(spots[i][0], spots[i][1], spots[i][2]), S.mate, S.me)
        except:
            fail('share %s' % c[0])
        i += 1
    r.total = max(r.total, r.g.Size(True))


def many(n):
    if S.duo:
        return int(n * DUO + 0.5)
    return n


def set_mate(owner):
    if owner < 0:
        return
    if S.duo != (owner > 0) and S.phase == 1:
        S.nextWave = None
    S.duo = owner > 0
    old = S.mate
    S.mate = owner
    if owner <= 0 or owner == old or S.phase != 1:
        return
    safe(mate_aid)
    s = S.start
    safe(camera, (s[1], s[2], s[3]), owner)
    for r in S.recs[:]:
        if r.side == PLAYER and r.gid in S.atStart and not r.shared:
            safe(share, r)


def mate_aid():
    a = si.thePlayers[si.PLAYER_HUMAN]
    b = si.thePlayers[S.mate]
    a.Update(True)
    b.Update(True)
    if float(b.myMaxTacticalAid) < float(a.myMaxTacticalAid):
        b.myMaxTacticalAid = float(a.myMaxTacticalAid)
    if float(b.myTacticalAid) < float(a.myTacticalAid):
        b.myTacticalAid = float(a.myTacticalAid)
    b.Update(True)


def adopt(r):
    known = {}
    for o in S.recs:
        for u in o.g.myUnits:
            known[u.myUnitId] = 1
    for u in S.mine:
        if not known.has_key(u[0]) and dist(u[1], r.spawn) < r.r + 45.0:
            r.g.AddUnitsById([u[0]])


def attack_behaviour(r):
    if r.behave == 1:
        return si.BHA_Aggressive()
    if r.behave == 2:
        return si.BHA_Defensive()
    if r.behave == 3 and r.g.Size(True) >= 2:
        return si.BHA_Flanker()
    return si.BHA_StandFast()


def spawn_group(gid, way=None):
    d = S.groups.get(gid)
    if d is None:
        return
    side, spawn, target, order, behave, arrive, units = d
    sp = point(spawn) or S.start
    if side == ENEMY and S.duo:
        units = [(u[0], many(u[1])) for u in units]
    men = 0
    for u in units:
        if u[0].find('_Squad_') >= 0:
            men += 6 * u[1]
        else:
            men += u[1]
    live = 0
    for r in S.recs:
        if r.size() > 0 or now() - r.born < 5.0:
            live += 1
    if live > 150 or len(S.recs) > 600 or S.total + men > MAX_SLOTS:
        raise RuntimeError('too many units, group %d not created' % gid)
    names = []
    for u in units:
        names.extend([u[0]] * u[1])
    r = Rec(gid, side, names, (sp[1], sp[2], sp[3]), sp[4])
    r.air = arrive
    r.order = order
    r.behave = behave
    t = point(target)
    if t:
        r.target = (t[1], t[2], t[3])
    home = r.spawn
    if way:
        r.air = 0
        r.order = way.order
        r.target = way.target
        r.spawn = way.at
    S.recs.append(r)
    S.spawned[gid] = 1
    S.deadAt = -1.0
    create(r)
    r.spawn = home
    S.total += r.total
    if side != PLAYER:
        safe(r.g.SetAttackBehavior, attack_behaviour(r))
        if r.g.Size() > 0:
            issue(r)


def group_recs(gid):
    return [r for r in S.recs if r.gid == gid]


def move(r, p, limit):
    r.g.ClearCommands(si.CMD_PRIMARY)
    r.g.PostCommand(si.CMD_MoveGroup(pos(p), limit))


def short_of(a, b, gap):
    d = dist(a, b)
    if d <= gap:
        return None
    f = (d - gap) / d
    return (a[0] + (b[0] - a[0]) * f, b[1], a[2] + (b[2] - a[2]) * f)


def issue(r):
    g = r.g
    if r.side == PLAYER or g.Size() == 0:
        return
    r.seen = g.Size()
    here = r.target or r.spawn
    if r.order == O_HOLD:
        g.ClearCommands(si.CMD_PRIMARY)
        if r.art:
            g.SetBaseBehavior(si.BHB_Artillery(8.0, 15.0))
            if dist(flat(g.GetPosition()), here) > 40:
                move(r, here, 25)
        else:
            g.SetBaseBehavior(si.BHB_HoldPosition(pos(here)))
        r.next = now() + 1e9
    elif r.order == O_ATTACK and r.target:
        if r.art:
            g.SetBaseBehavior(si.BHB_Artillery(8.0, 15.0))
        else:
            g.SetBaseBehavior(si.BHB_HoldPosition(pos(r.target), 20))
        move(r, r.target, 20)
        r.next = now() + 1e9
    elif r.order == O_PATROL and r.target:
        g.ClearCommands(si.CMD_PRIMARY)
        g.SetBaseBehavior(si.BHB_Patrol([pos(r.target), pos(r.spawn)]))
        r.next = now() + 1e9
    else:
        if r.art:
            g.SetBaseBehavior(si.BHB_Artillery(8.0, 15.0))
        r.next = now() + 0.5 + random.random() * 2.0


def steer(r, t):
    g = r.g
    if r.side == ENEMY:
        prey = S.mine + S.friends
    else:
        prey = S.foes
    here = flat(g.GetPosition())
    if r.order == O_FOLLOW:
        u = nearest(S.mine, here)
        r.next = t + 6.0
        if u and dist(u[1], here) > 45:
            p = short_of(here, u[1], 22.0)
            if p:
                move(r, p, 14)
        return
    r.next = t + 11.0 + random.random() * 3.0
    goal = None
    if r.zone:
        z = point(S.hold)
        if z:
            goal = (z[1], z[2], z[3])
            u = nearest(prey, here)
            if u and dist(u[1], here) < 90:
                goal = u[1]
    if goal is None:
        u = nearest(prey, here)
        if u:
            goal = u[1]
        else:
            goal = (S.start[1], S.start[2], S.start[3])
    if r.last is not None and dist(here, r.last) < 6.0:
        r.still += 1
    else:
        r.still = 0
    r.last = here
    d = dist(here, goal)
    gap = r.near
    if r.art and not S.push:
        if d <= 300:
            return
        gap = 260.0
    elif r.still >= 1 and d < 160:
        r.near = max(6.0, r.near * 0.6)
        gap = r.near
    elif r.still == 0 and d > 200:
        r.near = 45.0
    if r.zone and goal[0] == point(S.hold)[1] and goal[2] == point(S.hold)[3]:
        gap = min(gap, 10.0)
    if r.still >= 3 and d > 160:                                # stuck far away
        r.stuck += 1
        r.still = 0
        unstick(r, here, goal)
        return
    p = short_of(here, goal, gap)
    if p:
        move(r, p, 14)


def unstick(r, here, goal):
    if r.stuck >= 4 and r.wave:
        r.g.DestroyGroup(0)
        return
    if r.stuck >= 2 and r.wave and S.spawns:
        sp = random.choice(S.spawns)
        if nearest(S.mine, sp) is None or dist(nearest(S.mine, sp)[1], sp) > 200:
            r.g.TeleportGroup(pos(sp))
            return
    a = random.random() * 6.28
    move(r, (here[0] + math.cos(a) * 40.0, 0.0, here[2] + math.sin(a) * 40.0), 14)
    r.next = now() + 6.0


def elite(r):
    for u in r.elite.keys():
        e = r.elite[u]
        try:
            h = wicg.GetUnitMember(u, 'health')
            m = wicg.GetUnitMember(u, 'maxhealth')
        except unit.UnknownUnitException:
            del r.elite[u]
            S.eliteLeft = max(0, S.eliteLeft - 1)
            say(M_BOSS_DEAD, e[0], S.eliteLeft)
            if S.boss:
                try:
                    S.boss.RemoveSubMarker(u, False, 1, True)
                except:
                    pass
                safe(S.boss.AddToCounter)
            continue
        if h < m and e[1] > 0 and h > 0:
            n = min(e[1], m - h)
            wicg.SetUnitData(u, 'health', int(h + n))
            e[1] -= n
            h += n
        e[2] = h + e[1]


# What is left of all of them together, in percent; -1 = none on the map.
def elite_strength():
    if not S.eliteAll or not S.eliteLeft:
        return -1
    a = 0.0
    for r in S.recs:
        for e in r.elite.values():
            a += e[2]
    return int(max(1.0, min(100.0, a * 100.0 / S.eliteAll)))


def manage(t):
    for r in S.recs[:]:
        try:
            if r.elite:
                elite(r)
            n = r.g.Size()
            if r.adopt and (t < r.adopt):
                adopt(r)
            if n == 0:
                if r.wave and r.g.Size(True) == 0 and t - r.born > 2.0:
                    S.recs.remove(r)
                    si.RemoveGroup(r.g)
                continue
            if r.side == PLAYER:
                continue
            if n > r.seen:
                issue(r)
                continue
            r.seen = n
            if t < r.next:
                continue
            steer(r, t)
        except:
            r.next = t + 5.0
            fail('group %d' % r.gid)


# ---------------------------------------------------------------- survival
def stage(w):
    w = w + S.diff - 1
    s = STAGES[0][1]
    for e in STAGES:
        if w >= e[0]:
            s = e[1]
    return s


def budget(w):
    b = (1500, 2500, 3500, 5000, 7000)[S.strength - 1] * (0.75, 1.0, 1.3)[S.diff]
    b *= (1.0 + S.growth / 100.0) ** min(w - 1, 60)
    if w % 5 == 0:
        b *= 1.5
        if S.extras & X_BOSS:
            b *= 0.7
    if S.duo:
        b *= DUO
    return min(b, 200000.0)


def role_names(role, n):
    if role == 'inf':
        return men(S.foe, SQUAD_INF)[:n]
    if role == 'at':
        return men(S.foe, SQUAD_AT)[:n]
    return [ROLES[role][3][S.foe - 1]] * n


def draw(table):
    total = 0
    keys = table.keys()
    keys.sort()
    for k in keys:
        total += table[k]
    x = S.rng.random() * total
    for k in keys:
        x -= table[k]
        if x <= 0:
            return k
    return keys[-1]


def plan(w):
    table = {}
    st = stage(w)
    for k in st.keys():
        if ROLES[k][0] & S.kinds:
            table[k] = st[k]
    if not table:
        for k in (K_INF, K_VEH, K_TANK, K_AIR, K_ART):
            if k & S.kinds:
                table[CHEAPEST[k]] = 1
                break
    onlyArt = S.kinds == K_ART
    arts = 2
    if w >= 12:
        arts = 4
    top = many(MAX_WAVE)
    left = budget(w)
    count = 0
    kinds = 0
    res = []
    tries = 0
    while left > 0 and count < top and len(res) < many(90) and table and tries < 2000:
        tries += 1
        role = draw(table)
        kind, cost, size, names = ROLES[role]
        if left > 60000 and cost < 800 and [k for k in table.keys() if ROLES[k][1] >= 800]:
            if kind != K_INF or count > 60:
                continue
        if kind == K_INF:
            price = cost
            n = size
        else:
            n = min(size, max(1, int((left + cost * 0.5) / cost)))
            price = cost * n
        if price > left * 1.35 and res:
            del table[role]
            continue
        if kind == K_ART and not onlyArt:
            n = min(n, arts)
            price = cost * n
            arts -= n
            if arts <= 0:
                del table[role]
                for k in table.keys():
                    if ROLES[k][0] == K_ART:
                        del table[k]
        res.append((role, role_names(role, n)))
        left -= price
        count += n
        kinds |= kind
        if left < 400:
            break
    res.sort()
    S.rng.shuffle(res)
    return res, kinds


def bosses(w):
    for role in ('htank', 'hheli', 'hart', 'apc', 'at'):
        if ROLES[role][0] & S.kinds:
            break
    if role == 'htank' and S.kinds & K_AIR and S.rng.random() < 0.35:
        role = 'hheli'
    n = min(5, 2 + w / 10)
    if S.duo:
        n += 1
    if role == 'at':
        return role, [MEN[S.foe][1]] * n
    return role, [ROLES[role][3][S.foe - 1]] * n


def compass(p):
    c = point(S.hold) or S.start
    a = math.atan2(-(p[0] - c[1]), -(p[2] - c[3]))              # 0 = north, grows to the east
    return int(math.floor(a / (math.pi / 4.0) + 0.5)) % 8


class Wave:
    pass


def make_wave(w):
    q = Wave()
    q.w = w
    S.rng = random.Random(S.seed * 1000 + w)
    groups, q.kinds = plan(w)
    ways = len(S.spawns)
    if w % 5:
        ways = min(ways, 1 + w / 2)
    pick = S.spawns[:]
    S.rng.shuffle(pick)
    q.ways = pick[:max(1, ways)]
    q.queue = []
    q.boss = None
    q.first = 0
    if S.extras & X_BOSS and w % 5 == 0:
        q.boss = bosses(w)
        q.kinds |= ROLES[q.boss[0]][0]
        q.first = (S.seed + w / 5 * 3) % NAMES
        q.queue.append((q.boss[0], q.boss[1], q.ways[0], 0, 1, 1))
    i = 0
    for g in groups:
        q.queue.append((g[0], g[1], q.ways[i % len(q.ways)], i, S.rng.random() < 0.5, 0))
        i += 1
    q.total = 0
    for g in q.queue:
        q.total += len(g[1])
    q.ways = q.ways[:max(1, min(len(q.ways), i))]
    q.dirs = 0
    for p in q.ways:
        q.dirs |= 1 << compass(p)
    return q


def next_wave():
    if S.nextWave is None or S.nextWave.w != S.wave + 1:
        S.nextWave = make_wave(S.wave + 1)
    return S.nextWave


def wave_flags(q):
    flags = q.kinds
    if q.w % 5 == 0:
        flags |= BIG
    if q.boss:
        flags |= ELITE
    return flags


def unmark():
    for k in S.marks:
        try:
            S.main.RemoveSubMarker(k)
        except:
            fail('mark')
    S.marks = []


def preview(t):
    if not S.extras & X_PREVIEW or not S.goals:
        return
    q = next_wave()
    if S.shown is q:
        return
    S.shown = q
    say(M_NEXT, q.w, wave_flags(q) | q.dirs << 16)
    unmark()
    if S.main:
        i = 0
        for p in q.ways:
            i += 1
            k = 'way%d' % i
            S.main.AddSubMarker(k, pos(p))
            S.marks.append(k)


def start_wave(t):
    q = next_wave()
    S.nextWave = None
    S.wave += 1
    w = S.wave
    S.queue = q.queue
    S.waveTotal = q.total
    S.waveFirst = q.first
    S.wstate = 1
    S.waveBorn = t
    S.lastSpawn = t
    S.unmarkAt = t + 20.0
    if S.waves and w == S.waves:
        say(M_LAST_WAVE, w, wave_flags(q))
    else:
        say(M_WAVE, w, wave_flags(q))


def make_elite(r):
    n = 0
    ids = [u.myUnitId for u in r.g.myUnits]
    S.eliteAll = 0
    S.elites += 1
    if S.gt:
        S.boss = si.Objective('WF_BOSS_%d' % (S.elites % 10), None, 'secondary', len(ids))
        S.boss.AddObjective()
    for u in ids:
        safe(wicg.SetExperienceLevel, u, 4)
        m = wicg.GetUnitMember(u, 'maxhealth')
        more = int(m * (1.0, 2.0, 3.0)[S.diff])
        r.elite[u] = [(S.waveFirst + n) % NAMES, more, m + more]
        S.eliteAll += m + more
        n += 1
        if S.boss:
            safe(S.boss.AddSubMarker, u, pos(r.spawn), False, u)
    S.eliteLeft = n
    say(M_BOSS, S.wave, S.waveFirst | n << 8)


def feed_wave(t):
    if not S.queue or t < S.nextFeed:
        return
    role, names, sp, i, bold, isElite = S.queue[0]
    if len(S.foes) + len(names) > MAX_ENEMIES or S.total + len(names) > MAX_SLOTS:
        return
    del S.queue[0]
    S.nextFeed = t + 0.5
    S.lastSpawn = t
    r = Rec(0, ENEMY, names, sp, 26.0)
    r.wave = S.wave
    r.order = O_HUNT
    r.zone = S.hold and i % 10 < 7
    if role in ('mart', 'hart'):
        r.art = 1
    S.recs.append(r)
    create(r)
    S.total += r.total
    for n in names:                                             # until the next scan
        S.foes.append((-1, sp))
    b = None
    if isElite and r.g.Size() > 0:
        r.zone = 0
        safe(make_elite, r)
    if ROLES[role][0] == K_AIR or r.art:
        r.near = 70.0
    elif S.diff == 0:
        b = si.BHA_StandFast()
    elif ROLES[role][0] == K_INF or bold:
        b = si.BHA_Aggressive()
    elif r.g.Size() >= 2:
        b = si.BHA_Flanker()
    if b:
        safe(r.g.SetAttackBehavior, b)
    issue(r)


def wave_left():
    n = 0
    for q in S.queue:
        n += len(q[1])
    for r in S.recs:
        if r.wave:
            n += r.g.Size(True)
    return n


def clean_up(t):
    age = t - S.lastSpawn
    if S.queue or age < 300:
        return 0
    few = wave_left() <= max(8, S.waveTotal / 10)
    for r in S.recs:
        if r.wave and r.g.Size() > 0 and (few or age > 480):
            p = flat(r.g.GetPosition())
            u = nearest(S.mine, p)
            if u is None or dist(u[1], p) > 170 or age > 900:
                safe(r.g.DestroyGroup, 0)
    if age > 900:
        return 1
    return age > 480 and not (S.waves and S.wave == S.waves)


def bonus_points(w):
    ap = int((400 + 40 * min(w, 30)) * (1.2, 1.0, 0.85)[S.diff])
    return ap / 50 * 50


def wave_bonus():
    ap = safe(add_ap, bonus_points(S.wave)) or 0
    safe(add_ta, 5)
    return ap


SUPPLY_AP, SUPPLY_TA = 1000, 20
SUPPLY = {1: ('US_M88A1_Arv', 'US_Tank_Abrahms', 'US_Tank_Abrahms'),
          2: ('NATO_Chieftain_AAVR_CHAARV', 'NATO_Tank_Leopard2', 'NATO_Tank_Leopard2'),
          3: ('USSR_VT55', 'USSR_T80U', 'USSR_T80U')}


def supply():
    ap = safe(add_ap, SUPPLY_AP) or 0
    safe(add_ta, SUPPLY_TA)
    for u in S.mine:
        try:
            wicg.SetPlayerUnitHealth(u[0], int(wicg.GetUnitMember(u[0], 'maxhealth')))
        except unit.UnknownUnitException:
            pass
        except:
            fail('repair')
            break
    if S.total + 6 <= MAX_SLOTS:
        r = Rec(-1, PLAYER, list(SUPPLY[S.me]), S.drop, 26.0)
        r.air = 1
        S.recs.append(r)
        safe(create, r)
        S.total += r.total
    say(M_SUPPLY, ap, SUPPLY_TA)


def drop_boss(t):
    if S.boss and S.bossGone and t >= S.bossGone:
        S.bossGone = 0.0
        safe(S.boss.RemoveObjective)
        S.boss = None


def survival(t):
    drop_boss(t)
    if S.unmarkAt and t >= S.unmarkAt:
        S.unmarkAt = 0.0
        if S.wstate == 1:
            unmark()
    if S.wstate == 0:
        safe(preview, t)
        if t >= S.waveAt:
            start_wave(t)
        return
    feed_wave(t)
    if t < S.nextWaveCheck:
        return
    S.nextWaveCheck = t + 1.0
    S.left = wave_left()
    S.push = not S.queue and t - S.lastSpawn > 60 and S.left <= max(6, S.waveTotal / 10)
    if S.left == 0 or clean_up(t):
        S.done = S.wave
        S.doneSecs = int(t - S.born)
        S.wstate = 0
        S.left = 0
        S.waveAt = t + max(5.0, S.pause)
        bonus = wave_bonus()
        if S.main:
            safe(S.main.AddToCounter)
        S.eliteAll = 0
        if S.boss:
            safe(S.boss.Completed)
            S.bossGone = t + 8.0
        if S.waves and S.wave >= S.waves:
            triggers(t, 0.0)
            finish(1)
        else:
            say(M_WAVE_DONE, S.wave, bonus)
            if S.extras & X_BOSS and S.wave % 5 == 0:
                safe(supply)


def defeat_checks(t, dt):
    if S.mine or not (S.hadUnits or t - S.born > 90.0):
        S.noUnits = 0.0
        S.saidNoUnits = 0
    else:
        if t < S.onTheWay:
            S.noUnits = 0.0
            S.saidNoUnits = 0
            return
        S.noUnits += dt
        limit = NO_UNITS
        if S.ap >= 500:
            if S.mode == 0:
                limit = 1e9
            else:
                limit = NO_UNITS * 2.5
        if limit > 1e8:
            S.saidNoUnits = 0                                   # no countdown any more
        S.noUnitsLimit = limit
        if not S.saidNoUnits and S.noUnits > 5.0 and limit < 1e8:
            S.saidNoUnits = 1
            say(M_NO_UNITS, int(limit - S.noUnits))
        if S.noUnits >= limit:
            finish(0)
            return
    z = point(S.hold)
    if S.mode == 1 and z:
        foes = count_in(S.foes, z, 1)
        own = count_in(S.mine, z) + count_in(S.friends, z)
        if foes and not own:
            S.zoneLost += dt
            if not S.saidZone and S.zoneLost > 2.0:
                S.saidZone = 1
                say(M_ZONE_LOST, int(ZONE_LOST - S.zoneLost))
            if S.zoneLost >= ZONE_LOST:
                finish(0)
        elif own and S.zoneLost > 0:
            S.zoneLost = 0.0
            if S.saidZone:
                say(M_ZONE_BACK)
            S.saidZone = 0


# ---------------------------------------------------------------- points
def add_ap(n):
    p = si.thePlayers[si.PLAYER_HUMAN]
    p.Update(True)
    top = int(p.myMaxAP)
    cur = int(p.myCurrentAP)
    n = max(-cur, min(n, max(0, MAX_AP - top)))
    if n:
        p.myMaxAP = max(0, top + n)
        p.myCurrentAP = max(0, cur + n)
        p.Update(True)
    return n


def add_ta(n):
    aid_of(si.PLAYER_HUMAN, n)
    if S.mate > 0:
        safe(aid_of, S.mate, n)


def aid_of(who, n):
    p = si.thePlayers[who]
    p.Update(True)
    top = float(p.myMaxTacticalAid)
    cur = float(p.myTacticalAid)
    want = max(0.0, min(200.0, cur + n))
    if want > top:
        p.myMaxTacticalAid = want
    p.myTacticalAid = want
    p.Update(True)


def income(t, dt):
    if S.inc <= 0:
        return
    S.incAcc += S.inc * dt / 60.0
    if t >= S.nextIncome:
        S.nextIncome = t + 10.0
        n = int(S.incAcc)
        S.incAcc -= n
        if n:
            add_ap(n)


# ---------------------------------------------------------------- when ... then ...
class Trig:
    def __init__(self, d):
        self.id, self.cond, self.ref, self.n, self.repeat, self.acts = d
        self.fired = 0
        self.at = 0.0
        self.since = 0.0
        self.armed = 1
        self.seen = 0
        self.heard = -1.0


def all_dead(t, me=None):
    for a in me.acts:
        if a[0] == T_SPAWN:
            return look_dead(t, [me])
    if S.deadAt != t:
        S.dead = look_dead(t, [])
        S.deadAt = t
    return S.dead


def can_fire(o, asked):
    if o in asked or (o.fired and not o.repeat):
        return 0
    c = o.cond
    if c == C_PLAYER_DEAD:
        return 0
    if c == C_GROUP_DEAD and o.ref == -1:
        return not (asked and asked[0].cond == C_GROUP_DEAD and asked[0].ref == -1)
    asked = asked + [o]
    if c == C_TRIGGER:
        x = S.trigById.get(o.ref)
        return x is not None and (x.fired > o.seen or can_fire(x, asked))
    if c in (C_GROUP_DEAD, C_GROUP_BELOW):
        return S.spawned.has_key(o.ref) or comes(o.ref, asked)
    if c == C_GROUP_IN:
        for r in group_recs(o.ref):
            if r.size() > 0:
                return 1
        return comes(o.ref, asked)
    if c == C_ENEMY_IN:
        if S.foes:
            return 1
        for gid in S.groups.keys():
            if S.groups[gid][0] == ENEMY and comes(gid, asked):
                return 1
        return 0
    return 1


def comes(gid, asked):
    for o in S.trigs:
        for a in o.acts:
            if a[0] == T_SPAWN and a[1] == gid and can_fire(o, asked):
                return 1
    return 0


def look_dead(t, asked):
    seen = 0
    for gid in S.groups.keys():
        if S.groups[gid][0] != ENEMY:
            continue
        if not S.spawned.has_key(gid):
            if comes(gid, asked):
                return 0
            continue
        seen = 1
        for r in group_recs(gid):
            if t - r.born < 2.0 or (r.adopt and t < r.adopt) or r.size() > 0:
                return 0
    return seen


def condition(tr, t, dt):
    c = tr.cond
    if c == C_START:
        if tr.repeat and tr.fired:
            return t - tr.at >= max(5, tr.n)
        return t - S.t0 >= tr.n
    if c == C_GROUP_DEAD and tr.ref == -1:
        return all_dead(t, tr)
    if c == C_GROUP_DEAD or c == C_GROUP_BELOW:
        if not S.spawned.has_key(tr.ref):
            return 0
        size = 0
        total = 0
        for r in group_recs(tr.ref):
            if t - r.born < 2.0 or (r.adopt and t < r.adopt):
                return 0
            size += r.size()
            total += r.total
        if c == C_GROUP_DEAD:
            return size == 0
        return size * 100 <= total * tr.n
    if c == C_PLAYER_IN:
        return count_in(S.mine, point(tr.ref)) > 0
    if c == C_ENEMY_IN:
        z = point(tr.ref)
        if count_in(S.foes, z) and not count_in(S.mine, z):
            tr.since += dt
            return tr.since >= tr.n
        tr.since = 0.0
        return 0
    if c == C_PLAYER_HOLDS:
        z = point(tr.ref)
        if not count_in(S.mine, z):
            tr.since = 0.0
            return 0
        if not count_in(S.foes, z, 1):
            tr.since += dt
        return tr.since >= tr.n
    if c == C_PLAYER_DEAD:
        if S.mine or t < S.onTheWay or not (S.hadUnits or t - S.born > 90.0):
            tr.since = 0.0
            return 0
        tr.since += dt
        return tr.since >= tr.n
    if c == C_WAVE_DONE:
        return S.done >= tr.n
    if c == C_GROUP_IN:
        z = point(tr.n)
        if z is None or not S.spawned.has_key(tr.ref):
            return 0
        ids = {}
        for r in group_recs(tr.ref):
            for u in r.g.myUnits:
                ids[u.myUnitId] = 1
        alive = 0
        there = 0
        for u in S.mine + S.friends + S.foes:
            if ids.has_key(u[0]):
                alive += 1
                if inside(u[1], z):
                    there += 1
        return there > 0 and there * 2 >= alive
    if c == C_TRIGGER:
        o = S.trigById.get(tr.ref)
        if o is None or o.fired <= tr.seen:
            return 0
        if tr.heard < 0:
            tr.heard = o.at
        if t - tr.heard >= tr.n:
            tr.seen = o.fired
            tr.heard = -1.0
            return 1
        return 0
    return 0


def triggers(t, dt):
    for tr in S.trigs:
        if S.phase != 1:
            return
        if tr.fired and not tr.repeat:
            continue
        try:
            ok = condition(tr, t, dt)
            if tr.cond not in (C_START, C_TRIGGER):
                if not ok:
                    tr.armed = 1
                    continue
                if not tr.armed or (tr.fired and t - tr.at < 5.0):
                    continue
                tr.armed = 0
                tr.since = 0.0
            if not ok:
                continue
        except:
            tr.repeat = 0
            tr.fired = 1
            fail('trigger %d' % tr.id)
            continue
        tr.fired += 1
        tr.at = t
        S.deadAt = -1.0
        i = 0
        for a in tr.acts:
            try:
                action(tr, i, a)
            except:
                fail('action %d of %d' % (i + 1, tr.id))
            i += 1


def give_orders():
    for r in S.recs:
        if r.todo:
            r.todo = 0
            if r.g.Size() > 0:
                issue(r)


def objective(tr, i, ref):
    p = point(ref)
    if p:
        p = pos((p[1], p[2], p[3]))
    return si.Objective('WF_%d_%d' % (tr.id, i), p)


def action(tr, i, a):
    kind, ref, ref2, n = a
    if kind == T_SPAWN:
        spawn_group(ref)
    elif kind == T_ORDER:
        p = point(ref2)
        for r in group_recs(ref):
            r.order = n
            r.target = None
            if p:
                r.target = (p[1], p[2], p[3])
            r.near = 45.0
            r.todo = 1
    elif kind == T_MESSAGE:
        say(M_TEXT, tr.id, i)
    elif kind == T_OBJ_ADD:
        if S.gt and not S.objs.has_key((tr.id, i)):
            o = objective(tr, i, ref)
            S.objs[(tr.id, i)] = o
            o.AddObjective()
        elif not S.gt:
            say(M_TEXT, tr.id, i)
    elif kind == T_OBJ_DONE or kind == T_OBJ_FAIL:
        for k in S.objs.keys():
            if k[0] == ref:
                if kind == T_OBJ_DONE:
                    S.objs[k].Completed()
                else:
                    S.objs[k].Failed()
    elif kind == T_POINTS:
        add_ap(n)
    elif kind == T_TA_POINTS:
        add_ta(n)
    elif kind == T_STRIKE:
        p = point(ref)
        S.strikes = [x for x in S.strikes if now() - x < 5.0]
        if p and len(S.strikes) < MAX_STRIKES:
            S.strikes.append(now())
            name = 'SINGLEPLAYER_' + STRIKES[n] + NATION[S.foe]
            wicg.DeploySupportWeapon(name, pos((p[1], p[2], p[3])), si.Position(1, 0, 0), 1, '')
    elif kind == T_TIMER:
        S.timerEnd = now() + n
    elif kind == T_CAMERA:
        p = point(ref)
        if p:
            camera((p[1], p[2], p[3]))
    elif kind == T_WIN:
        finish(1)
    elif kind == T_LOSE:
        finish(0)


class Way:
    def __init__(self, gid, t):
        d = S.groups[gid]
        sp = point(d[1]) or S.start
        self.gid = gid
        self.side = d[0]
        self.at = self.home = (sp[1], sp[2], sp[3])
        self.target = None
        tp = point(d[2])
        if tp:
            self.target = (tp[1], tp[2], tp[3])
        self.order = d[3]
        self.since = t
        self.speed = 18.0
        for u in d[6]:
            if is_soldier(u[0]):
                self.speed = 3.5
                break
            if not flies(u[0]):
                self.speed = min(self.speed, 8.0)

    def go(self, t):
        far = max(0.0, t - self.since) * self.speed
        self.since = t
        if self.side == PLAYER:
            return
        goal = self.target
        gap = 0.0
        if self.order == O_HUNT:
            goal = (S.start[1], S.start[2], S.start[3])
            gap = 150.0
        elif self.order == O_FOLLOW:
            goal = (S.start[1] + 25.0, S.start[2], S.start[3])
        if goal is None:
            return
        d = dist(self.at, goal)
        if self.order == O_PATROL:
            d = dist(self.home, goal)
            if d < 1.0:
                return
            x = far % (2.0 * d)
            if x > d:
                x = 2.0 * d - x
            self.at = on_line(self.home, goal, x)
        elif d > gap:
            self.at = on_line(self.at, goal, min(far, d - gap))


def flies(name):
    for k in ('scout', 'mheli', 'hheli'):
        if name in ROLES[k][3]:
            return 1
    return name in ('US_Blackhawk_UH', 'NATO_Superpuma_UH', 'USSR_Mi8_Hip')


def on_line(a, b, x):
    d = dist(a, b)
    if x >= d:
        return b
    while x > 0.0:
        f = x / d
        px, pz = a[0] + (b[0] - a[0]) * f, a[2] + (b[2] - a[2]) * f
        y = ground(px, pz)
        low, high = min(ground(a[0], a[2]), ground(b[0], b[2])), max(ground(a[0], a[2]), ground(b[0], b[2]))
        level = 1
        for o in ((8.0, 0.0), (-8.0, 0.0), (0.0, 8.0), (0.0, -8.0)):
            if abs(ground(px + o[0], pz + o[1]) - y) > 6.0:
                level = 0
        if level and low - 6.0 <= y <= high + 25.0:
            return (px, y, pz)
        x -= 15.0
    return a


def clock(until):
    when = {}
    for tr in S.trigs:
        if tr.cond == C_START:
            x = [float(tr.n)]
            while tr.repeat and len(x) < 500 and x[-1] < until:
                x.append(x[-1] + max(5, tr.n))
            when[tr.id] = [v for v in x if v <= until]
    for i in range(len(S.trigs)):
        new = 0
        for tr in S.trigs:
            if tr.cond != C_TRIGGER or when.has_key(tr.id) or not when.has_key(tr.ref):
                continue
            x = []
            last = -1.0
            for v in when[tr.ref]:
                if v > last:
                    last = v + tr.n
                    x.append(last)
                    if not tr.repeat:
                        break
            when[tr.id] = [v for v in x if v <= until]
            new = 1
        if not new:
            break
    return when


def fast_forward(at):
    when = clock(at)
    todo = []
    i = 0
    for tr in S.trigs:
        for v in when.get(tr.id, []):
            todo.append((v, i, tr))
            for a in tr.acts:
                if a[0] in (T_WIN, T_LOSE):
                    at = min(at, max(0.0, v - 1.0))
        i += 1
    todo.sort()
    S.t0 = now() - at
    ways = [Way(gid, 0.0) for gid in S.atStart]
    for v, i, tr in todo:
        if v >= at:
            break
        tr.fired += 1
        tr.at = S.t0 + v
        i = 0
        for a in tr.acts:
            safe(past, tr, i, a, v, ways)
            i += 1
    for tr in S.trigs:
        if tr.cond == C_TRIGGER and when.has_key(tr.ref):
            heard = [v for v in when[tr.ref] if v < at]
            done = [v for v in when.get(tr.id, []) if v < at]
            if done:
                tr.seen = len([v for v in heard if v <= done[-1]])
            if len(heard) > tr.seen:
                tr.heard = S.t0 + heard[tr.seen]
    for w in ways:
        w.go(at)
        safe(spawn_group, w.gid, w)
    if S.inc > 0:
        safe(add_ap, int(S.inc * at / 60.0))
    return at


def past(tr, i, a, v, ways):
    kind, ref, ref2, n = a
    if kind == T_SPAWN and S.groups.has_key(ref):
        ways.append(Way(ref, v))
        S.spawned[ref] = 1
    elif kind == T_ORDER:
        p = point(ref2)
        for w in ways:
            if w.gid == ref:
                w.go(v)
                w.home = w.at
                w.order = n
                w.target = None
                if p:
                    w.target = (p[1], p[2], p[3])
    elif kind == T_OBJ_ADD:
        if S.gt and not S.objs.has_key((tr.id, i)):
            S.objs[(tr.id, i)] = objective(tr, i, ref)
            S.late.append((tr.id, i))
    elif kind == T_OBJ_DONE or kind == T_OBJ_FAIL:
        S.late = [k for k in S.late if k[0] != ref]
    elif kind == T_POINTS:
        add_ap(n)
    elif kind == T_TA_POINTS:
        add_ta(n)
    elif kind == T_TIMER:
        S.timerEnd = S.t0 + v + n


def skip_waves(n):
    if S.waves:
        n = min(n, S.waves)
    S.wave = S.done = n - 1
    ap = 0
    for w in range(1, n):
        ap += bonus_points(w)
        if S.extras & X_BOSS and w % 5 == 0:
            ap += SUPPLY_AP
            add_ta(SUPPLY_TA)
        add_ta(5)
    add_ap(ap)
    ways = [Way(gid, 0.0) for gid in S.atStart]
    for tr in S.trigs:
        if tr.cond == C_WAVE_DONE and tr.n < n:
            tr.fired += 1
            tr.at = S.t0
            tr.armed = 0
            i = 0
            for a in tr.acts:
                safe(past, tr, i, a, 0.0, ways)
                i += 1
    for w in ways:
        if w.side != PLAYER and w.target and w.order == O_ATTACK:
            w.at = w.target
        safe(spawn_group, w.gid, w)


# ---------------------------------------------------------------- start and end
def camera(p, who=si.PLAYER_HUMAN):
    y = ground(p[0], p[2])
    x = min(max(p[0], S.area[0] + 5), S.area[2] - 5)
    z = max(p[2] - 75.0, S.area[1] + 5)
    y = max(y, ground(x, z))
    si.thePlayers[who].SetCameraPosition(si.Position(x, y + 62.0, z), si.Position(p[0], ground(p[0], p[2]), p[2]))


def drop_zone():
    d = S.drop
    wicg.SetDropzone(si.Position(d[0], ground(d[0], d[2]), d[2]))


def menus():
    n = S.me
    for u in BASIC_UNITS[n]:
        safe(si.AddToSPReinforcement, u)
    if not S.allTa:
        safe(si.ClearSupportWeapons, si.PLAYER_HUMAN)
        for w in BASIC_TA:
            safe(si.AddSupportWeapon, si.PLAYER_HUMAN, 'SINGLEPLAYER_' + w + NATION[n])
    for c in ('minimap', 'reinforcements', 'support'):
        safe(si.theGame.ShowGUIChunk, c)


def points():
    p = si.thePlayers[si.PLAYER_HUMAN]
    top = min(S.apStart, MAX_AP)
    p.myMaxAP = top
    p.myCurrentAP = top
    p.myMaxTacticalAid = float(max(60, S.ta))
    p.myTacticalAid = float(S.ta)
    p.Update(True)
    wicg.SetApRegrowthRate((20, 30, 40)[S.diff])


def auto_spawns():
    x0, z0, x1, z1 = S.area
    xm, zm = (x0 + x1) / 2.0, (z0 + z1) / 2.0
    i = 45.0
    res = []
    for p in ((x0 + i, z0 + i), (xm, z0 + i), (x1 - i, z0 + i), (x1 - i, zm), (x1 - i, z1 - i), (xm, z1 - i), (x0 + i, z1 - i),
              (x0 + i, zm)):
        q = (p[0], ground(p[0], p[1]), p[1])
        res.append((-dist(q, (S.start[1], 0.0, S.start[3])), q))
    res.sort()
    return [r[1] for r in res[:4]]


def start():
    if S.phase:
        return
    S.phase = 1
    S.t0 = S.born = now()
    t = S.t0
    S.lastTick = t
    try:
        side = si.thePlayers[si.PLAYER_HUMAN].myTeam
        if side in (1, 2, 3):
            S.me = side
    except:
        fail('side')
    if S.me == 3:
        S.foe = S.west
    else:
        S.foe = 3
    safe(si.DisableAllAIs)
    safe(si.theGame.PauseGameMode)
    safe(points)
    safe(menus)
    safe(wicg.EnableDropzone, True)
    safe(drop_zone)
    safe(wicg.ShowAllDropships, 1)
    s = S.start
    safe(camera, (s[1], s[2], s[3]))
    safe(scan)
    if S.at and S.mode == 1:
        safe(skip_waves, max(1, S.at / 1000))
    elif S.at:
        safe(fast_forward, float(S.at))
    else:
        for d in S.atStart:
            safe(spawn_group, d)
    if S.mate > 0:
        safe(mate_aid)
    safe(si.theGame.FadeIn, 2)
    safe(si.ClientCommand, 'PlayMusicEvent', 'OnMissionStart')
    if S.mode == 1:
        sp = S.spawns
        if not sp:
            S.spawns = auto_spawns()
        S.waveAt = t + S.pause + 30.0
    S.redrop = t + 3.0


def goals():
    S.goals = 1
    if S.mode == 1 and S.gt:
        if S.waves:
            S.main = si.Objective('WF_SURV', None, 'primary', S.waves)
        else:
            S.main = si.Objective('WF_SURV', None)
        S.main.AddObjective()
        if S.done:                                              # started in the middle
            safe(S.main.AddToCounter, S.done)
        z = point(S.hold)
        if z:
            S.holdObj = si.Objective('WF_HOLD', pos((z[1], z[2], z[3])))
            S.holdObj.AddObjective()
    for k in S.late:
        safe(S.objs[k].AddObjective)
    S.late = []


def finish(won):
    if S.phase != 1:
        return
    S.endAt = now() + 2.5
    if won:
        S.phase = 2
    else:
        S.phase = 3


def end_game():
    S.ended = 1
    if S.phase == 2:
        for o in (S.main, S.holdObj, S.boss):
            if o:
                safe(o.Completed)
        si.EndGame(S.me)
    else:
        for o in (S.main, S.holdObj, S.boss):
            if o:
                safe(o.Failed)
        si.GameOver(None)


def tick():
    if S is None:
        return
    t = now()
    if S.phase == 0:
        if S.bootAt is None:
            S.bootAt = t
        elif t - S.bootAt > 8.0:
            start()
        return
    if S.phase != 1:
        if not S.ended and t >= S.endAt:
            end_game()
        return
    if t < S.nextTick:
        return
    dt = min(1.0, t - S.lastTick)
    S.lastTick = t
    S.nextTick = t + 0.25
    if t >= S.nextScan:
        S.nextScan = t + 1.0
        safe(scan)
        both = safe(all_ap) or 0
        if both < S.apBoth - 250 and not S.mine:
            S.onTheWay = t + ON_THE_WAY
        S.apBoth = both
        S.ap = safe(current_ap) or 0
    if S.redrop and t >= S.redrop:
        S.redrop = 0
        safe(drop_zone)
    if not S.goals and t - S.born > 2.5:
        safe(goals)
    safe(income, t, dt)
    safe(manage, t)
    if t - S.born > 2.0:
        triggers(t, dt)
        if S.phase == 1:
            safe(give_orders)
    if S.phase == 1 and S.mode == 1:
        safe(survival, t)
    if S.phase == 1:
        safe(defeat_checks, t, dt)


def current_ap():
    n = int(si.thePlayers[si.PLAYER_HUMAN].myCurrentAP)
    if S.mate > 0:
        n = max(n, safe(mate_ap) or 0)
    return n


def all_ap():
    n = int(si.thePlayers[si.PLAYER_HUMAN].myCurrentAP)
    if S.mate > 0:
        n += safe(mate_ap) or 0
    return n


def mate_ap():
    return int(si.thePlayers[S.mate].myCurrentAP)


# ---------------------------------------------------------------- interface for C
def boot(m):
    global S
    s = State()
    del errors[:]
    s.phase = 0
    s.bootAt = None
    s.stamp = int(random.random() * 1000000000.0) + 1
    s.t0 = s.lastTick = s.nextTick = s.nextScan = 0.0
    s.msgid = 0
    s.out = []
    s.mode = m['mode']
    s.me = m['team']
    s.west = m['west']
    s.foe = 3
    s.diff = m['diff']
    s.apStart = m['ap']
    s.inc = m['inc']
    s.ta = m['ta']
    s.allTa = m['allTa']
    s.gt = m['gt']
    s.waves = m['waves']
    s.strength = m['strength']
    s.growth = m['growth']
    s.pause = float(m['pause'])
    s.kinds = m['kinds']
    s.hold = m['hold']
    s.extras = m.get('extras', 0)                               # X_*
    s.seed = m.get('seed', 0) or 1 + int(random.random() * 999999999.0)
    s.at = m.get('at', 0)
    s.duo = m.get('duo', 0)                                     # two players are expected
    s.mate = 0
    s.rng = random.Random(s.seed)
    s.nextWave = None
    s.shown = None
    s.marks = []
    s.unmarkAt = 0.0
    s.boss = None
    s.bossGone = 0.0
    s.eliteAll = 0
    s.eliteLeft = 0
    s.elites = 0
    s.waveFirst = 0
    s.doneSecs = 0
    s.late = []
    s.born = 0.0
    s.area = m['area']
    s.pts = {}
    s.start = None
    s.drop = None
    s.spawns = []
    for p in m['pts']:
        s.pts[p[0]] = p[1:]
        if p[1] == P_START and s.start is None:
            s.start = p[1:]
        elif p[1] == P_DROPZONE and s.drop is None:
            s.drop = (p[2], p[3], p[4])
        elif p[1] == P_SPAWN:
            s.spawns.append((p[2], p[3], p[4]))
    if s.drop is None:
        s.drop = (s.start[1], s.start[2], s.start[3])
    s.spawns = s.spawns + m['spawns']
    s.groups = {}
    s.atStart = []
    for g in m['groups']:
        s.groups[g[0]] = (g[1], g[2], g[3], g[4], g[5], g[6], g[8])
        if g[7]:
            s.atStart.append(g[0])
    s.trigs = [Trig(d) for d in m['trig']]
    s.trigById = {}
    for tr in s.trigs:
        s.trigById[tr.id] = tr
    s.artNames = {}
    for k in ('mart', 'hart'):
        for n in ROLES[k][3]:
            s.artNames[n] = 1
    s.recs = []
    s.gcount = 0
    s.spawned = {}
    s.dead = 0
    s.deadAt = -1.0
    s.strikes = []
    s.objs = {}
    s.main = None
    s.holdObj = None
    s.goals = 0
    s.mine = []
    s.foes = []
    s.friends = []
    s.total = 0
    s.hadUnits = 0
    s.noUnits = 0.0
    s.onTheWay = 0.0
    s.noUnitsLimit = NO_UNITS
    s.saidNoUnits = 0
    s.zoneLost = 0.0
    s.saidZone = 0
    s.ap = s.apBoth = s.apStart
    s.incAcc = 0.0
    s.nextIncome = 0.0
    s.redrop = 0
    s.timerEnd = 0.0
    s.wave = 0
    s.push = 0
    s.done = 0
    s.wstate = 0
    s.waveAt = 0.0
    s.waveBorn = 0.0
    s.lastSpawn = 0.0
    s.waveTotal = 0
    s.left = 0
    s.queue = []
    s.nextFeed = 0.0
    s.nextWaveCheck = 0.0
    s.endAt = 0.0
    s.ended = 0
    S = s
    server = sys.modules.get('server')
    if server is None:
        server = si
    if not hasattr(si, 'wf_update'):
        si.wf_update = si.OnUpdate
    server.OnUpdate = on_update
    si.RE_OnGameStarted(si.Action(safe, start))


def poll(stamp, ack, mate=-1):
    s = S
    if s is None:
        return '0'
    safe(set_mate, mate)
    t = now()
    while stamp == s.stamp and s.out and s.out[0][0] <= ack:
        del s.out[0]
    kind = 0
    secs = 0
    if s.phase == 1:
        if s.timerEnd > t:
            kind = 2
            secs = int(s.timerEnd - t + 0.99)
        elif s.mode == 1 and s.wstate == 0:
            kind = 1
            secs = int(max(0.0, s.waveAt - t) + 0.99)
    dead = -1
    if s.saidNoUnits and s.noUnits > 0:
        dead = int(max(0.0, s.noUnitsLimit - s.noUnits))
    zone = -1
    if s.saidZone and s.zoneLost > 0:
        zone = int(max(0.0, ZONE_LOST - s.zoneLost))
    head = '%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d|' % (s.stamp, s.phase, s.wave, s.waves, s.left, kind, secs, s.done, dead, zone,
                                                              len(errors), s.ended, s.doneSecs, safe(elite_strength) or -1, s.seed)
    msgs = []
    for m in s.out[:8]:
        msgs.append('%d:%d:%d:%d' % m)
    return head + ';'.join(msgs)
