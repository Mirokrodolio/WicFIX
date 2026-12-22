from wicsim import sim
import sys
from fixsrc import MAP, SRC
report = []


def check(ok, text):
    if ok:
        report.append('ok   ' + text)
    else:
        report.append('FAIL ' + text)


sim.boot()
import wicg
import base
PARTNER = 8
real = [0]
inside = {}


def direction(who, on):
    if who == 7701:
        if on:
            real[0] += 1
        else:
            real[0] -= 1
        assert real[0] >= 0
        return True


member = wicg.GetUnitMember


def get_member(uid, name):
    v = member(uid, name)
    if name == 'owner' and v == PARTNER and not real[0]:
        return 1
    return v


def scripted(uid):
    if sim.unit(uid).owner != 0:
        raise RuntimeError('unit %d does not belong to the script' % uid)


def enter(uid, container, instant=0):
    scripted(uid)
    inside[uid] = container


def leave(uid):
    for i in inside.keys():
        if inside[i] == uid:
            sim.unit(i).pos = sim.unit(uid).pos
            del inside[i]


move = wicg.MoveUnit


def move_unit(uid, *a):
    scripted(uid)
    return move(uid, *a)


def teleport(uid, pos, *a):
    if sim.unit(uid).owner not in (1, PARTNER):
        raise RuntimeError('not a unit of a player')
    sim.unit(uid).pos = (float(pos.myX), float(pos.myY), float(pos.myZ))


setdata = wicg.SetUnitData


def set_data(uid, name, value):
    scripted(uid)
    return setdata(uid, name, value)


def kill(uid, killer=-1):
    sim.event('OnUnitDestroyed', uid, killer)
    del sim.units[uid]
    if uid in inside:
        del inside[uid]


sim.kill = kill
wicg.SetSpawnerDirection = direction
wicg.GetUnitMember = get_member
wicg.UnitEnterContainer = enter
wicg.UnitUnloadContainer = leave
wicg.MoveUnit = move_unit
wicg.TeleportPlayerUnit = teleport
wicg.SetUnitData = set_data
wicg.GetContainerId = lambda uid: inside.get(uid, -1)
wicg.GetMapName = lambda: MAP
places = {}


def instance(inst):
    name = inst._Instance__name
    if name not in sim.instances:
        n = len(sim.instances)
        sim.instances[name] = (100.0 + 90 * (n % 14), 40.0, 100.0 + 90 * (n / 14), 20.0)
    import position
    x, y, z, r = sim.instances[name]
    inst._Instance__position = position.Position(x, y, z)
    inst._Instance__radius = r
    return 1


wicg.GetInstanceData = instance
server = __import__('server')
server.OnInit()
import serverimports as si
import unittypes
import mapvars
import allunits
if SRC:
    exec SRC in {}


def put(kind, n, owner, x, z, squad=None):
    if squad is None:
        squad = wicg.GetAndIncNextFreeSquadId()
    team = 3
    if MAP != 'usfarmland5':
        team = 1
    return [wicg.CreateUnit(kind, si.Position(x + 3 * i, 40.0, z), 0.0, owner, team, squad) for i in range(n)]


def where(e):
    t, w = sys.exc_info()[2], []
    while t:
        w.append('%s:%d %s' % (t.tb_frame.f_code.co_filename[-14:], t.tb_lineno, t.tb_frame.f_code.co_name))
        t = t.tb_next
    return '%s [%s]' % (e, ' < '.join(w[-7:]))


def near(uid, name, r):
    a, b = si.GetPosition(name), sim.unit(uid).pos
    return abs(a.myX - b[0]) <= r and abs(a.myZ - b[2]) <= r


