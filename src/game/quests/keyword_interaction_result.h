// Uebersetzt aus scripts/quests/keyword_interaction_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordInteractionResult : public RefCounted {
    DDD_CLASS(KeywordInteractionResult, RefCounted)
public:
    bool success = false;
    bool matched = false;
    String npc_id;
    String location_id;
    String keyword_id;
    // Die Wortergaenzung, die das Original hinter das getippte Vierbuchstaben-
    // wort setzt: `TAFE` + `L` = TAFEL, `SCHI` + `FF` = SCHIFF. Sie steht am
    // Anfang der Sprungzeile (`3030 PRINT"L{13}"`) und ist reine Anzeige --
    // bei den Gaht-Hinweisen aber der Kern des Raetsels, weil `CAMA` erst durch
    // das Echo als CAMACH lesbar wird. Leer = ein Leerzeichen (Z. 440).
    String echo;
    TypedArray<String> messages;
    // 0-basierte Zeilenindizes, hinter denen das Original einen GOSUB960-
    // Seitenumbruch setzt (siehe KeywordInteractionService._set_messages).
    TypedArray<Int> message_page_breaks;
    // Zeilenindex -> Zahl der Leerzeilen HINTER dem dortigen Seitenumbruch
    // (Abweichung Nr. 270). Z. 960 endet selbst auf `SYS5681`; eine weitere
    // Leerzeile entsteht nur, wenn die fortsetzende Originalzeile mit einem
    // eigenen `SYS5681` anfaengt. Gemessen ueber alle zwoelf Ortstreiber
    // (`tools/audit_page_break_blank_lines.py`) trifft das auf 12 von 146
    // Stellen zu, und nur drei davon stehen in `dialogue_rules.json`. Ein
    // fehlender Eintrag heisst deshalb "keine Leerzeile" -- das ist der
    // Normalfall, nicht die Ausnahme.
    Dictionary message_page_break_blank_lines;
    // Zusaetzliche Leerzeilen VOR der ersten Zeile: die Originalzeile hinter
    // `GOSUB970` beginnt mit einem eigenen `SYS5681` (Nr. 367).
    Int message_leading_blank_lines = 0;
    // Zeilenindex -> Zeichenzahl, die das Original WEISS hervorhebt
    // (`{05}...{99}` mitten in der Zeile). Einzige belegte Stelle:
    // `ddd.twnk.prg` Z. 2842 `PRINT"{05}RÜCKWÄRTS{99}!"` -- der Kern des
    // Raetsels um den Namen des Boesen.
    Dictionary message_emphasis;
    // Zeilenindex -> Wartezeit in Sekunden. Das Original haelt an einzelnen
    // Stellen mitten in der Rede an, ohne auf eine Taste zu warten:
    // `twni` Z. 3050/3051 `FORI=1TO2E3:NEXT` nach "PSST!" und nach "NÄHER...".
    // Anders als ein `GOSUB960` ist das KEIN Wartepunkt -- es laeuft von
    // selbst weiter.
    Dictionary message_delays;
    // Zeilenindex -> `{"split": <zeichen>, "petscii": <code>}`: ab `split`
    // traegt die Zeile eine ANDERE Farbe als die Rede.
    //
    // Das Gegenstueck zu `message_emphasis`: dort wird der Zeilen**anfang**
    // weiss, hier bekommt das Zeilen**ende** ein eigenes Steuerbyte. Nach
    // Abweichung Nr. 283 steht hier der Originalcode, nicht eine Rolle.
    //
    // Einzige belegte Stelle: `ddd.twnc.prg` Z. 1154
    // `PRINT"ICH...% {9E}(WEINT)"` -- die Koenigin unterbricht ihre Rede fuer
    // eine Regieanweisung, und die steht in GELB (Abweichung Nr. 295). Im
    // ganzen Spiel gibt es nur zwei Farbwechsel mitten in einem Text; der
    // andere ist `twnq` Z. 2000 (Nr. 183) und liegt in einer eigenen
    // Gespraechsklasse.
    Dictionary message_tail_colours;
    // `ddd.twnk.prg` Z. 2810 `PRINT"{9D}ÜLER"`: die Wortergaenzung
    // ueberschreibt so viele bereits gedruckte Zeichen (CRSR LINKS), statt nur
    // anzuhaengen -- aus `SCHU` wird `SCHÜLER`.
    Int echo_backspaces = 0;
    // `ddd.twng.prg` Z. 1120 der G64: `PRINT"{11}{13}"` statt einer
    // Wortergaenzung -- CRSR RUNTER druckt an der Cursorstelle nichts, der
    // Eingabecursor bleibt stehen. Das Schluesselwort `OPEC` ist schon das
    // ganze Wort (die Referenzauflage heisst dort `RAST` und ergaenzt `ULLAH`),
    // und die G64 hat beim Kuerzen kein Leerzeichen gesetzt wie sonst ueberall
    // (Z. 400/440/449/497). Einzige Stelle aller achtzehn Treiber; in VICE
    // gemessen, siehe `IngameScreen.keep_inline_cursor()` und Abweichung
    // Nr. 214.8.2. Schliesst `echo` aus.
    bool echo_keeps_cursor = false;
    Dictionary flags_before;
    Dictionary flags_after;
    TypedArray<String> granted_items;
    // Ausruestung, die diese Regel dem Spieler in den BESITZ legt (Nr. 214.6).
    //
    // Getrennt von `granted_items`: Questgegenstaende leben in
    // `QuestItemState`, Ruestungen/Waffen/Schilde im Ausruestungsinventar des
    // Charakters. Eintraege der Form `{"slot": "armor", "id": 6}`.
    //
    // Das Original kennt den Unterschied nicht -- `POKE49272,1` schreibt in
    // dasselbe Besitz-Array, das der Ruestungsladen benutzt (Z. 2007
    // `IFPEEK(49248+K)=.`). Der Port fuehrt zwei Speicher, deshalb zwei Felder.
    TypedArray<Dictionary> granted_equipment;
    TypedArray<String> consumed_items;
    Dictionary rewards;
    TypedArray<Dictionary> map_mutations;
    String quest_step_before;
    String quest_step_after;
    bool repeat_blocked = false;
    String blocked_reason;
    TypedArray<String> errors;
    // `ddd.twng.prg` Z. 1222 / `ddd.twnf.prg` Z. 1222 (`GOTO897`): der
    // Erfolgspfad des Reittierkaufs kehrt NICHT zum Schluesselwort-Prompt
    // zurueck (GOTO400), sondern springt in die Abschiedszeile. Gegenstueck zu
    // `decline_ends_conversation` der confirm_gates.
    bool ends_conversation = false;
    // Z. 1222 `X=29:Y=36` -- das ist die SPIELERposition, nicht die des
    // gekauften Tieres. Die Regel kennt weder Karte noch Spieler, sie reicht
    // das Ziel nur durch; angewendet wird es vom Stadtcontroller.
    Vector2i player_position = Vector2i::ZERO;
    bool has_player_position = false;
    // true, wenn die Regel ein "cost" oder "quiz" Feld hat und der Aufrufer noch
    // nicht bestaetigt hat (request.confirmed == false). Der Aufrufer (Conversation)
    // muss dann interaktiv nachfragen und interact() bei Zustimmung erneut mit
    // confirmed=true aufrufen (Kosten) bzw. den Quiz-Ablauf lokal fuehren.
    bool needs_confirmation = false;
    Dictionary cost;
    // `ddd.twnj.prg` Z. 1126 (`IFU$="N"THENPRINT"GEIZHALS";:GOTO897`): auch die
    // ABSAGE einer Bezahlung kann in die Abschiedszeile springen statt zum
    // Schluesselwort-Prompt. Gegenstueck zu `decline_ends_conversation` der
    // confirm_gates; die Absage des Glasfloetenkaufs (Z. 1133, `GOTO400`) tut
    // es NICHT -- deshalb ein Feld und keine feste Regel.
    bool cost_decline_ends_conversation = false;
    TypedArray<String> cost_decline_messages;
    Dictionary quiz;
    TypedArray<String> quiz_decline_messages;
    // Nicht leer, wenn die Regel "confirm_gates" hat und noch nicht alle davon
    // bestaetigt sind (request.gates_confirmed == false). Enthaelt die volle
    // Gate-Liste; der Aufrufer fuehrt sie lokal Schritt fuer Schritt durch
    // (analog zu quiz_questions) und ruft interact() mit gates_confirmed=true
    // erneut auf, sobald das letzte Gate mit "J" beantwortet wurde.
    Array confirm_gates;
    // Nicht leer, wenn die Regel eine `quantity_prompt` hat und der Aufrufer
    // noch keine Stueckzahl gemeldet hat. Der Aufrufer liest dann die Ziffern
    // und ruft interact() mit `request.quantity` erneut auf. Original
    // `ddd.twni.prg` Z. 1133-1137 (Fackelkauf).
    Dictionary quantity_prompt;

    Ref<KeywordInteractionResult> block(String reason);
};

}  // namespace ddd
