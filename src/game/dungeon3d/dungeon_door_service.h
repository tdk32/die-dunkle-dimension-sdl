// Uebersetzt aus scripts/dungeon3d/dungeon_door_service.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

class CharacterData;
class DungeonLevelData;
class DungeonRuntimeState;

// SUCHEN-Befehl (Original Zeile 6000-6230, siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 6 und
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3).
//
// Bewusste, dokumentierte Modellierungsentscheidung ("Tuerzustand"):
// Das Original-T-Flag ist nur ein EINMALIGER Passierschein fuer den
// naechsten Schritt geradeaus, kein dauerhafter Tuerzustand
// CLOSED/OPEN/LOCKED. Diese Portierung uebernimmt das Originalverhalten
// unveraendert (originalgetreu) statt der in der urspruenglichen
// Auftragsformulierung vermuteten persistenten Zustaende -- siehe
// docs/dungeon3d_architecture.md Abschnitt "Tuerzustand" fuer die
// ausformulierte Begruendung.
class DungeonDoorService : public RefCounted {
    DDD_CLASS(DungeonDoorService, RefCounted)
public:
    // Alle Texte stehen als ORIGINAL-PRINT-Zeilen (16 Zeichen), nicht als
    // Fliesstext: das Meldungsfenster bricht zeichenbasiert um und zerlegte
    // einen Satz sonst mitten im Wort (siehe
    // docs/port_vs_original_deviations.md Nr. 118).
    //
    // Z. 6000 endet auf `PRINT"{9E}DU FINDEST";` -- mit Semikolon. Die Zeile
    // bleibt also offen, und Z. 6020/6030 haengen " EINEN"/" EINE" AN sie an,
    // bevor der Umbruch kommt. Deshalb steht "DU FINDEST" hier nicht als
    // eigene Zeile, sondern als Anfang der ersten.
    // `twnm`/`twnp` Z. 6000:
    //
    //     6000 PRINT"SUCHEN";:FORI=0TO4:PRINT".";:FORJ=0TO200:NEXTJ,I:SYS5681:...
    //
    // **FUENF** Punkte (`FORI=0TO4`), einzeln angehaengt, mit einer Wartezeit
    // dazwischen -- dieselbe Bauform wie in der Stadt (`twnd`-`twnj` Z. 3200)
    // und auf der Weltkarte (`twna` Z. 426). Bis 2026-08-30 standen hier drei
    // Punkte als fester Bestandteil des Strings, siehe Abweichung Nr. 239.
    //
    // Der Text traegt deshalb -- wie in der Stadt -- **nur das Wort**; die
    // Punkte malt der Controller einzeln (DungeonTurnResult.search_dot_count).
    inline static const String MSG_SEARCHING = "SUCHEN"_s;
    // Wartezeit je Punkt, **im laufenden `twnp` gemessen** (2026-08-30,
    // Abweichung Nr. 239): 901 Jiffies ueber 50 Durchlaeufe der byte-echten
    // Zeile = **18,02 Jiffies = 0,300 s**; die fuenf Punkte brauchen 1,502 s.
    // Kontrollzeile `FORQ=1TO20:FORI=0TO500:NEXT:NEXT` = 653 Jiffies.
    //
    // **Nicht aus dem Stadtwert ableitbar.** Dort kostet ein Punkt 56,28
    // Jiffies (siehe CityController.SEARCH_DOT_MEASURED_JIFFIES_TOTAL), hier
    // 18,02 -- der Faktor ist 3,1, obwohl die Schleife nur halb so lang ist
    // (`0TO200` gegen `.TO400`). Der Rest ist die Position der Schleifen-
    // variablen: `NEXTJ,I` sucht `J` bei jeder Iteration linear in der
    // Variablentabelle, und in `twnp` steht `J` an Position 2, im Stadttreiber
    // an 26. Wer den Stadtwert halbiert haette, laege **56 % daneben**.
    //
    // Die Position ist am laufenden Treiber ueber VARTAB gegengeprueft
    // (`$7387`-`$7460`, 31 Skalare): FL, S, J, I, RFN, X, HP, U$, ... -- wobei
    // `FL` nur die gecrackte `.d81` hat (siehe Nr. 238.6), im Original ist `J`
    // also die zweite.
    static constexpr Int SEARCH_DOT_COUNT = 5;
    static constexpr double SEARCH_DOT_MEASURED_JIFFIES = 18.02;
    static constexpr double SEARCH_DOT_DELAY_SECONDS = SEARCH_DOT_MEASURED_JIFFIES * OriginalTiming::JIFFY_SECONDS;
    inline static const String MSG_FOUND_PREFIX = "DU FINDEST"_s;
    // Ein zweites `SYS5681` ohne `PRINT` dazwischen (Nr. 325).
    inline static const String BLANK_LINE = ""_s;
    // Z. 6020.
    static const TypedArray<String>& MSG_FOUND_SECRET_LINES();
    // Z. 6030 (`twnm`).
    static const TypedArray<String>& MSG_FOUND_MAGIC_DOOR_LINES();
    // Z. 6207-6212 (`twnm`). `W$(25)` ist der Ruestungsname aus der
    // Ausruestungstabelle -- im Original steht er als eigene Zeile zwischen
    // "DU TRÄGST DIE" und "AUS DRACHEN-".
    static const TypedArray<String>& MSG_MAGIC_ARMOR_REACTION_1_LINES();
    static const TypedArray<String>& MSG_MAGIC_ARMOR_REACTION_2_LINES();
    // Z. 6090: das offene "DU FINDEST" aus Z. 6000 bleibt stehen, "NICHTS."
    // kommt nach einem `SYS5681` auf die naechste Zeile.
    static const TypedArray<String>& MSG_NOTHING_LINES();
    // Nur noch die Schlusszeile -- fuer Aufrufer, die auf das Ergebnis pruefen.
    inline static const String MSG_NOTHING = "NICHTS."_s;
    // Original `RS` (PEEK 49247) == 6, siehe `data/items/armor.json` Index 6
    // "MAG. RUESTUNG". `equipped_armor_id` ist das Godot-Aequivalent
    // (scripts/character/character_data.gd).
    static constexpr Int MAGIC_ARMOR_ID = 6;
    // Burg Kroloc (Zeile 6012/6200-6212, siehe
    // docs/kroloc_castle_original_inventory.md Abschnitt 7.1): eigener
    // Tuertext statt der Schatzhoehlen-Drachenkrallen-Tuer. Die Tuer oeffnet
    // sich hier immer (T=1 wird VOR der Ruestungspruefung gesetzt) -- die
    // Ruestungspruefung liefert nur zusaetzlichen Flavourtext.
    inline static const String KROLOC_DUNGEON_ID = "kroloc_castle"_s;
    // Z. 6030/6207-6212 (`twnp`).
    static const TypedArray<String>& MSG_FOUND_HEAVY_DOOR_LINES();
    static const TypedArray<String>& MSG_KROLOC_ARMOR_REACTION_1_LINES();
    static const TypedArray<String>& MSG_KROLOC_ARMOR_REACTION_2_LINES();
    // Die Klaenge des SUCHEN (data/audio/sound_effect_events.json).
    //
    // Der Geheimgang bekommt einen Ton (Z. 6022 `GOSUB30050`), die Tuer ihrer
    // neun (Z. 6206 `FORI=1TO9:GOSUB30052:NEXT`, jeder mit gewuerfelter Tonhoehe
    // `40+FNR(50)`), und das Aufgehen einen weiteren -- aber **in den beiden
    // Dungeons einen VERSCHIEDENEN**: die Schatzhoehle ruft auf Z. 6220
    // `GOSUB30054`, Burg Kroloc auf Z. 6210 `GOSUB30050`. Deshalb zwei
    // Ereignisnamen und keine Kopie.
    //
    // `NICHTS.` (Z. 6090) ist stumm; die fuenf Punkte der Suchanimation (Z. 6000)
    // ebenfalls -- dort steht nur eine Warteschleife.
    inline static const String SOUND_SECRET_PASSAGE = "dungeon_search_finds_secret_passage"_s;
    inline static const String SOUND_MAGIC_DOOR_FOUND = "dungeon_magic_door_found"_s;
    static constexpr Int MAGIC_DOOR_FOUND_REPEATS = 9;
    inline static const String SOUND_TREASURE_CAVE_DOOR_OPENS = "treasure_cave_magic_door_opens"_s;
    inline static const String SOUND_KROLOC_DOOR_OPENS = "kroloc_magic_door_opens"_s;

    static TypedArray<String> search(
        Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, bool has_light, String dungeon_id = ""_s,
        TypedArray<String> sound_event_ids = TypedArray<String>(), Dictionary message_color_indices = Dictionary(),
        TypedArray<Int> key_pause_before_message = TypedArray<Int>(), TypedArray<Dictionary> stages = TypedArray<Dictionary>());
};

}  // namespace ddd
