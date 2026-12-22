/* part of editor.c: tooltips */
typedef struct Tip { const wchar_t *t, *d, *h; } Tip;
static const wchar_t *Hn(int two)
{
    return two ? TR(L"First click the start, then the end.", L"Erst den Start anklicken, dann das Ende.") : TR(L"Click the place on the map. Right click: stop.", L"Klick auf die Stelle auf der Karte. Rechtsklick: aufhören.");
}

static void BlockTip(int b, Tip *o)
{
    const wchar_t *who = s_side == WS_ENEMY ? TR(L"the enemy", L"der Gegner") : TR(L"a friend", L"ein Freund");
    (void)who;
    o->t = k_bl[b].t[g_de];
    o->h = Hn(0);
    switch (b) {
    case BL_AMBUSH:
        o->d = s_side == WS_ENEMY ? TR(L"Troops wait quietly in this place and attack as soon as you come near.", L"Eine Truppe wartet still an dieser Stelle und greift an, sobald du in die Nähe kommst.")
                                  : TR(L"Troops wait quietly in this place and attack as soon as an enemy comes near.", L"Eine Truppe wartet still an dieser Stelle und greift an, sobald ein Gegner in die Nähe kommt.");
        break;
    case BL_PARA:
        o->d = F(TR(L"Infantry jumps out of a plane over this place, at %s. You change the time in the timeline.", L"Infanterie springt über dieser Stelle ab, und zwar bei %s. Die Zeit änderst du im Zeitplan."), Clock(s_time >= 1 ? (int)s_time : 120));
        break;
    case BL_PATROL:
        o->d = TR(L"Four tanks drive back and forth between two places and attack what they see.", L"Vier Panzer fahren zwischen zwei Punkten hin und her und greifen an, was sie sehen.");
        o->h = Hn(1);
        break;
    case BL_AIR:
        o->d = F(TR(L"Planes hit this place at %s, with a warning for the player.", L"Flugzeuge treffen diese Stelle bei %s, mit einer Warnung für den Spieler."), Clock(s_time >= 1 ? (int)s_time : 120));
        break;
    case BL_ZONE:
        o->d = TR(L"A round area. You need it for goals and events: hold it, reach it, or lose it.", L"Ein runder Bereich. Du brauchst ihn für Ziele und Ereignisse: halten, erreichen oder verlieren.");
        break;
    case BL_DROP:
        o->d = TR(L"Units you order in the mission land here.", L"Hier landen die Einheiten, die du in der Mission bestellst.");
        break;
    case BL_MSG:
        o->d = F(TR(L"A text appears for the player, at %s. You type it on the right.", L"Der Spieler bekommt einen Text zu lesen, und zwar bei %s. Du tippst ihn rechts ein."), Clock(s_time >= 1 ? (int)s_time : 120));
        o->h = TR(L"Click here, then type the text.", L"Anklicken, dann den Text tippen.");
        break;
    default:
        o->d = TR(L"The enemies of every wave start here. You can set several of these places.", L"Hier starten die Gegner jeder Welle. Du kannst mehrere solche Stellen setzen.");
        break;
    }
}

static void PresetTip(int side, int k, Tip *o)
{
    static WmGroup t;
    t.side = side;
    FillPreset(&t, k, 100);
    o->t = k_pre[k].t[g_de];
    o->d = side == WS_PLAYER ? F(TR(L"%s for you. You command them in the mission.", L"%s für dich. Du steuerst sie in der Mission."), UnitsText(&t))
         : side == WS_ALLY ? F(TR(L"%s that fight on your side on their own.", L"%s, die von selbst auf deiner Seite kämpfen."), UnitsText(&t))
                           : F(TR(L"%s of the enemy. On the right you say what they do.", L"%s des Gegners. Rechts legst du fest, was sie tun."), UnitsText(&t));
    o->h = Hn(0);
}

static Txt2 k_mvTip[MV_COUNT] = { { L"With these points you order units at the start.", L"Damit bestellst du am Anfang Einheiten." }, { L"This many points are added every minute.", L"So viele Punkte kommen jede Minute dazu." },
    { L"With these points you call artillery and planes.", L"Damit rufst du Artillerie und Flugzeuge." }, { L"After the last wave you have won. Endless goes on until you lose.", L"Nach der letzten Welle hast du gewonnen. Endlos geht weiter, bis du verlierst." },
    { L"How many enemies come in the first wave.", L"Wie viele Gegner in der ersten Welle kommen." }, { L"How much stronger each wave is than the one before.", L"Um so viel ist jede Welle stärker als die davor." },
    { L"Time to repair and order units before the next wave.", L"Zeit zum Reparieren und Bestellen, bevor die nächste Welle kommt." } };

