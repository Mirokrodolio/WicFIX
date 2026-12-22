from wicsim import sim
report = []


def check(ok, text):
    if ok:
        report.append('ok   ' + text)
    else:
        report.append('FAIL ' + text)


sim.boot()
for n in ('areaStart', 'areaA', 'CP_Base'):
    sim.instances[n] = (300.0, 40.0, 300.0, 25.0)

import sys
server = type(sys)('server')
sys.modules['server'] = server
exec '''from serverimports import *
grp = CreateGroup('old', [USSR_T80U, USSR_T62], 'areaA', PLAYER_SCRIPT, TEAM_USSR)
grpPlayer = CreateGroup('oldPlayer', [US_M60A3], 'areaStart', PLAYER_HUMAN, TEAM_USA)
fired = []
obj = Objective('OldGoal', 'CP_Base')
obj.AddObjective()
Timer(60.0, Action(fired.append, 'timer'), 'OldTimer')
Repeat(1.0, Action(fired.append, 'repeat'))
RE_OnEmptyGroup(grpPlayer, Action(GameOver, obj, ['x', 1]))
grp.ActivateRefillMode(1, 2, [USSR_T62], 'areaA', 10, None, 3.0)
q = ActionQueue('oldQueue')
q.AddDelay(5)
q.AddFunction(fired.append, 'queue')
q.Execute()
''' in server.__dict__
import wicg
import serverimports as si
stray = wicg.CreateUnit(si.USSR_T62, si.Position(500, 40, 500), 0.0, 3, si.TEAM_USSR, 0, 0)
sim.run(3.0)
check(len(server.fired) >= 2, 'campaign stand-in runs: %s' % server.fired)


# ---- taking over a running mission ----
def take_over():
    import sys
    import unit
    import wicg
    import serverimports as si
    from wicgame.objective import Objective
    if si.isInAlternativeMode:
        raise RuntimeError('cutscene is running')
    for m in sys.modules.values():
        if m is None or not hasattr(m, '__dict__'):
            continue
        for o in m.__dict__.values():
            if isinstance(o, Objective) and o.IsActive():
                o.RemoveObjective()
    si.DisableAllAIs()
    si.PurgeAllActionQueues()
    wicg.PurgeMessageBoxQueue('all')
    si.CancelAllActiveAirDrops()
    si.ExecuteClearSystem()
    for i in range(512):
        try:
            wicg.GetUnitMember(i, 'owner')
        except unit.UnknownUnitException:
            continue
        wicg.RemovePlayerUnit(i, 0)
    wicg.ShowTimer(1, 'x', 0.0, 0)
    wicg.ShowTimer(1, 'x', 0.0, 1)
    si.ClientCommand('PurgeReactions', False)


take_over()
check(len(sim.units) == 0 and stray not in sim.units, 'take over: no units left')
check(sim.last('wicg.SetObjective')[1] == 'OldGoal' and sim.last('wicg.SetObjective')[7] == 'removed', 'take over: objective removed')
before = len(server.fired)
sim.run(70.0)
check(len(server.fired) == before and len(sim.units) == 0 and sim.over is None, 'take over: nothing of the old script runs any more')
check(si.theReactions is not server.theReactions, 'names imported by the old server module point to the dead system')

# ---- groups ----
from serverimports import *
a = si.CreateGroup('wfA', [si.USSR_T80U, si.USSR_T80U, si.USSR_BMP_2], Position(600, 0, 600), si.PLAYER_SCRIPT, si.TEAM_USSR)
check(a.Size() == 3 and [sim.units[u.myUnitId].team for u in a.myUnits] == [3, 3, 3], 'CreateGroup at a Position: 3 units of team 3')
inf = si.CreateGroup('wfInf', [si.USSR_MARINE] * 8, Position(650, 0, 600), 0, 3)
squads = {}
for u in inf.myUnits:
    squads[u.myUnit.mySquadId] = squads.get(u.myUnit.mySquadId, 0) + 1
check(inf.Size() == 8 and max(squads.values()) <= 6 and len(squads) == 2, 'infantry list is split into squads of at most 6: %s' % squads.values())
try:
    si.CreateGroup('wfA')
    check(0, 'same name twice')
except Exception, e:
    check(e.__class__.__name__ == 'GroupNameException', 'group name must be unique: GroupNameException')
e1 = si.CreateGroup()
check(e1.IsEmpty() and e1.myName[:5] == 'Group', 'empty group without a name')

