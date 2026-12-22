/* part of editor.c: page for new and saved missions */
enum { NK_HOLD, NK_ATTACK, NK_CONVOY, NK_RAID, NK_SURVIVAL, NK_EMPTY, NK_COUNT };

static const struct { const char *map; Txt2 t; } k_mapText[] = {
    { "berlin1", { L"The big park at the Wall, wide avenues and a river. Many hiding places under the trees.", L"Der große Park an der Mauer, breite Alleen und ein Fluss. Viele Verstecke unter den Bäumen." } },
    { "do_apocalypse", { L"Dense jungle with a river. Poor visibility, many hiding places.", L"Dichter Dschungel mit einem Fluss. Wenig Sicht, viele Verstecke." } },
    { "do_studio", { L"Film sets, halls and parking lots. Short distances and many corners.", L"Kulissen, Hallen und Parkplätze. Kurze Wege und viele Ecken." } },
    { "do_tequila", { L"A small village in dry, open country with a road and small woods. Good for quick missions.", L"Ein kleines Dorf in trockenem, offenem Land mit Straße und Wäldchen. Gut für schnelle Missionen." } },
    { "europe1", { L"A ruin on steep cliffs, meadows and a coast road behind it. The heights give a wide view.", L"Eine Ruine an steilen Klippen, dahinter Wiesen und eine Küstenstraße. Von oben hast du weite Sicht." } },
    { "europe2", { L"A town on a hillside above a river, fields around it. Good for defending from house to house.", L"Eine Stadt am Hang über einem Fluss, rundum Felder. Gut zum Verteidigen von Haus zu Haus." } },
    { "europe3", { L"Fields, vineyards and a golf course by a small lake. Open country for tanks.", L"Felder, Weinberge und ein Golfplatz an einem kleinen See. Offenes Land für Panzer." } },
    { "europe4", { L"A small town by the sea with a beach and a harbor. Good for landings and fights from house to house.", L"Ein kleiner Ort am Meer mit Strand und Hafen. Gut für Landungen und Kämpfe von Haus zu Haus." } },
    { "europe5", { L"A village at a canal close to the beach. It all comes down to who gets across the water.", L"Ein Dorf an einem Kanal, nah am Strand. Es kommt darauf an, wer übers Wasser kommt." } },
    { "newyork1", { L"The Statue of Liberty and the islands around it. Lots of water, little room.", L"Die Freiheitsstatue und die Inseln ringsum. Viel Wasser, wenig Platz." } },
    { "norway1", { L"Snow, rocks and deep water. The paths lead through narrow valleys.", L"Schnee, Felsen und tiefes Wasser. Die Wege führen durch enge Täler." } },
    { "russia1", { L"A radar station in snowy mountains, with forest and a winding road. Good for raids.", L"Eine Radarstation in verschneiten Bergen, mit Wald und einer kurvigen Straße. Gut für Überfälle." } },
    { "russia2", { L"A power plant in the snow by a small lake, forest around it. Good for attacking and holding.", L"Ein Kraftwerk im Schnee an einem kleinen See, rundum Wald. Gut zum Angreifen und Halten." } },
    { "russia3", { L"Night, snow and a quarry with steep edges beside the road. Whoever stands above has the advantage.", L"Nacht, Schnee und ein Steinbruch mit steilen Kanten an der Straße. Wer oben steht, ist im Vorteil." } },
    { "russia4", { L"A harbor for submarines in the snow, with docks and halls. Plenty of cover between the buildings.", L"Ein U-Boot-Hafen im Schnee mit Docks und Hallen. Viel Deckung zwischen den Gebäuden." } },
    { "seattle1", { L"The middle of the city around the tower, right by the water. High buildings, wide streets.", L"Die Innenstadt rund um den Turm, direkt am Wasser. Hohe Häuser, breite Straßen." } },
    { "seattle2", { L"Harbor, railway and the big stadium. Good for defending a landing place.", L"Hafen, Bahngleise und das große Stadion. Gut, um eine Anlegestelle zu verteidigen." } },
    { "seattle3", { L"A long bridge over the lake with houses and forest behind it. Good for convoys and road blocks.", L"Eine lange Brücke über den See, dahinter Wohnviertel und Wald. Gut für Konvois und Sperren." } },
    { "seattle4", { L"An island with forest and a few houses. Good for landings from the air.", L"Eine Insel mit Wald und wenigen Häusern. Gut für Landungen aus der Luft." } },
    { "usdesert1", { L"A missile base between low hills in the desert. Long views, hardly any cover.", L"Eine Raketenbasis zwischen flachen Hügeln in der Wüste. Weite Sicht, kaum Deckung." } },
    { "usdesert2", { L"An air base between red rocks in the desert. Good for ambushes in the valleys.", L"Ein Luftwaffenstützpunkt zwischen roten Felsen in der Wüste. Gut für Hinterhalte in den Tälern." } },
    { "usfarmland1", { L"Wide fields with farms. The best place for big tank battles.", L"Weite Felder mit Höfen. Der beste Ort für große Panzerschlachten." } },
    { "usfarmland2", { L"Burnt hills with old snow, a road runs through the valley. Dark, good for ambushes.", L"Verbrannte Hügel mit Schneeresten, durchs Tal führt eine Straße. Düster, gut für Hinterhalte." } },
    { "usfarmland3", { L"Hills, forest and a river bed. Good for ambushes along the road.", L"Hügel, Wald und ein Flussbett. Gut für Hinterhalte an der Straße." } },
    { "usfarmland4", { L"A highway through forest and fields. Good for convoys.", L"Eine Autobahn durch Wald und Felder. Gut für Konvois." } },
    { "usfarmland5", { L"Fields, farms and canals. The crossings are what matters.", L"Felder, Höfe und Wasserläufe. Auf die Übergänge kommt es an." } },
    { "ustown1", { L"A small town at a river in the woods. Quiet streets and little room.", L"Eine Kleinstadt an einem Fluss mitten im Wald. Ruhige Straßen und wenig Platz." } },
    { "ustown3", { L"A town in the snow between two rivers. Close fights between the houses.", L"Eine Kleinstadt im Schnee zwischen zwei Flüssen. Nahe Kämpfe zwischen den Häusern." } },
    { "ustown4", { L"A small town by the water. Good for holding a position.", L"Eine Kleinstadt am Wasser. Gut, um eine Stellung zu halten." } } };