static int TipOf(int hit, Tip *o)        /* 0 = nothing to say */
{
    int c = hit >> 16, a = hit & 0xFFFF, type, opt;
    const WmGroup *g;
    const WmTrigger *t;
    const wchar_t *pm = L"";
    memset(o, 0, sizeof(*o));
    o->h = L"";
#define TIP(ten, tde, den, dde, hen, hde) o->t = TR(ten, tde); o->d = TR(den, dde); o->h = TR(hen, hde); break
    switch (c) {
    case C_NAME:   TIP(L"Name of the mission", L"Name der Mission", L"The mission is saved under this name.", L"Unter diesem Namen wird sie gespeichert.", L"Click it to change name, side, points and difficulty.", L"Anklicken: Name, Seite, Punkte und Schwierigkeit ändern.");
    case C_STATUS: TIP(L"State of the mission", L"Stand der Mission", L"Shows if the mission can be played and if it is saved.", L"Zeigt, ob die Mission spielbar und ob sie gespeichert ist.", L"Click it to see what is missing, or to save.", L"Anklicken: zeigt, was fehlt, oder speichert.");
    case C_UNDO:
        o->t = TR(L"Undo", L"Rückgängig");
        o->d = s_undoN ? F(TR(L"Undoes your last change: %s.", L"Nimmt deine letzte Änderung zurück: %s."), UndoName()) : TR(L"There is nothing to undo yet.", L"Es gibt noch nichts zurückzunehmen.");
        o->h = TR(L"Faster: Ctrl+Z", L"Schneller: Strg+Z");
        break;
    case C_REDO:
        o->t = TR(L"Redo", L"Wiederholen");
        o->d = !s_redoN ? TR(L"There is nothing to redo. After \"Undo\" you can bring the change back here.", L"Es gibt nichts zu wiederholen. Nach „Rückgängig“ holst du die Änderung hier zurück.") : F(TR(L"Brings back the change you undid: %s.", L"Macht die zurückgenommene Änderung wieder: %s."), RedoName());
        break;
    case C_STEP:
        o->t = F(L"%d. %s", a + 1, StepText(a & 3)[g_de]);
        o->d = a == 0 ? TR(L"Units you command from the start.", L"Einheiten, die du von Anfang an steuerst.") : a == 1 ? TR(L"Who you fight against.", L"Gegen wen du kämpfst.")
             : a == 2 ? TR(L"When you have won and when you have lost.", L"Wann du gewonnen und wann du verloren hast.") : TR(L"Try the mission in the game and come back here.", L"Die Mission im Spiel ausprobieren und hierher zurückkommen.");
        o->h = StepDone(a & 3) ? TR(L"Done. Click it to look at it again.", L"Erledigt. Anklicken, um es nochmal anzusehen.") : TR(L"Click it, the editor shows you where.", L"Anklicken, der Editor zeigt dir, wo.");
        break;
    case C_MENU:
        if (a)
            return 0;
        TIP(L"Mission", L"Mission", L"New, open, save, settings, play with a friend and leave.", L"Neu, öffnen, speichern, einstellen, zu zweit spielen und verlassen.", L"Click it to open the list.", L"Anklicken öffnet die Liste.");
    case C_SHARE:  TIP(L"Share", L"Teilen", L"Turns the mission into a code for your friends.", L"Macht aus der Mission einen Code für deine Freunde.", L"Click it, then \"Copy the code\".", L"Anklicken, dann „Code kopieren“.");
    case C_TEST:   TIP(L"Test", L"Testen", L"Starts the mission on this map. Your work is saved first.", L"Startet die Mission auf dieser Karte. Deine Arbeit wird vorher gesichert.", L"Afterwards \"Back to the editor\" brings you back.", L"Danach bringt dich „Zurück zum Editor“ wieder her.");
    case C_SIDETAB:
        o->t = k_side[a % 3][g_de];
        o->d = a == WS_ENEMY ? TR(L"Troops the computer sends against you.", L"Truppen, die der Computer gegen dich schickt.") : a == WS_ALLY ? TR(L"Troops the computer commands on your side.", L"Truppen, die der Computer auf deiner Seite steuert.")
                                                                                           : TR(L"Your own units, zones and messages.", L"Deine eigenen Einheiten, Zonen und Nachrichten.");
        o->h = TR(L"Click it, then choose a troop below.", L"Anklicken, dann unten eine Truppe wählen.");
        break;
    case C_TILE:   PresetTip(s_side, a < NPRE ? a : 0, o); break;
    case C_BLOCK:  BlockTip(a < BL_COUNT ? a : 0, o); break;
    case C_TAB:
        o->t = a == TB_PLAN ? TR(L"Timeline", L"Zeitplan") : a == TB_WHEN ? TR(L"When \x2026 then \x2026", L"Wenn \x2026 dann \x2026") : a == TB_END ? TR(L"Victory and defeat", L"Sieg und Niederlage") : TR(L"Check", L"Prüfen");
        o->d = a == TB_PLAN ? TR(L"Shows what comes when, and lets you see it on the map.", L"Zeigt, was wann kommt, und lässt es dich auf der Karte ansehen.") : a == TB_WHEN ? TR(L"All events: when something happens, then something else follows.", L"Alle Ereignisse: Wenn etwas passiert, dann folgt etwas anderes.")
             : a == TB_END ? TR(L"Here you say when the mission is won or lost.", L"Hier legst du fest, wann die Mission gewonnen oder verloren ist.") : TR(L"Shows what is still missing and brings you to the place.", L"Zeigt, was noch fehlt, und bringt dich zu der Stelle.");
        break;
    case C_NEXT:   TIP(L"Next step", L"Nächster Schritt", L"The editor shows you where to go on.", L"Der Editor zeigt dir, wo es weitergeht.", L"", L"");
    case C_CARDX:  TIP(L"Close", L"Schließen", L"Closes this panel. Nothing is lost.", L"Schließt diese Seite. Es geht nichts verloren.", L"", L"");
    case C_MORE:   TIP(L"More settings", L"Mehr Einstellungen", L"Side, way of fighting and arrival by parachute.", L"Seite, Kampfweise und Ankunft mit dem Fallschirm.", L"", L"");
    case C_TXT:    TIP(L"Text", L"Text", L"Here you can type.", L"Hier kannst du tippen.", L"Click it, type, then Enter.", L"Anklicken, tippen, dann Enter.");
    case C_UMIN:   TIP(L"One less", L"Eine weniger", L"Takes one unit away. At zero the line disappears.", L"Nimmt eine Einheit weg. Bei null verschwindet die Zeile.", L"", L"");
    case C_UPLUS:  TIP(L"One more", L"Eine mehr", L"Adds one unit of this kind.", L"Stellt eine Einheit dieser Art dazu.", L"", L"");
    case C_USEL:
        if (a == 99) {
            TIP(L"Add a unit", L"Einheit dazu", L"Adds another kind of unit to this group.", L"Stellt eine andere Art von Einheit in diese Gruppe.", L"Click it, then choose from the list.", L"Anklicken, dann aus der Liste wählen.");
        }
        TIP(L"Other unit", L"Andere Einheit", L"Exchanges this unit for another one.", L"Tauscht diese Einheit gegen eine andere.", L"Click it, then choose from the list.", L"Anklicken, dann aus der Liste wählen.");
    case C_NAT:    TIP(L"Nation", L"Land", L"Shows the units of this nation.", L"Zeigt die Einheiten dieses Landes.", L"", L"");
    case C_TAKE: {
        int n = 0;
        const WmUnitType *all = Wm_UnitTypes(&n);
        if (!all || a >= n)
            return 0;
        o->t = all[a].name[g_de];
        o->d = F(TR(L"Costs %d points in the game.", L"Kostet im Spiel %d Punkte."), all[a].cost);
        o->h = TR(L"Click it to take it.", L"Anklicken nimmt sie.");
        break;
    }
    case C_WHEN:
        o->t = a == 0 ? TR(L"There at once", L"Gleich da") : a == 1 ? TR(L"After a time", L"Nach einer Zeit") : TR(L"When \x2026", L"Wenn \x2026");
        o->d = a == 0 ? TR(L"The group stands there from the beginning.", L"Die Gruppe steht von Anfang an da.") : a == 1 ? TR(L"It happens at a time you choose. In the timeline you can drag it.", L"Es passiert zu einer Zeit, die du wählst. Im Zeitplan kannst du sie verschieben.")
                                                                                     : TR(L"It waits until something happens, for example until you reach a zone.", L"Es wartet, bis etwas passiert, zum Beispiel bis du eine Zone erreichst.");
        break;
    case C_ORDER:
        a = a < WO_COUNT ? a : 0;
        g = Gr(s_selId);
        o->t = k_ordShort[a][g_de];
        o->d = OrderDesc(a, s_sel == SL_GROUP && g ? g->side : WS_ENEMY);
        o->h = a == WO_ATTACK || a == WO_PATROL ? TR(L"Click it, then \"show\" and the place on the map.", L"Anklicken, dann „zeigen“ und die Stelle auf der Karte.") : L"";
        break;
    case C_BEH:    o->t = k_behave[a % WB_COUNT][g_de]; o->d = k_behaveDesc[a % WB_COUNT][g_de]; break;
    case C_ARR:
        o->t = k_arrive[a & 1][g_de];
        o->d = a ? TR(L"Planes drop the group over its place.", L"Flugzeuge werfen die Gruppe über ihrer Stelle ab.") : TR(L"The group simply appears in its place.", L"Die Gruppe taucht einfach an ihrer Stelle auf.");
        break;
    case C_DUP:    TIP(L"Copy", L"Verdoppeln", L"Puts a second copy of the group next to this one.", L"Stellt die gleiche Gruppe noch einmal daneben.", L"Then drag it to where you want it.", L"Zieh sie danach dahin, wo du sie willst.");
    case C_DEL:    TIP(L"Delete", L"Löschen", L"Takes it out of the mission, with everything that belongs to it.", L"Nimmt es aus der Mission, mit allem, was dazugehört.", L"Ctrl+Z brings it back.", L"Strg+Z holt es wieder.");
    case C_SIDE:   o->t = k_side[a % 3][g_de]; o->d = TR(L"The group changes sides and gets the units of that nation.", L"Die Gruppe wechselt die Seite und bekommt die Einheiten dieses Landes."); break;
    case C_TRIG:   TIP(L"The whole event", L"Das ganze Ereignis", L"Opens the event, so that more can happen at the same moment.", L"Öffnet das Ereignis, damit im selben Moment noch mehr passieren kann.", L"", L"");
    case C_PANE:
        if (a == PN_COND) {
            TIP(L"What it waits for", L"Worauf es wartet", L"Opens the list of everything that can be waited for.", L"Öffnet die Liste mit allem, worauf gewartet werden kann.", L"", L"");
        } else if (a == PN_ACT) {
            TIP(L"What happens then", L"Was dann passiert", L"Up to four things can happen in one event.", L"Bis zu vier Dinge können in einem Ereignis passieren.", L"Click it, then choose from the list.", L"Anklicken, dann aus der Liste wählen.");
        }
        TIP(L"Back", L"Zurück", L"Back to the event without changing it.", L"Zurück zum Ereignis, ohne etwas zu ändern.", L"", L"");
    case C_COND:
        o->t = a == 99 ? TR(L"All enemies destroyed", L"Alle Gegner zerstört") : a == 98 ? TR(L"When \x2026", L"Wenn \x2026") : k_cond[a % WC_COUNT].name[g_de];
        o->d = a == 99 ? TR(L"Happens when no enemy is left.", L"Passiert, wenn vom Gegner niemand mehr übrig ist.") : a == 98 ? L"" : k_cond[a % WC_COUNT].desc[g_de];
        break;
    case C_REF:    TIP(L"Another one", L"Ein anderes", L"Goes through everything there is.", L"Geht alles durch, was es gibt.", L"Or click \"show\" and then the map.", L"Oder klick auf „zeigen“ und dann auf die Karte.");
    case C_PICK:
        o->t = TR(L"Show on the map", L"Auf der Karte zeigen");
        o->d = !SlotVar(a, &type, &opt) ? L"" : type == RT_GROUP ? TR(L"The next click on a group chooses it.", L"Der nächste Klick auf eine Gruppe wählt sie aus.")
             : type == RT_ZONE ? TR(L"The next click chooses a zone or makes a new one.", L"Der nächste Klick wählt eine Zone aus oder macht eine neue.") : TR(L"The next click on the map sets the place.", L"Der nächste Klick auf die Karte legt die Stelle fest.");
        break;
    case C_N: case C_ZTIME: case C_ZR:
        o->t = a & 1 ? TR(L"More", L"Mehr") : TR(L"Less", L"Weniger");
        o->d = c == C_ZR ? TR(L"Makes the zone bigger or smaller. You can also drag its edge on the map.", L"Macht die Zone größer oder kleiner. Du kannst auch ihren Rand auf der Karte ziehen.") : TR(L"Changes the number beside it.", L"Ändert die Zahl daneben.");
        o->h = pm;
        break;
    case C_REP:    TIP(L"Again and again", L"Immer wieder", L"Off: it happens once. On: every time.", L"Aus: Es passiert einmal. An: jedes Mal.", L"", L"");
    case C_ACTADD: o->t = k_act[a % WT_COUNT].name[g_de]; o->d = k_act[a % WT_COUNT].desc[g_de]; break;
    case C_ACTDEL: TIP(L"Take it out", L"Rausnehmen", L"This does not happen any more.", L"Das passiert dann nicht mehr.", L"Ctrl+Z brings it back.", L"Strg+Z holt es wieder.");
    case C_NEEDLE: TIP(L"White line", L"Weiße Linie", L"Shows on the map where everybody is at this time.", L"Zeigt auf der Karte, wo zu dieser Zeit jeder ist.", L"Hold and drag it. At 0:00 the preview is off.", L"Festhalten und ziehen. Bei 0:00 ist die Vorschau aus.");
    case C_PLAY:   TIP(L"Play", L"Abspielen", L"The white line moves on its own and the groups move on the map.", L"Die weiße Linie läuft von selbst, und die Gruppen bewegen sich auf der Karte.", L"", L"");
    case C_TESTAT: TIP(L"Test from here", L"Ab hier testen", L"Starts the mission in the game at this time. What would have happened before counts as done.", L"Startet die Mission im Spiel zu dieser Zeit. Was vorher passiert wäre, gilt als erledigt.", L"", L"");
    case C_WAVE:
        o->t = F(TR(L"Wave %d", L"Welle %d"), a);
        o->d = F(TR(L"Comes at about %s, if you need a minute and a half for each wave.", L"Kommt etwa bei %s, wenn du für jede Welle anderthalb Minuten brauchst."), Clock((int)WaveTime(a)));
        o->h = TR(L"Click it to change number, pause and strength.", L"Anklicken: Anzahl, Pause und Stärke ändern.");
        break;
    case C_TIME: case C_BAR: case C_EV: {
        t = c == C_BAR ? NULL : Tr(a);
        g = c == C_BAR ? Gr(a) : t ? TrGroup(t) : NULL;
        if (!t && !g)
            return 0;
        if (t)
            TrIcon(t, &o->t);
        else
            o->t = Name(g->name);
        if (c == C_BAR)
            o->d = TR(L"This group is there from the beginning. The bar shows how long it is on its way.", L"Diese Gruppe ist von Anfang an da. Der Balken zeigt, wie lange sie unterwegs ist.");
        else if (c == C_TIME)
            o->d = F(TR(L"Comes at %s.", L"Kommt bei %s."), Clock(TrTime(t)));
        else
            o->d = F(TR(L"Happens when %s.", L"Passiert, wenn %s."), CondShort(t));
        o->h = c == C_EV ? TR(L"Click it to change it.", L"Anklicken, um es zu ändern.") : TR(L"Drag it to another time, or click it to change it.", L"Zieh ihn auf eine andere Zeit oder klick ihn an.");
        break;
    }
    case C_EVNEW:  TIP(L"New event", L"Neues Ereignis", L"Makes an event. On the right you choose what it waits for and what happens then.", L"Legt ein Ereignis an. Rechts wählst du, worauf es wartet und was dann passiert.", L"", L"");
    case C_WINK: {
        static Txt2 k[WINK_COUNT] = { { L"You win when no enemy is left.", L"Du gewinnst, wenn kein Gegner mehr übrig ist." }, { L"You win when you hold a zone for some time.", L"Du gewinnst, wenn du eine Zone einige Zeit hältst." },
            { L"You win as soon as one of your units is in the zone.", L"Du gewinnst, sobald eine deiner Einheiten in der Zone ist." }, { L"You win when you are still there at the end of the time.", L"Du gewinnst, wenn du am Ende der Zeit noch da bist." },
            { L"You win when a group, for example a convoy, reaches a zone.", L"Du gewinnst, wenn eine Gruppe, zum Beispiel ein Konvoi, eine Zone erreicht." }, { L"You win when a certain group is destroyed.", L"Du gewinnst, wenn eine bestimmte Gruppe zerstört ist." },
            { L"You win after the last wave.", L"Du gewinnst nach der letzten Welle." } };
        o->t = TR(L"Victory", L"Sieg");
        o->d = k[a % WINK_COUNT][g_de];
        o->h = TR(L"Click it, details are set below.", L"Anklicken, Einzelheiten stehen darunter.");
        break;
    }
    case C_LOSEK:
        o->t = TR(L"Defeat", L"Niederlage");
        o->d = a == 0 ? TR(L"You lose when all your units are gone.", L"Du verlierst, wenn alle deine Einheiten weg sind.") : a == 1 ? TR(L"You lose when the enemy has a zone for some time.", L"Du verlierst, wenn der Gegner eine Zone einige Zeit besetzt.")
                                                                                    : TR(L"You lose when a certain group is destroyed.", L"Du verlierst, wenn eine bestimmte Gruppe zerstört ist.");
        o->h = TR(L"Click it to switch it on or off.", L"Anklicken schaltet es ein oder aus.");
        break;
    case C_TEAM:   o->t = k_team[Clamp(a, 1, 3)][g_de]; o->d = TR(L"You fight on this side. Your units and the enemies are exchanged to match.", L"Auf dieser Seite kämpfst du. Deine Einheiten und die Gegner werden passend getauscht."); break;
    case C_DIFF:   o->t = k_diff[a % 3][g_de]; o->d = a == 0 ? TR(L"The enemies are weaker.", L"Die Gegner sind schwächer.") : a == 1 ? TR(L"As in the campaign.", L"Wie in der Kampagne.") : TR(L"The enemies are stronger.", L"Die Gegner sind stärker."); break;
    case C_MVAL:   o->t = a & 1 ? TR(L"More", L"Mehr") : TR(L"Less", L"Weniger"); o->d = k_mvTip[(a >> 1) % MV_COUNT][g_de]; o->h = pm; break;
    case C_MTOG:
        o->t = TR(L"Switch", L"Schalter");
        o->d = a == MT_UNITS ? TR(L"On: every unit of your side can be ordered. Off: only what the map offers.", L"An: Jede Einheit deiner Seite ist bestellbar. Aus: nur, was die Karte anbietet.") : a == MT_TA ? TR(L"On: every air strike and all artillery can be called.", L"An: Jeder Luftschlag und alle Artillerie sind rufbar.")
             : a == MT_PREVIEW ? TR(L"In the pause you read which enemies come next and from where.", L"In der Pause liest du, welche Gegner als Nächstes kommen und woher.") : TR(L"Every fifth wave brings elite units. Afterwards supplies fall from the sky.", L"Jede fünfte Welle bringt Elite-Einheiten. Danach fällt Nachschub vom Himmel.");
        break;
    case C_KIND:   o->t = k_kind[a % 5].t[g_de]; o->d = TR(L"If it is on, this kind of enemy comes in the waves.", L"Ist es an, kommt diese Art von Gegner in den Wellen vor."); break;
    case C_ZUSE:
        o->t = TR(L"Use of the zone", L"Aufgabe der Zone");
        o->d = a == 0 ? TR(L"You win when you hold this zone for some time.", L"Du gewinnst, wenn du diese Zone einige Zeit hältst.") : a == 1 ? TR(L"You win as soon as you get here.", L"Du gewinnst, sobald du hier ankommst.")
             : a == 2 ? TR(L"You lose when the enemy holds this zone for some time.", L"Du verlierst, wenn der Gegner diese Zone einige Zeit hält.") : TR(L"Makes an event for this zone: choose on the right what happens then.", L"Legt ein Ereignis für diese Zone an: Rechts wählst du, was dann passiert.");
        break;
    case C_NSET: {
        t = SlotTrig(a >> 4);
        type = ((a >> 4) % 20 - 4) / 4;
        if (!t || type < 0 || type >= t->nact)
            return 0;
        if (t->act[type].kind == WT_ORDER) {
            o->t = k_ordShort[(a & 15) % WO_COUNT][g_de];
            o->d = OrderDesc((a & 15) % WO_COUNT, Gr(t->act[type].ref) ? Gr(t->act[type].ref)->side : WS_ENEMY);
        } else {
            o->t = k_strike[(a & 15) % 3][g_de];
            o->d = TR(L"This hits the place you choose below.", L"Das trifft die Stelle, die du darunter wählst.");
        }
        break;
    }
    case C_PROB:   TIP(L"Go there", L"Hingehen", L"Opens the place in question.", L"Öffnet die Stelle, um die es geht.", L"", L"");
    case C_MI:
        if (a >= MI_COUNT)
            return 0;
        o->t = k_mi[a].t[g_de];
        o->d = a == MI_NEW ? TR(L"Begins another mission. This one is kept, even if you have not saved it.", L"Fängt eine andere Mission an. Diese hier bleibt erhalten, auch wenn du sie nicht gespeichert hast.")
             : a == MI_OPEN ? TR(L"Shows all your missions: play, change, rename, copy, delete.", L"Zeigt alle deine Missionen: spielen, bearbeiten, umbenennen, verdoppeln, löschen.")
             : a == MI_SAVE ? TR(L"Writes the mission to the disk. Another mission is never written over.", L"Schreibt die Mission auf die Festplatte. Eine andere Mission wird dabei nie überschrieben.")
             : a == MI_SET ? TR(L"Opens the settings on the right side.", L"Öffnet die Einstellungen auf der rechten Seite.")
             : a == MI_COOP ? TR(L"Leaves the editor and opens the lobby. There you invite your friend.", L"Verlässt den Editor und öffnet die Lobby. Dort lädst du deinen Freund ein.")
                            : TR(L"Ends the editor. Work you have not saved is kept in a separate file.", L"Beendet den Editor. Was du nicht gespeichert hast, wird in einer eigenen Datei gesichert.");
        o->h = a == MI_LEAVE ? TR(L"Two clicks, so that nothing happens by accident.", L"Zwei Klicks, damit nichts aus Versehen passiert.") : L"";
        break;
    case C_UBACK:  TIP(L"Back", L"Zurück", L"Back to the group, its units stay as they are.", L"Zurück zur Gruppe, ihre Einheiten bleiben, wie sie sind.", L"", L"");
    case C_WX:
        if (s_win == XW_SHARE) {
            TIP(L"Close", L"Schließen", L"Closes this window. The mission stays open.", L"Schließt dieses Fenster. Die Mission bleibt offen.", L"", L"");
        }
        TIP(L"Back to the map", L"Zurück zur Karte", L"Goes on with the mission you are building.", L"Weiter mit der Mission, an der du gerade baust.", L"Quicker: Esc", L"Schneller: Esc");
    case C_NMAP:
        if (!Map_Get(a))
            return 0;
        o->t = Map_Get(a)->name[g_de];
        o->d = MapText(Map_Get(a)->folder);
        o->h = TR(L"Click it, then choose on the right what it is about.", L"Anklicken, dann rechts wählen, worum es geht.");
        break;
    case C_NKIND:
        o->t = k_kn[a % NK_COUNT].t[g_de];
        o->d = k_kn[a % NK_COUNT].tip[g_de];
        o->h = TR(L"You can change all of it afterwards.", L"Danach kannst du alles daran ändern.");
        break;
    case C_NGO:    TIP(L"Build the mission", L"Mission bauen", L"Loads the map and sets everything up. The mission is playable at once.", L"Lädt die Karte und stellt alles auf. Die Mission ist sofort spielbar.", L"Then you change it on the map.", L"Danach änderst du sie auf der Karte.");
    case C_GOON:   TIP(L"Go on building", L"Weiterbauen", L"Loads the map of the open mission and brings you back to it.", L"Lädt die Karte der offenen Mission und bringt dich zu ihr zurück.", L"", L"");
    case C_PAGE:
        o->t = a == XW_NEW ? TR(L"New mission", L"Neue Mission") : a == XW_OPEN ? TR(L"Your missions", L"Deine Missionen") : TR(L"Paste a code", L"Code einfügen");
        o->d = a == XW_NEW ? TR(L"Choose map and kind, the rest is set up for you.", L"Karte und Thema wählen, der Rest wird für dich aufgestellt.") : a == XW_OPEN ? TR(L"Everything you have saved, and examples.", L"Alles, was du gespeichert hast, und Beispiele.")
                                                                                        : TR(L"Play a mission a friend sent you.", L"Eine Mission spielen, die dir ein Freund geschickt hat.");
        break;
    case C_NSIDE:  o->t = a ? TR(L"Soviets", L"Sowjets") : TR(L"The West", L"Der Westen"); o->d = TR(L"On this side you fight.", L"Auf dieser Seite kämpfst du."); break;
    case C_NDIFF:  o->t = k_diff[a % 3][g_de]; o->d = a == 0 ? TR(L"Few enemies, many points.", L"Wenige Gegner, viele Punkte.") : a == 1 ? TR(L"Balanced.", L"Ausgewogen.") : TR(L"Many enemies, few points.", L"Viele Gegner, wenige Punkte."); break;
    case C_NLEN:   o->t = a == 0 ? TR(L"Short", L"Kurz") : a == 1 ? TR(L"Medium", L"Mittel") : TR(L"Long", L"Lang"); o->d = a == 0 ? TR(L"About 5 minutes.", L"Etwa 5 Minuten.") : a == 1 ? TR(L"About 10 minutes.", L"Etwa 10 Minuten.") : TR(L"15 minutes and more.", L"15 Minuten und mehr."); break;
    case C_OPLAY:  TIP(L"Play", L"Spielen", L"Starts the mission as it is saved.", L"Startet die Mission, wie sie gespeichert ist.", L"", L"");
    case C_OEDIT:  TIP(L"Build on", L"Bearbeiten", L"Opens the mission in the editor on its map.", L"Öffnet die Mission im Editor auf ihrer Karte.", L"", L"");
    case C_OREN:   TIP(L"Rename", L"Umbenennen", L"Gives the mission another name.", L"Gibt der Mission einen anderen Namen.", L"Click it, type, then Enter.", L"Anklicken, tippen, dann Enter.");
    case C_ODUP:   TIP(L"Copy", L"Verdoppeln", L"Makes a copy, so that you can try something without risk.", L"Macht eine Kopie, damit du gefahrlos etwas ausprobieren kannst.", L"", L"");
    case C_ODEL:   TIP(L"Delete", L"Löschen", L"Deletes the mission from the disk. This cannot be undone.", L"Löscht die Mission von der Festplatte. Das lässt sich nicht zurücknehmen.", L"Two clicks, so that nothing happens by accident.", L"Zwei Klicks, damit nichts aus Versehen passiert.");
    case C_FOLDER: TIP(L"Missions folder", L"Missionsordner", L"Opens the folder with your mission files.", L"Öffnet den Ordner mit deinen Missionsdateien.", L"", L"");
    case C_COPY:   TIP(L"Copy the code", L"Code kopieren", L"Puts the code into the clipboard.", L"Legt den Code in die Zwischenablage.", L"Then paste it in Discord with Ctrl+V.", L"Danach in Discord mit Strg+V einfügen.");
    case C_FILE:   TIP(L"As a file", L"Als Datei", L"Saves the mission and shows its file in the folder.", L"Speichert die Mission und zeigt ihre Datei im Ordner.", L"Your friend puts it into the same folder.", L"Dein Freund legt sie in denselben Ordner.");
    case C_PASTE:  TIP(L"Paste the code", L"Code einfügen", L"Takes the code from the clipboard and checks it.", L"Holt den Code aus der Zwischenablage und prüft ihn.", L"Quicker: Ctrl+V", L"Schneller: Strg+V");
    case C_IPLAY:  TIP(L"Play", L"Spielen", L"Starts this mission without keeping it.", L"Startet diese Mission, ohne sie zu behalten.", L"", L"");
    case C_IKEEP:  TIP(L"Keep", L"Behalten", L"Saves it in your missions.", L"Speichert sie bei deinen Missionen.", L"", L"");
    case C_IEDIT:  TIP(L"Build on", L"Bearbeiten", L"Opens it in the editor.", L"Öffnet sie im Editor.", L"", L"");
    case C_IDROP:  TIP(L"Throw away", L"Verwerfen", L"Forgets this code again.", L"Vergisst diesen Code wieder.", L"", L"");
    case C_DRAFT:  TIP(L"Restore", L"Wiederherstellen", L"Opens the last state that was saved automatically.", L"Öffnet den letzten Stand, der von selbst gesichert wurde.", L"", L"");
    case C_DRAFTX: TIP(L"Throw away", L"Verwerfen", L"Deletes this draft for good.", L"Löscht diesen Entwurf endgültig.", L"", L"");
    default:
        return 0;
    }
#undef TIP
    return 1;
}

