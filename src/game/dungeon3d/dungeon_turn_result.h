// Uebersetzt aus scripts/dungeon3d/dungeon_turn_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonTrapResult;
class WorldEncounterData;

// Reines Ergebnisobjekt eines DungeonTurnProcessor.process_action()-Aufrufs.
// Enthaelt nur Diagnose-/Meldungsdaten -- keine Anzeigelogik, kein
// Signal-Handling, kein Szenenwechsel (siehe dungeon_3d_controller.gd fuer
// die Auswertung).
class DungeonTurnResult : public RefCounted {
    DDD_CLASS(DungeonTurnResult, RefCounted)
public:
    // Die Farbindizes, die die Meldungen der beiden Gewoelbe benutzen --
    // Registerwerte wie in `C64Palette.COLORS`, daneben das PETSCII-Byte, unter
    // dem sie im Detokenisat stehen.
    static constexpr Int COLOR_CYAN = 3;         // `{9F}` -- Raumtext, Tuertexte
    static constexpr Int COLOR_PURPLE = 4;       // `{9C}` -- Parade
    static constexpr Int COLOR_YELLOW = 7;       // `{9E}` -- Funde
    static constexpr Int COLOR_LIGHT_RED = 10;   // `{96}` -- Absagen, Fehlschlaege
    static constexpr Int COLOR_LIGHT_BLUE = 14;  // `{9A}` -- der absorbierte Zauber
    // Keine eigene Farbe: die Meldung erbt die Vorgabe des Aufrufers. Das ist
    // der Normalfall -- die Erkundungsschleife setzt in Z. 106 `{05}` Weiss.
    static constexpr Int COLOR_INHERITED = -1;