static int MapList(int *ids)
{
    static const char *const k_first[] = { "seattle3", "seattle2", "seattle1", "seattle4", "ustown4", "ustown3", "ustown1", "usfarmland5", "newyork1", "europe4", "europe2",
        "norway1", "russia2", "russia4", "berlin1", "usfarmland1", "usfarmland3", "usfarmland4", "usfarmland2", "russia3" };
    int i, k, n = 0;
    for (k = 0; k <= N(k_first); k++)
        for (i = 0; i < Map_Count() && n < 64; i++) {
            const MapInfo *m = Map_Get(i);
            int j, first = 0;
            if (!m || !m->startable || !m->name[0] || !m->name[1])
                continue;
            if (k < N(k_first)) {
                if (!strcmp(m->folder, k_first[k]))
                    ids[n++] = i;
                continue;
            }
            for (j = 0; j < N(k_first); j++)
                first |= !strcmp(m->folder, k_first[j]);
            if (!first)
                ids[n++] = i;
        }
    return n;
}

static int MapPic(const char *folder)    /* the painting */
{
    int no = Art_MissionSmall(folder);
    return no ? no : Art_Overview(folder);
}

static struct { float m, lw, rx, rw; int cols; } s_pg;

static void PageGrid(void)
{
    s_pg.cols = s_vw >= 1700 ? 3 : 2;
    s_pg.m = s_vw >= 1900 ? (float)(int)((s_vw - 1776) / 2) : 40.0f;
    s_pg.lw = s_pg.cols * 282.0f + 8;
    s_pg.rx = s_pg.m + s_pg.lw + 42;
    s_pg.rw = s_vw - s_pg.m - s_pg.rx;
    if (s_pg.rw > 880)
        s_pg.rw = 880;
}