def farm():
    import xreactions
    import misc
    allunits.GroupSetup()
    allunits.Player()
    soldier, car = unittypes.infantryUSSR[0], [t for t in unittypes.containerUSSR if t not in unittypes.airUSSR][0]
    host = [put(soldier, 5, 1, 300 + 40 * i, 700) for i in range(3)]
    mate = [put(soldier, 5, PARTNER, 300 + 40 * i, 800) for i in range(2)]
    tank = put(car, 1, PARTNER, 420, 800)
    # losses
    lost = []
    si.RegisterReaction
    r = xreactions.RE_OnPlayerUnitDestroyed(1, si.Action(lost.append, 1))
    r.myRepeating = True
    for u in mate[1]:
        sim.kill(u)
    sim.run(1.0)
    check(not lost, 'squad of the partner dead: not one of the counted ones (%d)' % len(lost))
    extra = put(soldier, 5, 1, 500, 700)
    for u in extra:
        sim.kill(u)
    sim.run(1.0)
    check(len(lost) == 1, 'squad of the host dead: counted once (%d)' % len(lost))
    # pick-up
    done = []
    si.RE_OnCustomEvent('ChangedOwner', si.Action(done.append, 1))
    allunits.RendezvousTransportMoveInPlace()
    check(mapvars.heliCount == 3, 'one helicopter for each squad of the host: %d' % mapvars.heliCount)
    sim.run(20.0)
    err = ''
    try:
        allunits.RendezvousTransportStart()
        for u in host[0]:
            check(u in inside, 'soldier %d of the host is in a helicopter' % u)
        sim.run(120.0)
    except Exception, e:
        err = where(e)
    check(not err, 'no error in the pick-up %s' % err)
    check(len(done) == 1, 'the helicopters have landed, the mission goes on')
    check(not [u for s in host for u in s if sim.unit(u).owner != 1], 'the soldiers belong to the host again')
    check(not [u for s in host for u in s if not near(u, 'areaTeleport', 140)], 'and stand at the landing place')
    check(not [u for u in mate[0] + tank if not near(u, 'areaTeleport', 140)], 'so do the units of the partner')
    check(not [u for u in mate[0] + tank if sim.unit(u).owner != PARTNER], 'which still belong to the partner')
    allunits.GiveSecureDropZoneReinforcements()
    want = 3 + mapvars.REINFORCE_INFANTRY + mapvars.REINFORCE_MECHANIZED + mapvars.REINFORCE_SNIPER
    check(mapvars.squadsRemaining == want, 'squads left: %d, wanted %d' % (mapvars.squadsRemaining, want))


def york():
    lost = []
    server.RE_OnPlayerUnitsKilled(1, 3, si.Action(lost.append, 1))
    t = unittypes.tanksUS[0]
    host, mate = put(t, 5, 1, 300, 300), put(t, 8, PARTNER, 300, 400)
    for u in mate + host[:2]:
        sim.kill(u)
    sim.run(1.0)
    check(not lost, 'eight losses of the partner, two of the host: the third is still to come')
    sim.kill(host[2])
    sim.run(1.0)
    check(len(lost) == 1, 'third loss of the host: counted')


def bridge():
    allunits.Player()
    mapvars.grpPlayerTank = si.CreateGroup('grpPlayerTank', [unittypes.tanksUS[0]], 'areaProtectRuSpawn1', 0, 1)
    mapvars.grpPlayerTank.SetOwner(1)
    mapvars.grpCiviliansBus1 = si.CreateGroup('b1', [], '', 0, 1)
    mapvars.grpCiviliansBus2 = si.CreateGroup('b2', [], '', 0, 1)
    mapvars.grpCiviliansBus3 = si.CreateGroup('b3', [], '', 0, 1)
    for g in mapvars.pltPlayer.myGroups:
        g.SetOwner(1)
    mate = put(unittypes.tanksUS[0], 7, PARTNER, 300, 1500)
    err = ''
    try:
        allunits.PlayerTeleport()
        sim.run(2.0)
    except Exception, e:
        err = where(e)
    check(not err, 'no error %s' % err)
    check(not [u.myUnitId for u in mapvars.grpPlayerAPC.myUnits if not near(u.myUnitId, 'areaPlayerTeleport2', 60)], 'the host is over the bridge')
    check(not [u for u in mate if not near(u, 'areaPlayerTeleport3', 40)], 'so is the partner')
    spots = {}
    for u in mate:
        spots[sim.unit(u).pos] = 1
    check(len(spots) == 7, 'on places of their own')
    check(not [u for u in mate if sim.unit(u).owner != PARTNER], 'and the units still belong to the partner')


{'usfarmland5': farm, 'newyork1': york, 'seattle3': bridge}[MAP]()
check(real[0] == 0, 'owners as before')
