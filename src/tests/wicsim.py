import sys
import math

WICG = """
    SendChat DebugMessage SetWeather MissionFailed MissionCompleted
    GetGameData GetGameObjectData SetSlowMo SetApRegrowthRate SetStartingAP
    SetMaxAP SetUnitScoreToTAMultiplier SetDomTotalDominationFactor GetPlayerTeam IsSinglePlayer
    GetInstanceData GetInstance GetDifficultyLevel IsLoadedGame GetMaxNumPlayers
    GetUnitsInAreaXZ ThrowEvent ThrowEventToPlayer GetVisibleEnemyUnits GetVisibleEnemyUnitsInArea
    CreateUnit CreateUnitsWithSpawner MoveUnit MoveUnits UnitEnterContainer
    UnitUnloadContainer UnitEnterBuilding UnitEnter TeleportPlayerUnit Attack
    UnitAttackUnit UnitAttackPosition UnitStop UnitRepair SetUnitPrisonerFlag
    RemoveUnit RemovePlayerUnit GetUnitData GetUnitMember SetUnitData
    SetPlayerUnitHealth SetPlayerUnitInvulnerable ChangeUnitsOwner GetNextFreeSquadId GetAndIncNextFreeSquadId
    GetSquadSize GetContainerId MoveUnitsCover DisableAllUnits GetExperienceLevel
    GetExperiencePoints SetExperienceLevel SetPlayerExperienceLevel SetUnitCostForSPRole SetUnitCostForFPMRole
    SetUnitNumLimitedPurchasable AddUnitNumLimitedPurchasable GetUnitNumLimitedPurchasable GetUnitsLeftOfType SetUnitApOwner
    SetUnitCreditValue TrackUnit UnTrackUnit GetKillerUnit GetKillerHitDirection
    GetKillerPlayer GetMetaType IsContainable GetContainableType GetCPC_ContainableType
    GetImmovable AddRectToPathMap RemoveRectFromPathMap IgnoreUnitsOwnedByPlayerId IgnoreUnit
    ResupplyPlayerSquads EnableDisbandUnit EnableHoldFire EnableSpecialAbilitiesForUnit UseOffensiveSpecialAbilityOnUnit
    UseDefensiveSpecialAbility ForceSetStance IsUnitInForest SetCommandPointActive GetCommandPointOwner
    SetCommandPointOwner CreateCommandPointEx CreatePerimeterPointEx CreateFortificationPointEx FreezeFortifications
    SetFortificationLevel RemoveFortification CheckFortificationLevel SetCamera GetCameraPosition
    GetCameraRotation GetCameraLookAt GetCameraHeightToGround SetCameraNew GetCameraNew
    GetBuildingData SetBuildingData DamageBuilding DamageBuildingEx DamageGameObject
    MakeDestructibleObjectInvurnable SetWidgetStatus FlashWidget ClientPythonCommand ShowMessageBox
    HideMessageBox PurgeMessageBoxQueue GetPlayerData SetPlayerData SetSPEndBlackBackground
    EndGame SetObjective UpdateObjective AddSubObjectiveMarker RemoveSubObjectiveMarker
    CreateGenericModel BindGenericModelSoundToBone DeleteGenericModel CameraSplineFromFile ShowTimer
    SetMRBState SetGameModePauseState SetCoreSystemState ShowMinimapIcon FadeIn
    EnableDropzone SetDropzone GetDropzone AddScriptEvent AddScriptEventAll
    CancelAllSpawners AddLOSCircle AddLOSRectangle RemoveLOSArea PlayerStopUnit
    ShowAllDropships SetSpawnerDirection EnableAI IsAIEnabled RemoveAIZone
    HideAIZone HoldAIZone HoldAIZoneLine HoldAICommandPointArea EnableAIBuy
    EnableAITAUse DropTAUsingMeAsHost EnableAISpecialAbilities SetAISpecialAbilityOffensiveFactor EnableAIInfantryEnterBuildings
    SetAITAZones ScriptDebugOutputAIEnable ScriptDebugOutputAIDisable IsScriptDebugOutputAIEnable SetShouldBlockForIncomingArtillery
    AddDeploymentZone RemoveDeploymentZone AddDeploymentZoneToTeam RemoveDeploymentZoneFromTeam GetDeploymentZoneFileName
    ForceNewDeploymentPosition CloneUnitType OverrideHealthForUnitType GetMovieLength GetNrOfScenesInMovie
    IsMoviebox AddSupportWeapon RemoveSupportWeapon ClearSupportWeapons DeploySupportWeapon
    CancelSupportWeapon GetMapName CompleteMedal IsConsoleVersion
""".split()
WICP = """
    write PrintText PrintTextBig PostScreenMessage PrintTextLocCatIntInt
    PrintTextLocCatInt PrintTextLoc ShowMessageBox ShowTipText ActivateGuiHandler
    FlashWidget FlashOrderPaletteButton FlashReinforcementButton ChooseDropZone SetSoundVolumes
    ResetSoundVolumes ResetSoundVolumesIndividual EnableCommandPointSounds DisableCommandPointSounds PlayMusicEvent
    AddArea Shake EnableWarFilter FadeIn FadeOut
    StopFade OverrideGlobalLodFudge OverrideGlobalLodFudgeRelative GetCameraPosition GetCameraLookAt
    GetDistanceToGround SetCameraPosition SetCameraLookAt SetDefaultCameraLookAtPosition SetCameraMode
    LoadCinematicCamera StartCinematicCamera StopCinematicCamera GetSelectedUnit GetSelectedUnits
    UndoSelection EnableDZModel ShowTutorialHelper HideAllTutorialHelpers EnableAvailableTANotification
    SetMoodFrame EnableAutoMoods SendPlayerAction SetCommandPointVisible SetActiveObjectiveInBrowser
    SendPlayerEvent GetInstancePosition GetInstanceRadius IsSinglePlayer CheckMousePressed
    CheckMouseDown CheckKeyPressed CheckKeyDown World2Screen MouseToWorld
    SetTutorialMessage TutorialStart TutorialEnd TutorialInputDisable TutorialInputEnable
    TutorialMessageBox TutorialMessageBoxRemove TutorialInfoMessage TutorialInfoMessageRemove TutorialObjective
    TutorialAddObjectiveMarker TutorialGroundMarker TutorialGroundMarkerRemove LoadOrderRestrictionMask EnableOrderRestrictionMask
    DisableOrderRestrictionMask EnableTARestriction DisableTARestriction EnableEnterBuildingRestriction DisableEnterBuildingRestriction
    PlaySoundTrack StopSoundTrack QuickSave
""".split()
CCAM = """
    GrabCamera ReleaseCamera EnableFovOverride PurgeCamera SetCameraType
    GoToPosition GoToPositionNow GoToPositionAfterRelease GoToUnit GoToUnitNow
    GoToProjectile GoToProjectileNow GoToEffect GoToEffectNow GoToNamedProjectile
    GoToNamedProjectileNow GoToNamedEffect GoToNamedEffectNow LookAtPosition LookAtPositionNow
    LookAtUnit LookAtUnitNow LookAtProjectile LookAtProjectileNow LookAtEffect
    LookAtEffectNow LookAtNamedProjectile LookAtNamedProjectileNow LookAtNamedEffect LookAtNamedEffectNow
    GetLatestProjectileId GetLatestEffectId LookAngle LookAngleNow ZoomTo
    ZoomToNow Bank BankNow VelocityImpulse ZoomImpulse
    RotationImpulse BankImpulse GetPosition GetRotation GetFov
    IsActive
""".split()
CMOV = """
    LoadMMovie UnloadMMovie ControlScriptCam ReleaseScriptCam SetGetY
    PreloadMMovie PreStartMovieMusic
""".split()
CSND = """
    Play Pause Unpause SetVolume AddTimedMute
    GetVolume
""".split()