static const struct { const char *pic; Txt2 t, d, tip; } k_kn[NK_COUNT] = {
    { "SelectRole_Armor", { L"Hold a position", L"Stellung halten" }, { L"Stand firm until the time is up.", L"Halte durch, bis die Zeit um ist." },
      { L"The enemy attacks your zone several times. You win when it is still yours at the end.", L"Der Gegner greift deine Zone mehrmals an. Gehört sie dir am Ende noch, hast du gewonnen." } },
    { "OrderPalette_AttackGround", { L"Attack", L"Angreifen" }, { L"Take an enemy position.", L"Nimm eine Stellung des Gegners ein." },
      { L"The enemy has dug in at a zone. You drive him out and hold it.", L"Der Gegner hat sich an einer Zone verschanzt. Du vertreibst ihn und hältst sie." } },
    { "OrderPalette_EnterTransport", { L"Protect a convoy", L"Konvoi beschützen" }, { L"Bring allies safely to the other end.", L"Bring Freunde heil ans andere Ende." },
      { L"Allied vehicles cross the map on their own. You clear the way for them.", L"Befreundete Fahrzeuge fahren von selbst über die Karte. Du machst ihnen den Weg frei." } },
    { "OrderPalette_WP", { L"Raid", L"Überfall" }, { L"Destroy targets before help arrives.", L"Schalte Ziele aus, bevor Hilfe kommt." },
      { L"Several enemy groups stand around on the map. You destroy them one after the other.", L"Mehrere Gruppen des Gegners stehen auf der Karte. Du schaltest eine nach der anderen aus." } },
    { "OrderPalette_GroundSupport", { L"Survival", L"Überleben" }, { L"Waves that grow stronger.", L"Immer stärkere Wellen." },
      { L"Wave after wave attacks your zone. In the pauses you order new units.", L"Welle um Welle greift deine Zone an. In den Pausen bestellst du neue Einheiten." } },
    { "OrderPalette_Repair", { L"Empty map", L"Leere Karte" }, { L"You build everything yourself.", L"Du baust alles selbst." },
      { L"There is only your start. The steps at the top show you what comes next.", L"Nur dein Start ist da. Die Schritte oben zeigen dir, was als Nächstes kommt." } } };

static const wchar_t *MapText(const char *folder)
{
    int i;
    for (i = 0; i < N(k_mapText); i++)
        if (!strcmp(k_mapText[i].map, folder))
            return k_mapText[i].t[g_de];
    return TR(L"Here your mission takes place.", L"Hier spielt deine Mission.");
}