static float TipHeight(const Tip *t, float w)
{
    int n = t->d && t->d[0] ? Wk_Para(WF_TXT, 0, 0, w - 36, 23, 8, 0, t->d) : 0, m = t->h && t->h[0] ? Wk_Para(WF_TXT, 0, 0, w - 36, 23, 4, 0, t->h) : 0;
    return 24 + (t->t && t->t[0] ? 30 : 0) + n * 23.0f + (m ? 8 + m * 23.0f : 0);
}

static int s_tipHit;
static double s_tipT0;

static int HoverReady(void)
{
    int hot = s_w->hot;
    if (hot != s_tipHit) {
        s_tipHit = hot;
        s_tipT0 = s_w->now;
    }
    return hot > 0 && !s_drag.mode && s_w->now - s_tipT0 > 0.45;
}

static void ToolTip(void)
{
    Tip t;
    int type, opt;
    float h;
    if (s_tool == TL_SEL || HoverReady())
        return;
    memset(&t, 0, sizeof(t));
    t.h = Hn(0);
    if (s_tool == TL_ENEMY || s_tool == TL_ALLY || s_tool == TL_OWN)
        PresetTip(s_side, s_lastPre[s_side], &t);
    else if (s_tool == TL_BLOCK)
        BlockTip(s_block, &t);
    else if (s_tool == TL_ZONE)
        BlockTip(BL_ZONE, &t);
    else if (s_tool == TL_DROP)
        BlockTip(BL_DROP, &t);
    else if (s_tool == TL_WAVE)
        BlockTip(BL_WAVE, &t);
    else if (SlotVar(s_pickSlot, &type, &opt)) {
        t.t = TR(L"Show on the map", L"Auf der Karte zeigen");
        t.d = type == RT_GROUP ? TR(L"Click the symbol of the group.", L"Klick auf das Symbol der Gruppe.") : type == RT_ZONE ? TR(L"Click a zone, or a place for a new one.", L"Klick auf eine Zone oder auf eine Stelle für eine neue.")
                                                                                              : TR(L"Click a symbol or any place on the map.", L"Klick auf ein Symbol oder irgendeine Stelle auf der Karte.");
        t.h = TR(L"Right click: cancel", L"Rechtsklick: abbrechen");
    }
    if (s_tool == TL_BLOCK && s_block == BL_PATROL && s_blkStep)
        t.h = TR(L"Now click the end of the route.", L"Jetzt das Ende des Wegs anklicken.");
    h = TipHeight(&t, 372);
    Wk_Tip(BP_X, BpY() - 12 - h, 372, t.t, t.d, t.h);
}

