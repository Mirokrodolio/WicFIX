/* part of colobby.c: Lobby_View, Lobby_Do */
#include "coview.h"

const wchar_t *Lobby_RoleName(int r) { return k_role[r < 0 || r >= NEL(k_role) ? 0 : r].name[g_de != 0]; }
const wchar_t *Lobby_DiffName(int d) { return DiffName(d); }

static void Special(CoView *v, const State *t)
{
    int m;
    if (!t->kind)
        return;
    m = Map_Find(t->folder);
    v->kind = t->kind;
    v->side = t->side;
    v->map = -1;
    lstrcpynA(v->mapFolder, t->folder, sizeof(v->mapFolder));
    lstrcpynW(v->special, KindName(t), NEL(v->special));
    _snwprintf(v->specialSub, NEL(v->specialSub) - 1, TR(L"Map: %s", L"Karte: %s"), m >= 0 ? Map_Get(m)->name[g_de != 0] : L"?");
}

void Lobby_View(CoView *v)
{
    State t;
    Ready rd;
    CoopInfo ci;
    Found f[8];
    char ver[VERLEN];
    int i, err, m;
    memset(v, 0, sizeof(*v));
    if (!s_ini)
        return;
    Coop_Info(&ci);
    Lock();
    t = s_sh.st;
    rd = s_sh.rd;
    v->linked = s_sh.linked;
    memcpy(v->other, s_sh.other, sizeof(v->other));
    memcpy(v->mine, s_sh.mine, sizeof(v->mine));
    err = s_sh.err;
    memcpy(ver, s_sh.errVer, VERLEN);
    memcpy(f, s_sh.found, sizeof(f));
    v->nfound = s_mode == L_SEARCH ? s_sh.nfound : 0;
    Unlock();
    v->have = s_have;
    v->mode = s_mode == L_OFF && s_byCode ? LV_MATE : s_mode;
    v->state = t.state;
    v->ready = rd.ready;
    v->away = s_mode == L_HOST ? rd.phase != PH_MENU : s_phase != PH_MENU;
    v->failed = s_failed;
    v->inMenu = Map_InMenu();
    lstrcpynW(v->me, s_mode == L_OFF || s_mode == L_SEARCH ? s_name : MyName(), 24);
    if (s_mode == L_MATE)
        lstrcpynW(v->other, t.name, 24);
    if (err)
        lstrcpynW(v->err, s_byCode && (err == E_LOST || err == E_NOBODY)
                              ? TR(L"The lobby of your friend does not answer. Trying again.", L"Die Lobby deines Freundes antwortet nicht. Ich versuche es weiter.")
                              : ErrText(err, ver), NEL(v->err));
    if (s_code[0])
        lstrcpynW(v->typed, s_code, NEL(v->typed));
    else
        _snwprintf(v->typed, NEL(v->typed) - 1, L"%S", s_typed);
    if (!s_byCode)
        lstrcpynA(v->ip, s_ip, sizeof(v->ip));
    for (i = 0; i < s_nmaps && i < LV_MISSIONS; i++) {
        const MapInfo *mi = Map_Get(s_maps[i]);
        v->folder[i] = mi->folder;
        v->name[i] = mi->name[g_de != 0];
        v->soviet[i] = (BYTE)(Map_CampaignSide(s_maps[i]) == 3);
        v->won[i] = (BYTE)(s_wonBits >> i & 1);
        v->nwon += v->won[i];
    }
    v->nmaps = i;
    if (s_mode == L_MATE) {
        v->map = LobbyMap(t.folder);
        lstrcpynA(v->mapFolder, t.folder, sizeof(v->mapFolder));
        Special(v, &t);
        v->diff = t.diff;
        v->anywhere = t.anywhere;
        v->orders = t.orders;
        v->brief = t.brief;
        v->films = t.films;
        v->own = t.own;
        v->tanks = t.tanks;
        for (i = 0; i < MC_COUNT; i++)
            v->ncheats += t.allow >> i & 1;
    } else {
        v->map = s_map;
        if (v->nmaps)
            lstrcpynA(v->mapFolder, v->folder[s_map], sizeof(v->mapFolder));
        v->diff = s_diff;
        v->anywhere = s_rules.anywhere;
        v->orders = s_rules.orders;
        v->brief = s_rules.brief;
        v->films = s_films;
        v->own = s_rules.own;
        v->tanks = s_rules.tanks;
        if (s_mode == L_HOST && s_kind) {
            Special(v, &t);
            v->diff = s_own.difficulty;
            v->anywhere = 1;
            v->tanks = v->brief = v->films = 0;
        }
        for (i = 0; i < MC_COUNT; i++)
            v->ncheats += s_cheat == 1 || (s_cheat == 2 && s_pick >> i & 1);
    }
    v->canSame = ci.same;
    v->cheat = s_cheat;
    v->pick = s_pick;
    v->role = s_role;
    for (i = 0; i < v->nfound && i < 8; i++) {
        CoFound *q = &v->found[i];
        memcpy(q->name, f[i].name, sizeof(q->name));
        lstrcpynA(q->ip, f[i].ip, 16);
        q->full = f[i].full;
        q->same = strcmp(f[i].ver, Wf_Version()) == 0;
        lstrcpynA(q->folder, f[i].folder, 32);
        m = LobbyMap(f[i].folder);
        if (f[i].kind)
            _snwprintf(q->mission, NEL(q->mission) - 1, L"%s%s", f[i].kind == K_SURVIVAL ? TR(L"Survival on ", L"Überleben auf ") : TR(L"Custom mission on ", L"Eigene Mission auf "),
                       Map_Find(f[i].folder) >= 0 ? Map_Get(Map_Find(f[i].folder))->name[g_de != 0] : L"?");
        else if (m >= 0)
            _snwprintf(q->mission, NEL(q->mission) - 1, L"Mission %d, %s", m + 1, Map_Get(s_maps[m])->name[g_de != 0]);
    }
}