#define NP_ROWS 5
static void PageNew(void)
{
    static Txt2 k_len[3] = { { L"Short", L"Kurz" }, { L"Medium", L"Mittel" }, { L"Long", L"Lang" } };
    int ids[64], n = MapList(ids), i, lines, c = s_pg.cols;
    const MapInfo *m = Map_Get(s_new.map);
    const WmPlace *pl = m ? Wm_Place(m->folder) : NULL;
    const wchar_t *tx[3];
    float x = s_pg.m, rx = s_pg.rx, rw = s_pg.rw, w3, cw;
    lines = (n + c - 1) / c;
    Wk_Text(WF_SUB, -1, x, 191, s_pg.lw, WK_RUST, TR(L"1. Where does it take place?", L"1. Wo soll sie spielen?"));
    s_new.top = Clamp(s_new.top, 0, lines > NP_ROWS ? lines - NP_ROWS : 0);
    for (i = 0; i < NP_ROWS * c; i++) {
        int k = s_new.top * c + i, hit, on;
        float tx0 = x + (i % c) * 282.0f, ty = 216 + (i / c) * 150.0f, g;
        if (k >= n)
            break;
        hit = H(C_NMAP, ids[k]);
        on = ids[k] == s_new.map;
        g = Wk_Glow(hit);
        Wk_Img(MapPic(Map_Get(ids[k])->folder), tx0, ty, 272, 138, 0.5f, 0.5f, on ? 0xFFFFFFFF : g > 0.4f ? 0xFFDCDCDC : 0xFFB2B2B2);
        Wk_Ramp(tx0, ty + 88, 272, 50, WR_DOWN, 0xDD000000);
        Wk_TextS(WF_TXT, -1, tx0 + 12, ty + 121, 250, WK_WHITE, Map_Get(ids[k])->name[g_de]);
        if (on) {
            Wk_Box(tx0 - 1, ty - 1, 274, 140, WK_WHITE);
            Wk_Box(tx0, ty, 272, 138, WK_WHITE);
            Wk_Box(tx0 + 1, ty + 1, 270, 136, WK_WHITE);
        } else
            Wk_Box(tx0, ty, 272, 138, g > 0.4f ? WK_WHITE : 0xFF77746F);
        Wk_Hit(tx0, ty, 272, 138, hit);
    }
    s_sc[SC_MAPS].top = s_new.top;
    ScrollBar(SC_MAPS, x + s_pg.lw - 8, 216, NP_ROWS * 150.0f - 12, lines, NP_ROWS);
    /* the chosen one */
    Wk_Text(WF_SUB, -1, rx, 191, rw, WK_RUST, TR(L"Your map", L"Deine Karte"));
    Wk_Plate(rx, 216, rw, 222, WK_PLATE);
    if (m) {
        float a = m->sizeX > m->sizeZ ? m->sizeX : m->sizeZ;
        int west = pl ? pl->west : 1;
        Wk_Img(Art_Overview(m->folder), rx + 18, 234, 186, 186, 0.5f, 0.5f, 0xFFFFFFFF);
        Wk_Box(rx + 18, 234, 186, 186, 0xFFAAAAAA);
        Wk_Text(WF_TITLE, -1, rx + 228, 261, rw - 246, WK_WHITE, m->name[g_de]);
        Wk_Para(WF_VAL, rx + 228, 298, rw - 250, 27, 3, 0xFFD9D6D1, MapText(m->folder));
        Wk_Text(WF_TXT, -1, rx + 228, 406, rw - 246, K_SUB, F(TR(L"Size: %s \xB7 Sides: %s against Soviets", L"Größe: %s \xB7 Seiten: %s gegen Sowjets"),
                a < 1250 ? TR(L"small", L"klein") : a < 1380 ? TR(L"medium", L"mittel") : TR(L"big", L"groß"), k_team[west][g_de]));
    }
    /* what it is about */
    Wk_Text(WF_SUB, -1, rx, 473, rw, WK_RUST, TR(L"2. What is it about?", L"2. Worum geht es?"));
    cw = (float)(int)((rw - 10) / 2);
    for (i = 0; i < NK_COUNT; i++) {
        float tx0 = rx + (i & 1) * (cw + 10), ty = 496 + (i / 2) * 98.0f;
        int on = s_new.kind == i, hit = H(C_NKIND, i);
        Tile(tx0, ty, cw, 88, on, hit);
        Wk_Icon(k_kn[i].pic, tx0 + 40, ty + 44, 40, WK_WHITE);
        Wk_Text(WF_ROW, -1, tx0 + 80, ty + 31, cw - 90, WK_WHITE, k_kn[i].t[g_de]);
        Wk_Text(WF_KEY, -1, tx0 + 80, ty + 58, cw - 90, on ? 0xFFF3DDD2 : 0xFFBDB9B4, k_kn[i].d[g_de]);
    }
    w3 = (float)(int)((rw - 40) / 3);
    Wk_Text(WF_KEY, -1, rx, 822, w3, WK_GREY, TR(L"You play", L"Du spielst"));
    Wk_Text(WF_KEY, -1, rx + w3 + 20, 822, w3, WK_GREY, TR(L"Difficulty", L"Schwierigkeit"));
    Wk_Text(WF_KEY, -1, rx + 2 * w3 + 40, 822, w3, s_new.kind == NK_EMPTY ? 0xFF77746F : WK_GREY, TR(L"Length", L"Dauer"));
    tx[0] = k_team[pl ? pl->west : 1][g_de];
    tx[1] = TR(L"Soviets", L"Sowjets");
    Wk_Seg(rx, 840, w3, 42, 2, tx, s_new.sov, H(C_NSIDE, 0), 0);
    tx[0] = TR(L"Easy", L"Leicht");
    tx[1] = TR(L"Normal", L"Mittel");
    tx[2] = TR(L"Hard", L"Schwer");
    Wk_Seg(rx + w3 + 20, 840, w3, 42, 3, tx, s_new.diff, H(C_NDIFF, 0), 0);
    for (i = 0; i < 3; i++)
        tx[i] = k_len[i][g_de];
    Wk_Seg(rx + 2 * w3 + 40, 840, w3, 42, 3, tx, s_new.kind == NK_EMPTY ? -1 : s_new.len, H(C_NLEN, 0), s_new.kind == NK_EMPTY ? 7 : 0);
    cw = rw < 860 ? 340.0f : 432.0f;
    Wk_Para(WF_TXT, rx, LoseRun() ? 924.0f : 932.0f, rw - cw - 24, 24, 3, LoseRun() ? WK_RED : K_SUB, LoseRun() ? LoseRun() : s_new.kind == NK_EMPTY
            ? TR(L"Only your start is there. You add the rest.", L"Nur dein Start ist da. Den Rest stellst du auf.")
            : TR(L"Everything is set up and can be played at once. Then change whatever you like.", L"Alles wird fertig aufgestellt und ist sofort spielbar. Danach änderst du, was du willst."));
    Wk_Button(rx + rw - cw, 906, cw, 72, m ? WB_MAIN : WB_NA, NULL, Armed(H(C_NGO, 0)) ? TR(L"Really start over?", L"Wirklich neu anfangen?") : TR(L"Build the mission", L"Mission bauen"), H(C_NGO, 0));
}

