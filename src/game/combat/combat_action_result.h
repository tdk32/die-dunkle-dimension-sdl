// Uebersetzt aus scripts/combat/combat_action_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt einer CombatState.apply_player_action()-Verarbeitung
// (Aufgabenstufe 2/3). Enthaelt nur Diagnosedaten, keine Anzeigelogik.
class CombatActionResult : public RefCounted {
    DDD_CLASS(CombatActionResult, RefCounted)
public:
    bool valid = false;
    bool action_consumed = false;
    bool actor_moved = false;
    Vector2i source_position = Vector2i(-1, -1);
    Vector2i target_position = Vector2i(-1, -1);
    // "" wenn nicht blockiert, sonst z.B. "out_of_bounds"/"occupied"/
    // "terrain_blocked"/"not_player_turn"/"unsupported_action".
    String blocked_reason;
    String target_actor_id;
    // Fuer Zauber mit mehreren Zielen (Aufgabenstufe 3, siehe
    // docs/combat_magic_analysis.md Abschnitt 5: FLAMMENSPUR/TOTENBANN/
    // FURCHTFLUCH/MAG. BOMBE) -- bei genau einem Ziel identisch zu
    // `[target_actor_id]`, bei Nah-/Fernkampf ungenutzt (leer).
    TypedArray<String> target_actor_ids;
    // Zellen der Geschossbahn VOR dem Endpunkt, in Flugreihenfolge (Aufgabe
    // Projektilflug, siehe docs/combat_message_flow_analysis.md Abschnitt 11,
    // Z. 116-121: das Original zeigt den Marker Feld fuer Feld). Leer beim
    // Nahkampf, wo die Bahn nur aus dem Zielfeld selbst besteht.
    TypedArray<Vector2i> projectile_path;
    // Flaechenzauber (TOTENBANN `twna` Z. 333, MAG. BOMBE Z. 382/386): die
    // `projectile_path`-Felder sind keine Flugbahn, sondern nacheinander
    // getroffene Felder -- je Feld ein Zeichen und der gleich gezaehlte Klang aus
    // `sound_event_ids` (Nr. 528).
    bool area_strikes = false;
    // FLAMMENSPUR (Nr. 435): Felder der Bahn, auf denen ein Gegner getroffen
    // wird -- dort erscheint der Doppelkreis, danach fliegt sie weiter.
    TypedArray<Vector2i> projectile_hit_cells;
    // Endpunkt der Geschossbahn: das Zielfeld bei einem Treffer, sonst das
    // Feld, auf dem die Bahn gestoppt wurde (Hindernis). Vector2i(-1,-1), wenn
    // gar keine Bahn geflogen ist (z.B. Zwangsnachladen). Bewusst getrennt von
    // `target_position`, das bei einem Fehlschuss die zuletzt gepruefte Zelle
    // fuehrt und von bestehenden Aufrufern anders gelesen wird.
    Vector2i projectile_end_position = Vector2i(-1, -1);
    // Rueckflug der MAGISCHEN AXT (Z. 281-283, Nr. 518): Feld fuer Feld bis auf
    // das Feld des Werfers. Leer bei jeder anderen Waffe.
    TypedArray<Vector2i> projectile_return_path;
    // C64-Farbindex des Markerzeichens (Z. 111-113: 7 Standard, 15 SCHLEUDER,
    // 13 BLASROHR, 1 fuer Waffe 16-18). -1 = keine Bahn/keine Farbe.
    Int projectile_color_index = -1;
    // Markerkachel der Bahn. -1 nutzt die Angriffskachel 21; Zauber fliegen mit
    // 22 oder 23 (`twna` Z. 114/115, Abweichung Nr. 260).
    Int projectile_tile_id = -1;
    // Klangereignis dieser Aktion, z.B. "world_combat_enemy_parries" -- leer,
    // wenn die Aktion im Original stumm ist.
    //
    // Bewusst der Ereignisname und nicht die Klangstelle: welche Originalzeile
    // dahintersteht, steht belegt in data/audio/sound_effect_events.json
    // (Stufe A4, siehe docs/sound_effect_event_mapping_analysis.md). Im Original
    // steht der Klang jeweils auf derselben Zeile wie die Meldung -- deshalb
    // reist er hier zusammen mit `messages` und nicht in einem eigenen Kanal.
    String sound_event_id;
    // Weitere Klaenge derselben Aktion, in der Reihenfolge des Originals.
    //
    // Gebraucht von den Flaechenzaubern: die MAG. BOMBE (Z. 381-386) schlaegt
    // je getroffenem Gegner einen Klang an und zuletzt einen anderen fuer den
    // Zaubernden selbst; TOTENBANN (Z. 331-336) einen je vernichtetem Gegner.
    // `sound_event_id` bleibt der Klang der Aktion selbst -- diese Liste haengt
    // sich dahinter.
    TypedArray<String> sound_event_ids;
    TypedArray<String> messages;
    // Farbwechsel innerhalb von `messages`, in Reihenfolge:
    // `[{"from": <Zeilenindex>, "color_index": <C64-Farbindex>}]`.
    //
    // **Originaldaten, keine Anzeigelogik** -- dasselbe Argument wie bei
    // `sound_event_id` daneben: im Original steht das Farbsteuerbyte auf
    // DERSELBEN `PRINT`-Zeile wie die Meldung, es gehoert also zu ihr.
    //
    //   twna 124  SYS5681:PRINT"{96}"M$(M(I))" ";      Spielerangriff  -> 10
    //   twna 146  SYS5681:PRINT"{99}"M$(M(I))" IST{13}" Gegnervergiftung -> 13
    //   twna 334  SYS5681:PRINT"{9E}"M$(J);            Flaechenzauber  -> 7
    //
    // **Spannen und keine Farbe je Zeile**, weil eine PETSCII-Farbe bis zum
    // naechsten Steuerbyte gilt: die Folgezeilen eines Blocks tragen keines und
    // erben. Der BLASROHR-Treffer zeigt, warum eine EINZELNE Blockfarbe nicht
    // reicht -- er haengt an den Angriffsblock (Z. 124, hellrot) den
    // Vergiftungsblock (Z. 146, hellgruen) an, in derselben Meldungsliste.
    //
    // Leer = keine Farbangabe; die Anzeige bleibt bei ihrer Vorgabe.
    // Zeilen VOR der ersten Spanne ebenso.
    TypedArray<Dictionary> messages_color_spans;
    Int phase_before = -1;
    Int phase_after = -1;
    // Der Zug ist begonnen, aber noch nicht fertig: WUNDERHEILUNG hat gewuerfelt
    // und die 10 Astralpunkte abgezogen, wartet jetzt aber auf die dreistellige
    // Mengenangabe (`twna` Z. 314-318 `-WIEVIEL?`).
    //
    // Solange das gesetzt ist, hat KEIN Gegnerzug stattgefunden -- im Original
    // laeuft die ganze Abfrage innerhalb von `GOSUB291`, und erst der Ruecksprung
    // nach Z. 351 zieht den Gegner. Der Aufrufer muss
    // `CombatState.complete_variable_heal()` nachreichen.
    bool awaiting_variable_amount = false;
    // Nr. 427: der Zauber ist gelungen und wartet auf `-RICHTUNG?` (Z. 350).
    bool awaiting_spell_direction = false;
    // Nr. 427: Klang des gelungenen oder misslungenen Zaubers (Z. 304/309-381).
    // Er steht VOR der Bahn und vor dem Trefferklang.
    String cast_sound_event_id;
};

}  // namespace ddd