d = si.CreateGroup('wfDrop', [], None, 0, 3)
d.DropUnitsAtPosition([si.USSR_T62, si.USSR_T62], Position(700, 0, 700), 0, 3, 0, si.NORTH)
check(d.Size() == 0 and d.Size(True) == 2, 'air drop: Size() 0, Size(True) 2')
dropped = []
si.RE_OnGroupUnitsDropped(d, si.Action(dropped.append, 1))
d.PostCommand(si.CMD_WaitUntilNextDrop())
d.PostCommand(si.CMD_MoveGroup(Position(720, 0, 700), 8))
sim.run(20.0)
check(d.Size() == 2 and dropped == [1], 'air drop arrived and belongs to the group')
check(abs(d.GetPosition().myX - 720) < 10, 'command after the drop was carried out: x=%.0f' % d.GetPosition().myX)

# ---- orders ----
a.SetFormation(si.FORMATION_LINE, 12)
a.SetAttackBehavior(si.BHA_Aggressive())
a.PostCommand(si.CMD_MoveGroup(Position(660, 0, 600), 10))
a.PostCommand(si.CMD_Wait(2.0))
reached = []
a.PostCommand(si.CMD_CustomCommand(si.Action(reached.append, 1)))
sim.run(15.0)
check(a.IsCloseTo(Position(660, 0, 600), 20) and reached == [1], 'move, wait, custom command in order')
a.SetBaseBehavior(si.BHB_Patrol([Position(660, 0, 600), Position(700, 0, 600)]))
seen = {}
for i in range(60):
    sim.run(0.5)
    seen[int(a.GetPosition().myX / 10)] = 1
check(min(seen) <= 66 and max(seen) >= 69, 'patrol between two points: x/10 = %s' % sorted(seen))
a.SetBaseBehavior(si.BHB_Idle())


# hunt the player: an own timer that renews the target
def nearest_player_unit(grp, player=1):
    import unit
    import wicg
    import serverimports as si
    best = None
    if grp.IsEmpty():
        return None
    p = grp.GetPosition()
    for i in wicg.GetUnitsInAreaXZ(si.Position(768, 0, 768), 1500.0) or []:
        if wicg.GetUnitMember(i, 'owner') != player:
            continue
        q = wicg.GetUnitMember(i, 'position')
        d = (p.myX - q.myX) ** 2 + (p.myZ - q.myZ) ** 2
        if best is None or d < best[0]:
            best = (d, i, q)
    return best


me = wicg.CreateUnit(si.US_M60A3, Position(900, 40, 600), 0.0, si.PLAYER_HUMAN, si.TEAM_USA, 0, 0)
t = nearest_player_unit(a)
check(t and t[1] == me, 'nearest unit of the player found')
a.ClearCommands()
a.PostCommand(si.CMD_MoveGroup(t[2], 40))
sim.run(25.0)
check(a.IsCloseTo(Position(900, 0, 600), 60), 'hunting group reached the player unit')
a.PostCommand(si.CMD_Follow(inf, 10.0, False, 2.0))
sim.run(40.0)
check(a.IsCloseTo(inf, 30), 'CMD_Follow(group) ends next to it')

# ---- reactions ----
ev = []
si.RE_OnPlayerInArea(si.PLAYER_HUMAN, si.Area(Position(905, 0, 600), 30), si.Action(ev.append, 'in'))
si.RE_OnTeamNotInArea(si.TEAM_USSR, si.Area(Position(100, 0, 100), 30), si.Action(ev.append, 'noenemy'))
si.RE_OnGroupSize(inf, 4, si.Action(ev.append, 'half'))
si.RE_OnEmptyGroup(inf, si.Action(ev.append, 'dead'))
sim.run(1.0)
check('in' in ev and 'noenemy' in ev, 'area reactions fired: %s' % ev)
for u in inf.myUnits[:4]:
    sim.kill(u.myUnitId)
check(ev[-1] == 'half', 'RE_OnGroupSize(group, 4) when 4 are left')
for u in inf.myUnits[:]:
    sim.kill(u.myUnitId)
check(ev[-1] == 'dead' and inf.IsEmpty(), 'RE_OnEmptyGroup')
r = si.Repeat(1.0, si.Action(ev.append, 'tick'))
sim.run(3.5)
n = ev.count('tick')
si.RemoveReaction(r)
sim.run(3.0)
check(n == 3 and ev.count('tick') == 3, 'Repeat(1.0) 3 times in 3.5 s, stopped by RemoveReaction')


# an exception in an action
def bad():
    ev.append('bad')
    raise ValueError('x')


def quiet_step():
    try:
        sim.step()
        return 0
    except ValueError:
        return 1


si.Delay(0.1, si.Action(bad))
later = []
si.Delay(0.2, si.Action(later.append, 1))
errors = 0
for i in range(20):
    errors += quiet_step()
check(errors >= 15 and later == [], 'PITFALL: an exception in an action repeats every tick (%d times) and blocks all later timers' % errors)
si.theReactions.RemoveAllTimers()