static int PageRows(void) { return Clamp((int)((s_vh - 216 - 118) / 86), 4, 20); }

static void PageOpen(void)
{
    int i, own = 0, n = s_nfiles, rows = PageRows(), shown = 0;
    float x = s_pg.m, w = s_vw - 2 * s_pg.m, bx;
    if (w > 1776) {
        x = (s_vw - 1776) / 2;
        w = 1776;
    }
    for (i = 0; i < n; i++)
        own += !s_example[i];
    Wk_Text(WF_SUB, -1, x, 191, w, WK_RUST, own ? F(own == 1 ? TR(L"%d mission of yours, and examples to play and change", L"%d eigene Mission, dazu Beispiele zum Spielen und Umbauen")
                                                              : TR(L"%d missions of yours, and examples to play and change", L"%d eigene Missionen, dazu Beispiele zum Spielen und Umbauen"), own)
                                                : TR(L"Nothing saved yet. Here are examples to play and change.", L"Noch nichts gespeichert. Hier sind Beispiele zum Spielen und Umbauen."));
    s_openTop = Clamp(s_openTop, 0, n > rows ? n - rows : 0);
    for (i = s_openTop; i < n && shown < rows; i++, shown++) {
        int f = s_fileOrder[i], ren = s_renFile[0] && f < n && !s_example[f] && !lstrcmpiW(s_renFile, s_files[f]), mi;
        float ry = 216 + shown * 86.0f, tw, bw;
        const wchar_t *t;
        if (f >= n)
            continue;
        mi = s_meta[f].state == 1 ? Map_Find(s_meta[f].map) : -1;
        Wk_Fill(x, ry, w - 22, 78, 0xCF0B0B0C);
        Wk_Box(x, ry, w - 22, 78, K_TEDGE);
        if (mi >= 0)
            Wk_Img(MapPic(s_meta[f].map), x + 1, ry + 1, 150, 76, 0.5f, 0.5f, 0xFFFFFFFF);
        else
            Wk_Fill(x + 1, ry + 1, 150, 76, 0xFF17171A);
        if (ren) {
            TextField(x + 170, ry + 18, w * 0.36f, 42, TF_FILE, s_files[f], L"");
            bx = x + 170 + w * 0.36f + 12;
            bx += Wk_Button(bx, ry + 18, 0, 42, WB_RUST, NULL, TR(L"Done", L"Fertig"), H(C_OREN, f)) + 8;
            Wk_Text(WF_SMALL, -1, bx + 8, ry + 39, x + w - 30 - bx, K_SUB, TR(L"Type the new name and press Enter.", L"Tippe den neuen Namen und drück Enter."));
            continue;
        }
        bx = x + w - 22 - 14;
        if (!s_example[f]) {
            t = Armed(H(C_ODEL, f)) ? TR(L"Really?", L"Wirklich?") : TR(L"Delete", L"Löschen");
            bw = (float)(int)(Ui_TextW(WF_KEY, TR(L"Really?", L"Wirklich?")) + 30);
            Wk_Button(bx -= bw, ry + 20, bw, 38, Armed(H(C_ODEL, f)) ? WB_ARMED : WB_STILL, NULL, t, H(C_ODEL, f));
            t = TR(L"Copy", L"Verdoppeln");
            bw = (float)(int)(Ui_TextW(WF_KEY, t) + 30);
            Wk_Button(bx -= bw + 8, ry + 20, bw, 38, WB_STILL, NULL, t, H(C_ODUP, f));
            t = TR(L"Rename", L"Umbenennen");
            bw = (float)(int)(Ui_TextW(WF_KEY, t) + 30);
            Wk_Button(bx -= bw + 8, ry + 20, bw, 38, WB_STILL, NULL, t, H(C_OREN, f));
            bx -= 8;
        }
        t = TR(L"Play", L"Spielen");
        bw = (float)(int)(Ui_TextW(WF_KEY, t) + 34);
        Wk_Button(bx -= bw, ry + 20, bw, 38, WB_STILL, NULL, t, H(C_OPLAY, f));
        t = Armed(H(C_OEDIT, f)) ? TR(L"Really?", L"Wirklich?") : TR(L"Edit", L"Bearbeiten");
        bw = (float)(int)(Ui_TextW(WF_KEY, TR(L"Edit", L"Bearbeiten")) + 34);
        Wk_Button(bx -= bw + 8, ry + 20, bw, 38, Armed(H(C_OEDIT, f)) ? WB_ARMED : WB_RUST, NULL, t, H(C_OEDIT, f));
        tw = bx - (x + 172) - 16;
        Wk_Text(WF_ROW, -1, x + 172, ry + 28, tw, WK_WHITE, s_files[f]);
        t = s_meta[f].state == 2 ? TR(L"cannot be read", L"lässt sich nicht lesen") : mi < 0 ? L"" :
            F(L"%s \xB7 %s", Map_Get(mi)->name[g_de], s_meta[f].surv ? TR(L"survival", L"Überleben") : TR(L"mission", L"Mission"));
        if (s_example[f] || (s_have && !lstrcmpiW(s_files[f], s_file))) {
            const wchar_t *z = s_example[f] ? TR(L"Example", L"Beispiel") : TR(L"is open now", L"ist gerade offen");
            Wk_Text(WF_SMALL, -1, x + 172, ry + 54, tw, s_example[f] ? WK_RUST : WK_LIME, z);
            bw = Ui_TextW(WF_SMALL, z) + 12;
        } else
            bw = 0;
        if (tw - bw > 20)
            Wk_Text(WF_SMALL, -1, x + 172 + bw, ry + 54, tw - bw, s_meta[f].state == 2 ? WK_RED : K_SUB, t);
    }
    s_sc[SC_FILES].top = s_openTop;
    ScrollBar(SC_FILES, x + w - 8, 216, rows * 86.0f - 8, n, rows);
    Wk_Button(x, 216 + rows * 86.0f + 6, 0, 38, WB_STILL, NULL, TR(L"Open the folder", L"Missionsordner öffnen"), H(C_FOLDER, 0));
}