static void HoverTip(void)
{
    Tip t;
    float x, y, w = 330, h;
    int i, hot = s_w->hot;
    if (!HoverReady() || !TipOf(hot, &t))
        return;
    if (hot >> 16 == C_TILE && s_tool == SideTool(s_side) && s_lastPre[s_side] == (hot & 0xFFFF))
        ;
    for (i = (s_w->n < WS_MAXITEMS ? s_w->n : WS_MAXITEMS) - 1; i >= 0 && s_w->it[i].hit != hot; i--)
        ;
    if (i < 0)
        return;
    x = s_w->it[i].x;
    y = s_w->it[i].y;
    h = TipHeight(&t, w);
    if (s_view == XV_MAP && !s_win && y < 64)
        y += s_w->it[i].h + 10;
    else if (s_view == XV_MAP && !s_win && y >= BpY() - 2) {
        y = BpY() - h - 8;
        if (s_mx >= 0)
            x = s_mx / s_u - 40;
    } else if (x < s_vw * 0.4f)
        x += s_w->it[i].w + 12;
    else if (s_view == XV_MAP && !s_win && x > s_vw - 16 - RP_W)
        x = s_vw - 16 - RP_W - w - 12;
    else
        x -= w + 12;
    if (s_view == XV_MAP && !s_win && x < LP_X + LP_W + 12 && y >= 64 && y < BpY() - 8)
        x = LP_X + LP_W + 12;
    Wk_Tip(x, y, w, t.t, t.d, t.h);
}