class Module(object):
    pass


def make_module(name, names, impl, log):
    m = sys.modules.get(name)
    if m is None:
        m = type(sys)(name)
        sys.modules[name] = m

    def default(fn):
        def call(*args):
            log.append((name + '.' + fn, args))
            return None
        return call
    for n in names:
        setattr(m, n, default(n))
    for n in impl:
        f = impl[n]

        def wrap(fn, func):
            def call(*args):
                log.append((name + '.' + fn, args))
                return func(*args)
            return call
        if n in names:
            f = wrap(n, f)
        setattr(m, n, f)
    return m


class SimUnit:
    pass


class SimPlayer:
    def __init__(self):
        self.Name = ''
        self.team = 0
        self.ap = 0
        self.maxap = 0
        self.ta = 0.0
        self.maxta = 0.0


def hash32(s):
    a = 1
    b = 0
    for c in s:
        a = (a + ord(c)) % 65521
        b = (b + a) % 65521
    v = (b << 16) | a
    if v >= 0x80000000L:
        v = v - 0x100000000L
    return int(v)


def flat(p):
    return (float(p.myX), float(p.myY), float(p.myZ))


class Sim:
    MAXUNITS = 512

    def __init__(self):
        self.now = 100.0
        self.dt = 0.05
        self.calls = []
        self.units = {}
        self.spawns = []
        self.players = {}
        for i in range(17):
            self.players[i] = SimPlayer()
        self.squad = 1
        self.ai = {}
        self.over = None
        self.cps = {}
        self.marker = 0
        self.markers = {}
        self.instances = {}
        self.client = []
        self.difficulty = 1
        self.single = 1
        self.mates = {}

    # ---- natives ----
    def unit(self, uid):
        if uid not in self.units:
            import unit
            raise unit.UnknownUnitException('no unit %s' % uid)
        return self.units[uid]

    def CreateUnit(self, utype, pos, heading, owner, team, squad=0, key=0):
        if type(utype) is not int:
            raise TypeError('an integer is required')
        for uid in range(self.MAXUNITS):
            if uid not in self.units:
                break
        else:
            return -1
        u = SimUnit()
        u.id = uid
        u.type = utype
        u.pos = flat(pos)
        u.heading = heading
        u.owner = owner
        u.team = team
        u.squad = squad
        u.health = u.maxhealth = 1000
        u.maxspeed = 12.0
        u.speed = 12.0
        u.target = None
        u.hold = 0
        u.invul = 0
        u.attack = None
        u.rank = 0
        self.units[uid] = u
        self.event('OnUnitCreated', uid, squad, key)
        return uid

    def CreateUnitsWithSpawner(self, types, pos, owner, team, key, a=0, direction=None):
        for t in types:
            if type(t) is not int:
                raise TypeError('an integer is required')
        self.spawns.append([self.now + 6.0, list(types), flat(pos), owner, team, key])

    def MoveUnit(self, uid, pos, heading, speed, back=0):
        u = self.unit(uid)
        u.target = flat(pos)
        u.speed = speed
        return 1

    def MoveUnitsCover(self, uids, pos, distance=0.0):
        return self.MoveUnits(uids, pos, None)

    def MoveUnits(self, uids, pos, direction, formation=2, distance=10.0):
        import position
        x, y, z = flat(pos)
        r = []
        for uid in uids:
            self.unit(uid)
            r.append(position.Position(x, y, z + distance * 0.5 * len(r)))
        return r

    def UnitStop(self, uid):
        self.unit(uid).target = None

    def UnitAttackPosition(self, uid, pos):
        self.unit(uid).attack = flat(pos)

    def UnitAttackUnit(self, uid, other):
        self.unit(other)
        self.unit(uid).attack = other

    def RemoveUnit(self, uid, explode=0):
        self.unit(uid)
        self.kill(uid, -1)

    def GetUnitMember(self, uid, name):
        import position
        u = self.unit(uid)
        if name == 'position':
            return position.Position(*u.pos)
        owner = u.owner
        if self.mates.has_key(owner):
            owner = 1
        return {'owner': owner, 'team': u.team, 'type': u.type, 'heading': u.heading, 'health': u.health, 'maxhealth': u.maxhealth,
                'maxspeed': u.maxspeed, 'squadid': u.squad, 'isholdingfire': u.hold, 'invunerable': u.invul, 'iscontainer': 0,
                'uiname': 'unit', 'minrange': 0.0, 'maxrange': 150.0}[name]

    def SetPlayerUnitHealth(self, uid, value):
        self.unit(uid).health = value

    def SetExperienceLevel(self, uid, level):
        self.CheckInt(level)
        self.unit(uid).rank = level

    def AddSubObjectiveMarker(self, player, name, uid, x, y, z):
        self.CheckInt(player, uid, x, y, z)
        if uid >= 0:
            self.unit(uid)
        self.marker += 1
        self.markers[self.marker] = (name, uid, x, z)
        return self.marker

    def RemoveSubObjectiveMarker(self, player, name, marker, isUnit):
        if self.markers.get(marker, ('',))[0] != name:
            raise ValueError('no marker %s of %s' % (marker, name))
        del self.markers[marker]

    def GetUnitData(self, obj, statics=0):
        self.unit(obj.myID)

    def SetUnitData(self, uid, name, value):
        u = self.unit(uid)
        if name == 'position':
            u.pos = flat(value)
            u.target = None
        elif name == 'owner':
            u.owner = value
        elif name == 'team':
            u.team = value
        elif name == 'health':
            u.health = value
        elif name == 'heading':
            u.heading = value
        elif name == 'isHoldingFire':
            u.hold = value
        elif name == 'invulnerable':
            u.invul = value
        else:
            raise ValueError('SetUnitData ' + name)

    def GetUnitsInAreaXZ(self, pos, radius):
        x, y, z = flat(pos)
        if type(radius) is not float and type(radius) is not int:
            raise TypeError('a float is required')
        r = []
        for u in self.units.values():
            if (u.pos[0] - x) ** 2 + (u.pos[2] - z) ** 2 <= radius * radius:
                r.append(u.id)
        return r

    def GetVisibleEnemyUnitsInArea(self, team, pos, radius):
        return [i for i in self.GetUnitsInAreaXZ(pos, radius) if self.units[i].team not in (team, 0)]

    def GetInstanceData(self, inst):
        name = inst._Instance__name
        if name not in self.instances:
            return None
        import position
        x, y, z, r = self.instances[name]
        inst._Instance__position = position.Position(x, y, z)
        inst._Instance__radius = r
        return 1

    def GetAndIncNextFreeSquadId(self):
        self.squad += 1
        return self.squad - 1

    def GetSquadSize(self, squad):
        return len([u for u in self.units.values() if u.squad == squad])

    def GetPlayerData(self, p):
        s = self.players[p._Player__id]
        p._Player__team = s.team
        p._Player__currentAP = s.ap
        p._Player__maxAP = s.maxap
        p._Player__tacticalAid = s.ta
        p._Player__maxTacticalAid = s.maxta

    def SetPlayerData(self, p, name, value):
        s = self.players[p._Player__id]
        if name == 'currentAP':
            s.ap = value
        elif name == 'maxAP':
            s.maxap = value
        elif name == 'tacticalAid':
            s.ta = value
        elif name == 'maxTacticalAid':
            s.maxta = value
        else:
            raise ValueError(name)

    def ClientPythonCommand(self, player, name, args):
        self.client.append((name, args))

    def ChangeUnitsOwner(self, ai, owner):
        r = []
        for u in self.units.values():
            if u.owner == ai + 1:
                u.owner = owner
                r.append(u.id)
        return r or None

    def CheckInt(self, *args):
        for a in args:
            if not isinstance(a, (int, float)):
                raise TypeError('a number is required')

    def ShowTimer(self, player, name, secs, index=0):
        self.CheckInt(player, secs, index)
        if not isinstance(name, str):
            raise TypeError('argument 2 must be string')
        if index not in (0, 1):
            raise ValueError('timer index %s would read outside the two HUD timers' % index)
        return 1

    def ShowMessageBox(self, player, name, mid, unitId, pos, blink=0):
        self.CheckInt(mid, unitId)
        flat(pos)

    def SetObjective(self, player, name, total, flag, unitId, pos, kind, state):
        self.CheckInt(player, total, flag, unitId)
        flat(pos)
        if kind not in ('primary', 'secondary') or state not in ('new', 'completed', 'failed', 'removed', 'active'):
            raise ValueError('%s %s' % (kind, state))

    def DeploySupportWeapon(self, name, pos, direction, level, tracking=''):
        flat(pos)
        flat(direction)
        self.CheckInt(level)

    def EndGame(self, team=-1):
        self.over = team

    def MissionFailed(self):
        self.over = 'failed'

    def EnableAI(self, i, flag):
        self.CheckInt(i, flag)
        self.ai[i] = flag

    def GetCommandPointOwner(self, name):
        return self.cps.get(name, 0)

    # ---- driving ----
    def event(self, name, *args):
        m = sys.modules.get('server') or sys.modules.get('serverimports')
        f = getattr(m, name, None)
        if f:
            f(*args)

    def kill(self, uid, killer=-1):
        if uid in self.units:
            del self.units[uid]
            self.event('OnUnitDestroyed', uid, killer)

    def step(self):
        self.now += self.dt
        for s in self.spawns[:]:
            if s[0] <= self.now:
                self.spawns.remove(s)
                import position
                for t in s[1]:
                    self.CreateUnit(t, position.Position(*s[2]), 0.0, s[3], s[4], 0, s[5])
        for u in self.units.values():
            if u.target:
                dx = u.target[0] - u.pos[0]
                dz = u.target[2] - u.pos[2]
                d = math.sqrt(dx * dx + dz * dz)
                go = u.speed * self.dt
                if d <= go:
                    u.pos = u.target
                    u.target = None
                else:
                    u.pos = (u.pos[0] + dx / d * go, u.pos[1], u.pos[2] + dz / d * go)
        self.event('OnUpdate')

    def run(self, secs):
        end = self.now + secs
        while self.now < end:
            self.step()

    def count(self, name):
        return len([1 for c in self.calls if c[0] == name])

    def last(self, name):
        for i in range(len(self.calls) - 1, -1, -1):
            if self.calls[i][0] == name:
                return self.calls[i][1]
        return None

    def boot(self):
        log = self.calls
        impl = {}
        for n in dir(self):
            impl[n] = getattr(self, n)
        natives = {}
        for n in WICG:
            if n in impl:
                natives[n] = impl[n]
        natives.update({
            'IsSinglePlayer': lambda: self.single, 'IsMoviebox': lambda: 0, 'IsLoadedGame': lambda: 0, 'IsConsoleVersion': lambda: 0,
            'GetDifficultyLevel': lambda: self.difficulty, 'GetMaxNumPlayers': lambda: 16, 'GetMapName': lambda: 'testmap',
            'GetContainerId': lambda uid: -1, 'IsAIEnabled': lambda i: self.ai.get(i, 0), 'IsScriptDebugOutputAIEnable': lambda i: 0,
            'GetNextFreeSquadId': lambda: self.squad, 'GetGameData': lambda g: 1, 'AddLOSCircle': lambda p, r: 7,
            'GetDropzone': lambda *a: None,
            'RemovePlayerUnit': self.RemoveUnit, 'GetMovieLength': lambda *a: 1.0, 'GetNrOfScenesInMovie': lambda *a: 1})
        wicg = make_module('wicg', WICG, natives, log)
        base = make_module('base', ['DebugMessage', 'StartProfiling', 'StopProfiling'], {
            'StringToInt': hash32, 'GetCurrentTime': lambda: self.now, 'GetElapsedTime': lambda: self.dt,
            'GetRealCurrentTime': lambda: self.now, 'GetRealElapsedTime': lambda: self.dt, 'GetY': lambda x, z, a=0, b=0: 40.0,
            'GetHeadingXZ': lambda a, b: math.atan2(b.myX - a.myX, b.myZ - a.myZ), 'Random': lambda: 0.5, 'write': lambda s: None}, [])
        wic = make_module('wic', [], {'ServerEventHandler': lambda *a: 1, 'ClientEventHandler': lambda *a: 1}, log)
        game = make_module('wic.game', [], {'Players': self.players}, log)
        common = make_module('wic.common', [], {'GetCurrentTime': lambda: self.now}, log)
        wic.game = game
        wic.common = common
        wic.__path__ = []
        make_module('wicp', WICP, {'IsSinglePlayer': lambda: self.single}, log)
        make_module('ccamera', CCAM, {}, log)
        make_module('cmovieplayer', CMOV, {}, log)
        make_module('csound', CSND, {}, log)
        self.players[1].team = 1


sim = Sim()