def guarded(func, *args):
    try:
        return func(*args)
    except Exception, e:
        ev.append('caught %s' % e)
        return None


si.Delay(0.1, si.Action(guarded, bad))
si.Delay(0.2, si.Action(later.append, 1))
for i in range(20):
    quiet_step()
check(later == [1] and ev[-1] == 'caught x', 'with a guard the next timers run')

# ---- text, objectives, countdown, points ----
o = si.Objective('WF_1', Position(660, 40, 600), 'primary', 2)
o.AddObjective()
c = sim.last('wicg.SetObjective')
check(c[0] == 1 and c[1] == 'WF_1' and c[2] == 2 and c[6] == 'primary' and c[7] == 'new' and abs(c[5].myY - 43) < 0.1, 'objective with marker 3 m above the point')
o.AddToCounter()
done = []
si.RE_OnCustomEvent(o.GetPostEvent(), si.Action(done.append, 1))
o.AddToCounter()
check(done == [1], 'counter reached its total: event "%s"' % o.GetPostEvent())
o.Completed()
check(sim.last('wicg.SetObjective')[7] == 'completed', 'objective completed')
fin = []
tm = si.Timer(5.0, si.Action(fin.append, 1), 'Evacuation in', True, 0)
check(sim.last('wicg.ShowTimer') == (1, 'Evacuation in', 5.0, 0), 'countdown shown')
sim.run(5.5)
check(fin == [1] and sim.last('wicg.ShowTimer') == (1, 'Evacuation in', 0, 0), 'countdown ran out and was hidden')
si.thePlayers[1].myMaxAP = 4000
si.thePlayers[1].myCurrentAP = 2500
si.thePlayers[1].Update(True)
si.AddAPToPlayer(500)
si.thePlayers[1].myMaxTacticalAid = 80.0
si.thePlayers[1].myTacticalAid = 25.0
p = sim.players[1]
check((p.ap, p.maxap, p.ta, p.maxta) == (3000, 4500, 25.0, 80.0), 'points: %s' % ((p.ap, p.maxap, p.ta, p.maxta),))
si.AddToSPReinforcement('US_M60A3')
check(sim.last('wicg.SetUnitCostForSPRole') == ('US_M60A3', 800, 'REBATE_REBATED'), 'AddToSPReinforcement')
si.AddSupportWeapon(si.PLAYER_HUMAN, 'SINGLEPLAYER_Artillery_US')
check(sim.last('wicg.AddSupportWeapon') == (1, 'SINGLEPLAYER_Artillery_US', 1), 'AddSupportWeapon')
for c in ('minimap', 'reinforcements', 'support'):
    si.theGame.ShowGUIChunk(c)
check(sim.last('wicg.SetCoreSystemState') == ('support', 'enabled'), 'ShowGUIChunk')

# ---- strikes ----
wicg.DeploySupportWeapon('SINGLEPLAYER_Napalmstrike_USSR', Position(660, 40, 600), Position(1, 0, 0), 1, '')
n = sim.count('wicg.DeploySupportWeapon')
si.TA_Position(0.5, Position(660, 40, 600))
sim.run(1.0)
check(sim.count('wicg.DeploySupportWeapon') == n + 1, 'TA_Position after its delay: %s' % (sim.last('wicg.DeploySupportWeapon')[0],))

# ---- AI player ----
ai = si.AI(si.PLAYER5)
ai.AddGroup(d)
ai.HoldZone(Position(700, 0, 700), 40, None, si.AI_STANCE_OFFENSIVE)
ai.Enable()
check([sim.units[u.myUnitId].owner for u in d.myUnits] == [5, 5] and sim.ai[4], 'AI(PLAYER5): id 4, its units have owner 5')
ai.RemoveAllUnits()
check([sim.units[u.myUnitId].owner for u in d.myUnits] == [0, 0], 'units given back to the script')

# ---- unit limit ----
full = si.CreateGroup('wfFull', [], None, 0, 3)
made = 0
try:
    while 1:
        full.CreateUnitsAtPosition([si.USSR_T62], Position(200, 0, 200))
        made += 1
except Exception, e:
    check(e.__class__.__name__ == 'CreateUnitException' and len(sim.units) == 512, 'unit number 513: CreateUnitException')
si.RemoveGroup(full, True)
check(full.IsEmpty(), 'RemoveGroup(g, True) destroys the units')

# ---- end ----
si.EndGame(si.TEAM_USA)
check(sim.over == 1, 'EndGame(TEAM_USA)')
k = len(sim.calls)
sim.run(2.0)
check(si.theReactions._Reactions__Pause, 'reactions are paused after EndGame')
names = {}
for c in sim.client:
    names[c[0]] = 1
report.append('     client commands used: %s' % ', '.join(sorted(names)))