    TypedArray<String> messages;
    // Farbe EINZELNER Meldungen: Index in `messages` -> C64-Farbindex
    // (`C64Palette.COLORS`, dieselbe Zahlenwelt wie
    // `DungeonTrapResult.sound_steps.flash_color_index`). Fehlt ein Index, gilt
    // die Vorgabe des Aufrufers -- in aller Regel Weiss.
    //
    // **Warum je Meldung und nicht je Ergebnis** (Abweichung Nr. 243.7): ein
    // einziger Zug zeigt Raumtext (cyan) und Goldfund (gelb) zusammen. Die Farbe
    // gehoert an die Meldung, nicht an den Zug.
    //
    // **Warum ueberhaupt neben `IngameScreen._LINE_COLOR_OVERRIDES`.** Die
    // Tabelle schlaegt ueber die vollstaendige Zeichenkette nach und gilt
    // spielweit; ein Eintrag ist deshalb nur zulaessig, wenn dieselbe Zeile im
    // ganzen Spiel nur EINE Farbe traegt (Regel aus Nr. 43). Vier Bloecke
    // erfuellen das nicht:
    //
    //   `HAST DU NICHT!`   `twnm`/`twnp` 5370 hellrot, `twnj` 4129 hellgruen
    //   `DER VAMPIRGRAF`   `twnp` 5642 purpur, `twnp` 5644 hellblau
    //   `AUS DRACHEN-`     `twnm` 6208 cyan, `twnn` 6090 hellgruen
    //   `NICHTS.`          acht Stellen gelb, `twnq` 2330 hellgruen
    //
    // Dazu `DU FINDEST EINEN`/`DU FINDEST EINE`, die es im Original gar nicht
    // als PRINT-Literal gibt (Z. 6000 laesst die Zeile mit `;` offen, Z. 6020/
    // 6030 haengen `" EINEN"`/`" EINE"` an) -- der Farbsweep kann sie also nicht
    // pruefen, obwohl die Farbe aus Z. 6000 `{9E}` eindeutig gelb ist.
    //
    // Die Tabelle bleibt fuer alles andere zustaendig und gewinnt weiterhin je
    // Zeile: `IngameScreen._color_for_line()` benutzt den Wert von hier nur als
    // Vorgabe. Beide sagen ueberall, wo sie sich ueberschneiden, dasselbe.
    Dictionary message_color_indices;
    // Abweichung Nr. 179.2: ob `messages[0]` die STEHENDE Eingabezeile
    // fortsetzt (haengt sich also hinter das Cursordreieck der Zeile 106) oder
    // selbst schon eine neue Zeile beginnt.
    //
    // Die Erkundungsschleife druckt ihr Aktionswort IMMER ohne vorangehendes
    // `SYS5681` -- twnm/twnp Z. 210 `PRINT"VORWÄRTS{13}"`, Z. 122/124/126 die
    // drei Drehungen, Z. 199 `WIE BITTE..?`, Z. 200 `WARTEN...`, Z. 900
    // `KLETTERN`, Z. 5700 `DU VERLÄSST`, Z. 6000 `SUCHEN`. Erst die Folgezeilen
    // (Z. 212 `RUMMS!`, Z. 214/216 die Tuerzeilen, Z. 220 das verbrauchte Licht)
    // beginnen mit `SYS5681`, also mit einer echten neuen Zeile. Dasselbe gilt
    // in der Gruftschleife (Z. 5620 setzt den Cursor, Z. 5621/5630/5640/5644
    // drucken ohne `SYS5681`).
    //
    // `false` tragen die beiden Ergebnisse, deren Aktionswort BEREITS gedruckt
    // ist, als der Zug losgeht: BENUTZE (Z. 5300 druckt `BENUTZE` und die
    // Eingabeaufforderung, das Ergebnis kommt erst nach dem vierten Buchstaben
    // aus Z. 5340-5360 -- alle mit `SYS5681`) und der reine Gegenangriff nach
    // einem Untermenue (Z. 5627/5628 `GOTO5631`, und Z. 5631 beginnt mit
    // `SYS5681`).
    bool first_message_at_cursor = true;
    // Zahl der Suchpunkte, die HINTER die erste Meldung laufen -- `0` heisst
    // "kein Suchzug". `twnm`/`twnp` Z. 6000 haengt fuenf Punkte einzeln an das
    // Wort "SUCHEN" an, mit einer gemessenen Wartezeit dazwischen
    // (DungeonDoorService.SEARCH_DOT_DELAY_SECONDS). Der Controller malt sie,
    // nicht der Service -- genauso wie in der Stadt, wo `_perform_search()`
    // die Punkte einzeln anhaengt und der Text nur "SUCHEN" lautet.
    //
    // Ein eigenes Feld statt einer Textpruefung auf MSG_SEARCHING: die
    // Meldungsliste ist Anzeigetext, kein Steuerkanal.
    Int search_dot_count = 0;
    bool moved = false;
    bool turned = false;
    bool blocked = false;
    bool exited_to_overworld = false;
    Ref<WorldEncounterData> encounter;
    Ref<DungeonTrapResult> trap_result;
    bool is_dead = false;
    Int death_cause = -1;
    Int gold_found = 0;
    String light_extinguished_message;
    // Klaenge dieses Zuges, in der Reihenfolge des Originals -- Schritt
    // (twnm/twnp Z. 220), Wandstoss (Z. 212) und die Fundklaenge des SUCHEN
    // (Z. 6022/6206/6210/6220).
    //
    // Getrennt von `trap_result.sound_steps`: die Fallenschritte tragen
    // zusaetzlich eine Bildschirmfarbe und einen Variantenindex, diese hier sind
    // reine Ereignisnamen. Sie laufen als Klangfolge, weil das Original sie
    // nacheinander anschlaegt -- Z. 6206 zum Beispiel neunmal dieselbe
    // Unterroutine mit gewuerfelter Tonhoehe.
    TypedArray<String> sound_event_ids;
    // Klaenge, die zusaetzlich den Bildschirm faerben -- dieselbe Form wie
    // `trap_result.sound_steps` (`{"sound_event_id", "flash_color_index",
    // "variant_index"}`) und deshalb ueber denselben Weg abgespielt.
    //
    // Die Trennung folgt dem Original: faerbt der AUFRUFER (Burg Kroloc Z. 5634
    // `POKE53281,2:GOSUB30054:POKE53281,0`), gehoert der Schritt hierher; bringt
    // der Klang seine Farbe selbst mit (Z. 30053), steht er in
    // `sound_event_ids` und der Blitz kommt aus dem Effekt.
    TypedArray<Dictionary> sound_steps;
    // Gift-/Hungertick (siehe dungeon_turn_processor.gd, wiederverwendet
    // WorldTurnProcessor) -- true, wenn in diesem Zug entsprechender Schaden
    // angewendet wurde (fuer Statuspanel-Signalauskopplung in
    // dungeon_3d_controller.gd, analog zu trap_result/gold_found).
    bool poison_damage_applied = false;
    bool hunger_damage_applied = false;
    // Die Meldungen des Rundenkopfs (twnm/twnp Z. 3252 "DAS GIFT WIRKT!" und
    // Z. 3282 "DU HUNGERST!") -- getrennt von `messages`, weil sie im Original
    // eine eigene Farbe tragen (Hellgruen bzw. Cyan, siehe
    // Dungeon3DController._turn_head_message_color()) und `messages` einfarbig
    // angezeigt wird.
    //
    // Gefuellt aus WorldTurnResult.messages(): die Sumpfgaszeilen koennen dort
    // nicht auftauchen, weil der Dungeon kein Terrain uebergibt (siehe
    // DungeonTurnProcessor.NEUTRAL_TERRAIN_ID).
    TypedArray<String> turn_head_messages;
    // Questgegenstand-ID, falls durch diesen Zug (BENUTZE FLOE/GLAS im
    // Schatzlager des Riesenlindwurms, siehe dungeon_item_use_service.gd)
    // ein neuer Questgegenstand vergeben wurde -- leer, wenn keiner.
    String item_granted;
    // Der Zug hat die Sonderkachel 5 betreten: Z. 5600 zeichnet den Raum, bevor
    // Z. 5610 den Text druckt (Nr. 376).
    bool entered_special_room = false;
    // Der Zug hat den Statuskasten neu gedruckt (`GOSUB10000`). Z. 10000 benutzt
    // `U$` und vergisst damit die Taste `@`, an der in Z. 100 das Gift haengt:
    // nach Truhe, Schadensfalle, Astralfeld und Schatzlagergold wirkt es in
    // diesem Zug nicht (Nr. 463).
    bool forgets_last_key = false;
    // Grafenkampf Burg Kroloc (siehe kroloc_crypt_combat_service.gd). Ob nach
    // diesem Zug die Kampfschleife aktiv sein soll (Betreten der Gruft-Zelle,
    // solange Graf Kroloc noch nicht besiegt ist) bzw. ob dieser Zug den
    // Kampf beendet hat (Sieg oder Flucht).
    bool crypt_combat_active = false;
    bool crypt_combat_ended = false;
    bool crypt_combat_victory = false;
    // Ob dieser Zug die Splitter-Szene der Schatzhoehle ausgeloest hat
    // (`BENUTZE FLOE/GLAS` auf der Tile-5-Zelle, twnm Z. 5510-5552).
    //
    // Das Original zieht die vier Saetze mit zwei Wartepaaren auseinander und
    // legt zwischen den dritten und den vierten eine elfschrittige
    // Fallbewegung (Nr. 241). Der Controller spielt sie deshalb als Coroutine
    // ab (Dungeon3DController._play_crystal_shard_sequence()) und uebernimmt
    // dabei AUCH die drei Klaenge aus `sound_event_ids` -- im Original steht
    // jeder von ihnen hinter seinem eigenen Satz (Z. 5520/5530/5552) und nicht
    // als Kette am Zugende.
    //
    // Ein eigenes Feld statt einer Textpruefung, aus demselben Grund wie bei
    // `search_dot_count`: die Meldungsliste ist Anzeigetext, kein Steuerkanal.
    // Gesetzt wird es aus demselben Vorher/Nachher-Vergleich, der auch
    // `item_granted` fuellt (siehe DungeonTurnProcessor.process_use_item()) --
    // der Splitter wird genau dann vergeben, wenn die Szene laeuft.
    bool crystal_shard_sequence = false;
    // Ob dieser Zug das Schatzlager des Riesenlindwurms betreten hat und damit
    // den Kristallsplitter an der Decke zeigt (`twnm` Z. 5621, Nr. 242).
    //
    // Ein Standbild, keine Bewegung -- deshalb kein zweites Coroutine-Flag
    // neben `crystal_shard_sequence`, sondern nur ein Zeichenauftrag, den der
    // Controller nach der Sichtfenster-Neuzeichnung ausfuehrt.
    bool crystal_shard_on_ceiling = false;
    // Was ZWISCHEN den Meldungen geschieht (Nr. 400): Klang und Torbogen stehen
    // im Original hinter bestimmten Saetzen und halten den Text auf --
    //
    //   6206 (Tuer, Pochen neunmal) steht vor "DU TRÄGST DIE" und vor der Taste
    //   5615 (Goldfund, fuenfzigmal) steht vor "DANN BEMERKST DU"
    //   5241 (Saeure, zehnmal) steht vor der Schadenszeile
    //
    // Je Eintrag: `before_message` (Index in `messages`, gleich der Laenge =
    // hinter dem letzten Satz), `sound_count` (so viele Klaenge vorne aus
    // `sound_event_ids`), `arch_state` (`-1` = Bogen bleibt) und `trap_steps`
    // (die Klangschritte der Falle gehoeren hierher).
    TypedArray<Dictionary> stages;
    // Indizes in `messages`, VOR denen das Original auf einen beliebigen
    // Tastendruck wartet (Abweichung Nr. 242.3).
    //
    // `twnm` Z. 5614 und Z. 5620 halten den Raumtext des Schatzlagers an:
    //
    //   5614 SYS5681:PRINTSPC(15)"{05}{C7}{9D}";:POKE198,0:WAIT198,1:POKE198,0:PRINT" {13}":SYS5681
    //
    // `POKE198,0` leert den Tastaturpuffer-Zaehler, `WAIT198,1` wartet, bis
    // wieder ein Zeichen darin liegt, das zweite `POKE198,0` verwirft es. Kein
    // Timeout, keine bestimmte Taste. Dazwischen steht ein Cursor auf Spalte 15.
    //
    // **Das zweite `POKE198,0` ist der Unterschied zum Seitenumbruch der
    // Ortsgespraeche** (`GOSUB960`, z.B. `twnc` Z. 960): dort bleibt die Taste
    // im Puffer und wird von der naechsten Abfrage gelesen. Hier faellt sie weg.
    //
    // Ein Array statt eines Flags, weil die Pausen nicht fest an den Meldungen
    // haengen: Z. 5613 (`IFPEEK(49357)GOTO5618`) springt an der ERSTEN Pause
    // vorbei, sobald das Gold geholt ist -- sie steht vor der Goldmeldung, nicht
    // dahinter.
    TypedArray<Int> key_pause_before_message;

    void merge_messages(Array lines, Dictionary colors = Dictionary());
    static void append_coloured(TypedArray<String> messages_out, Dictionary colors, Array lines, Int color_index);
    static Dictionary make_stage(Int before_message, Int sound_count, Int arch_state = -1, bool trap_steps = false);
    TypedArray<String> unstaged_sound_event_ids();
    bool has_staged_trap();
};

}  // namespace ddd