int Lobby_IsRule(int id, const wchar_t *head)
{
    if (head)
        return !lstrcmpW(head, TR(L"Rules for your partner", L"Regeln für den Mitspieler")) || !lstrcmpW(head, TR(L"Cheats for your partner", L"Cheats für den Mitspieler"));
    return id == R_DIFF || id == R_BRIEF || id == R_FILMS || id == R_ANY || id == R_ORDERS || id == R_UNITS || id == R_TANKS || id == R_CHEATS || (id >= R_CHEAT0 && id < R_CHEAT0 + MC_COUNT);
}

void Lobby_Do(int what, int v)
{
    static const struct { int row, op; } k[] = {
        { R_OPEN, UO_RUN }, { R_SEARCH, UO_RUN }, { R_JOIN, UO_RUN }, { R_FOUND, UO_RUN }, { R_CLOSE, UO_RUN }, { R_MAP, UO_SET }, { R_DIFF, UO_SET },
        { R_ANY, UO_SET }, { R_ORDERS, UO_SET }, { R_BRIEF, UO_SET }, { R_UNITS, UO_SET }, { R_TANKS, UO_SET }, { R_CHEATS, UO_SET }, { R_START, UO_RUN },
        { R_READY, UO_SET }, { R_BRANCH, UO_SET }, { R_AGAIN, UO_RUN }, { R_CAMPAIGN, UO_RUN }, { R_FILMS, UO_SET } };
    if (what < 0 || what >= NEL(k) || !s_ini)
        return;
    if (what == LA_SEARCH && ((s_mode == L_SEARCH) == (v != 0) || (v && (s_mode != L_OFF || s_byCode))))
        return;
    Menu_PageAct(PG_COOP, k[what].row + (what == LA_FOUND ? v : 0), k[what].op, v);
}

void Lobby_Text(int what, const wchar_t *t)
{
    Menu_SetInput(t);
    Menu_PageAct(PG_COOP, what == LT_NAME ? R_NAME : R_ADDR, UO_TEXT, 0);
}