static const wchar_t *LostText(int n)
{
    return n == 1 ? TR(L"One part of this mission is invalid or too much and was left out.", L"Ein Teil dieser Mission ist ungültig oder zu viel und wurde weggelassen.")
                  : F(TR(L"%d parts of this mission are invalid or too much and were left out.", L"%d Teile dieser Mission sind ungültig oder zu viel und wurden weggelassen."), n);
}

static void PageCode(void)
{
    static Txt2 k_s[3] = { { L"A friend sends you a code that begins with WIC1.", L"Ein Freund schickt dir einen Code, der mit WIC1 anfängt." },
        { L"Select the whole code there and copy it with Ctrl+C.", L"Markier dort den ganzen Code und kopier ihn mit Strg+C." },
        { L"Come back here and press the button or Ctrl+V.", L"Komm hierher zurück und drück den Knopf oder Strg+V." } };
    float x = s_pg.m, w = s_pg.lw, rx = s_pg.rx, rw = s_pg.rw, y = 216;
    int i, ok = s_imp.state == 1, any = s_imp.state == 1 || s_imp.state == 2, mi = any ? Map_Find(s_imp.m.map) : -1;
    Wk_Text(WF_SUB, -1, x, 191, w, WK_RUST, TR(L"This is how it works", L"So geht es"));
    Wk_Plate(x, y, w, 330, WK_PLATE);
    for (i = 0; i < 3; i++) {
        Wk_Fill(x + 22, y + 26 + i * 62.0f, 34, 34, 0xFF5A2413);
        Wk_Box(x + 22, y + 26 + i * 62.0f, 34, 34, WK_RUST);
        Wk_Text(WF_TXT, 0, x + 22, y + 43 + i * 62.0f, 34, WK_WHITE, F(L"%d", i + 1));
        Wk_Para(WF_TXT, x + 74, y + (Ui_TextW(WF_TXT, k_s[i][g_de]) > w - 100 ? 32 : 43) + i * 62.0f, w - 96, 23, 2, WK_TEXT, k_s[i][g_de]);
    }
    i = (int)Wk_Button(x + 22, y + 226, 0, 52, any ? WB_STILL : WB_MAIN, NULL, TR(L"Paste the code", L"Code einfügen"), H(C_PASTE, 0));
    if (i + 260 < w)
        Wk_Button(x + 34 + i, y + 231, 0, 42, WB_STILL, NULL, TR(L"Open the folder", L"Missionsordner öffnen"), H(C_FOLDER, 0));
    Wk_Text(WF_SMALL, -1, x + 22, y + 304, w - 44, K_SUB, TR(L"If you got a file instead, put it into the missions folder.", L"Hast du eine Datei bekommen, leg sie in den Missionsordner."));
    Wk_Text(WF_SUB, -1, rx, 191, rw, WK_RUST, TR(L"Your friend's mission", L"Die Mission deines Freundes"));
    Wk_Plate(rx, y, rw, any ? 520.0f : 330.0f, WK_PLATE);
    if (!any) {
        if (s_imp.state == 3)
            Wk_Para(WF_TXT, rx + 24, y + 44, rw - 48, 25, 6, WK_RED, s_imp.why);
        else
            Wk_Para(WF_TXT, rx + 24, y + 44, rw - 48, 25, 6, WK_GREY, TR(L"Once you have pasted a code, you see here what it contains. Nothing starts on its own.",
                    L"Sobald du einen Code eingefügt hast, siehst du hier, was drin ist. Nichts startet von selbst."));
        return;
    }
    if (mi >= 0)
        Wk_Img(MapPic(s_imp.m.map), rx + 2, y + 2, rw - 4, 190, 0.5f, 0.4f, 0xFFC8C8C8);
    Wk_Ramp(rx + 2, y + 92, rw - 4, 100, WR_DOWN, 0xEE000000);
    Wk_TextS(WF_TITLE, -1, rx + 24, y + 162, rw - 48, WK_WHITE, Name(s_imp.m.name));
    Wk_Para(WF_KEY, rx + 24, y + 220, rw - 48, 22, 2, K_SUB, s_imp.line);
    Wk_Para(WF_TXT, rx + 24, y + 276, rw - 48, 24, 4, WK_TEXT, W8(s_imp.m.text));
    Glyph_(ok && !s_imp.lost ? IC_CHECK : IC_INFO, WZ_MARK, rx + 34, y + 388, ok && !s_imp.lost ? WK_LIME : WK_GOLD);
    Wk_Para(WF_KEY, rx + 54, y + 388, rw - 78, 22, 3, ok && !s_imp.lost ? WK_LIME : WK_GOLD, ok && s_imp.lost
            ? F(L"%s %s", LostText(s_imp.lost), TR(L"The rest is only data, no program.", L"Der Rest enthält nur Daten, kein Programm.")) : ok
            ? TR(L"Checked: fits your version and contains no program, only data.", L"Geprüft: passt zu deiner Version und enthält kein Programm, nur Daten.") : s_imp.why);
    y += 452;
    rx += 24;
    if (ok)
        rx += Ibtn(rx, y, 0, 44, WB_MAIN, IC_PLAY, TR(L"Play", L"Spielen"), H(C_IPLAY, 0)) + 10;
    rx += Wk_Button(rx, y, 0, 44, WB_RUST, NULL, TR(L"Keep", L"Behalten"), H(C_IKEEP, 0)) + 10;
    rx += Wk_Button(rx, y, 0, 44, Armed(H(C_IEDIT, 0)) ? WB_ARMED : WB_STILL, NULL, Armed(H(C_IEDIT, 0)) ? TR(L"Really?", L"Wirklich?") : TR(L"Edit", L"Bearbeiten"), H(C_IEDIT, 0)) + 10;
    Wk_Button(rx, y, 0, 44, WB_STILL, NULL, TR(L"Discard", L"Verwerfen"), H(C_IDROP, 0));
}

/* one line at the bottom */
static void PageStripe(void)
{
    float x = s_pg.m, w = s_vw - 2 * s_pg.m, y = s_vh - 82, bw, r;
    const wchar_t *t, *b;
    if (!s_draft.have && !s_have)
        return;
    if (w > 1776) {
        x = (s_vw - 1776) / 2;
        w = 1776;
    }
    r = x + w - 10;
    Wk_Hit(x, y, w, 58, WSH_PANEL);
    Wk_Fill(x, y, w, 58, 0xEE0B0B0C);
    Wk_Box(x, y, w, 58, s_draft.have ? WK_GOLD : K_TEDGE);
    Wk_Fill(x, y, 5, 58, s_draft.have ? WK_GOLD : WK_LIME);
    if (s_draft.have) {
        b = TR(L"Discard", L"Verwerfen");
        bw = (float)(int)(Ui_TextW(WF_KEY, b) + 34);
        Wk_Button(r -= bw, y + 10, bw, 38, Armed(H(C_DRAFTX, 0)) ? WB_ARMED : WB_STILL, NULL, Armed(H(C_DRAFTX, 0)) ? TR(L"Really?", L"Wirklich?") : b, H(C_DRAFTX, 0));
        b = TR(L"Restore", L"Wiederherstellen");
        bw = (float)(int)(Ui_TextW(WF_KEY, b) + 34);
        Wk_Button(r -= bw + 8, y + 10, bw, 38, WB_MAIN, NULL, b, H(C_DRAFT, 0));
        t = F(TR(L"Restore the draft of %s? \"%s\" was not saved when the game ended.", L"Entwurf von %s wiederherstellen? „%s“ war nicht gespeichert, als das Spiel endete."), s_draft.when, s_draft.name);
    } else {
        b = TR(L"Go on building", L"Weiterbauen");
        bw = (float)(int)(Ui_TextW(WF_KEY, b) + 34);
        Wk_Button(r -= bw, y + 10, bw, 38, WB_RUST, NULL, b, H(C_GOON, 0));
        t = F(Dirty() ? TR(L"\"%s\" is open and not saved yet.", L"„%s“ ist offen und noch nicht gespeichert.") : TR(L"\"%s\" is open.", L"„%s“ ist offen."), Name(s_m.name));
    }
    Long(WF_TXT, x + 24, y + 29, r - x - 40, WK_WHITE, t);
}

static void PageBuild(void)
{
    static Txt2 k_h[3] = { { L"New mission", L"Neue Mission" }, { L"Your missions", L"Deine Missionen" }, { L"Paste a code", L"Code einfügen" } };
    const MapInfo *m = Map_Get(s_new.map);
    const wchar_t *tx[3];
    wchar_t up[64];
    float w;
    int i;
    PageGrid();
    if (s_win == XW_NEW && m) {
        Wk_Back(Art_Mission(m->folder), 0.5f, 0.5f, 0xFFFFFFFF);
        Wk_Fill(0, 0, s_vw, s_vh, 0x70000000);
        Wk_Ramp(0, 0, s_vw * 0.8f, s_vh, WR_LEFT, 0xD0000000);
        Wk_Ramp(0, s_vh * 0.4f, s_vw, s_vh * 0.6f, WR_DOWN, 0xB0000000);
    } else
        Wk_Back(0, 0.5f, 0.5f, 0);
    Wk_Upper(up, N(up), k_h[Clamp(s_win - XW_NEW, 0, 2)][g_de]);
    Wk_TextS(WF_HEAD, -1, s_pg.m, 131, 0, WK_WHITE, up);
    for (i = 0; i < 3; i++)
        tx[i] = k_h[i][g_de];
    w = s_pg.rw < 620 ? s_pg.rw : 620;
    Wk_Seg(s_vw - s_pg.m - w, 108, w, 44, 3, tx, s_win - XW_NEW, H(C_PAGE, XW_NEW), 0);
    if (s_win == XW_OPEN)
        PageOpen();
    else if (s_win == XW_CODE)
        PageCode();
    else
        PageNew();
    PageStripe();
    if (s_ed != ED_ON) {
        Wk_Head(WTAB_EDITOR, TR(L"Back", L"Zurück"), TR(L"Esc", L"Esc"));
        return;
    }
    Wk_Hit(0, 0, s_vw, WK_HEADH, WSH_PANEL);
    Wk_Grad(0, 0, s_vw, WK_HEADH, WG_HEAD, 0.95f);
    Wk_Rule(0, WK_HEADH - 2, s_vw);
    Wk_Text(WF_SUB, -1, s_pg.m, 32, 0, WK_WHITE, TR(L"Mission editor", L"Missionseditor"));
    w = Wk_Key(0, -200, TR(L"Esc", L"Esc"));
    Wk_Text(WF_TXT, 1, s_vw - 340, 32, 300 - w, Wk_Hot(H(C_WX, 0)) ? WK_WHITE : WK_GREY, TR(L"Back to the map", L"Zurück zur Karte"));
    Wk_Key(s_vw - 32 - w, 32, TR(L"Esc", L"Esc"));
    Wk_Hit(s_vw - 320, 0, 320, WK_HEADH - 2, H(C_WX, 0));
}
