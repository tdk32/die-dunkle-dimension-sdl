// Uebersetzt aus scripts/dungeon3d/dungeon_transition_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonMapData;
class DungeonRuntimeState;

// Leiterwechsel (Original Zeile 900-930, siehe
// docs/original_3d_dungeon_map_format.md Abschnitt 5) und Ausgang zur
// Weltkarte. Reine Logik, kein Node, kein Szenenwechsel -- der Aufrufer
// (dungeon_3d_controller.gd) entscheidet, ob/wann tatsaechlich
// `change_scene_to_file()` ausgeloest wird.
//
// Korrektur (Nutzerfeststellung + vollstaendige Detokenisierung von
// ddd.twnm.prg Zeile 900-930, siehe Quelldoku Abschnitt 5): es gibt
// KEINEN "Doppelsprung"-Sonderfall. Eine fruehere Analyse-Iteration las
// `IF PEEK(P-144)=3 THEN P=P-288` fälschlich als Pruefung der NEUEN
// Zielzelle -- tatsaechlich ist `P` zu diesem Zeitpunkt bereits um 144
// erhoeht, `P-144` ist also schlicht die URSPRUENGLICHE Zelle (vor dem
// Wechsel). Die Zeile bestimmt nur die Zugrichtung (war die Startzelle
// eine "Leiter hoch"? Dann Vorzeichen umkehren) und den Anzeigetext
// ("HINAB" per Cursor-Links-Ueberschreibung zu "HINAUF" umgebaut) -- sie
// loest niemals einen zweiten Ebenenwechsel aus. Live durch einen echten
// Leiterabstieg in VICE bestaetigt (Schatzhoehle Gewoelbe 1 -> Gewoelbe 2,
// nicht Gewoelbe 3).
class DungeonTransitionService : public RefCounted {
    DDD_CLASS(DungeonTransitionService, RefCounted)
public:
    inline static const String RESULT_MOVED = "level_changed"_s;
    inline static const String RESULT_EXITED = "exited_to_overworld"_s;
    inline static const String RESULT_NOT_A_LADDER = "not_a_ladder"_s;
    inline static const String MSG_NOT_A_LADDER = "NICHT HIER!"_s;
    inline static const String MSG_UP = "HINAUF"_s;
    inline static const String MSG_DOWN = "HINAB"_s;
    // Z. 900-930 druckt VIER Zeilen, nicht eine. Frueher stand hier nur
    // "HINAUF"/"HINAB" -- die Aktionszeile, der Einleitungssatz und die
    // Zielangabe fehlten ganz.
    //
    //   900  KLETTERN                      (Aktionswort)
    //   900  {96}NICHT HIER!               (nur wenn keine Leiter)
    //   910  {9E}DU KLETTERST DIE
    //   920  LEITER HINAB                  ({9D}UF macht daraus HINAUF)
    //   930  NACH GEWÖLBE 2.               ({9D} frisst das Leerzeichen, das
    //                                       BASIC hinter die Zahl setzt)
    //
    // Z. 920 ist der bekannte Ueberschreibtrick: "LEITER HINAB" steht schon,
    // dann setzt ein CRSR-LEFT den Cursor auf das "B" und "UF" ueberschreibt
    // es. Nachgebaut wird das BILDSCHIRMERGEBNIS, nicht die Druckreihenfolge
    // (siehe [[reference_a_cursor_up_in_a_print_is_a_correction]]).
    inline static const String MSG_CLIMB_ACTION = "KLETTERN"_s;
    inline static const String MSG_CLIMB_LEAD_IN = "DU KLETTERST DIE"_s;
    inline static const String MSG_LADDER_PREFIX = "LEITER "_s;
    // Z. 930 `PRINT"NACH GEWÖLBE"J"{9D}."`. Der Name kommt aus den Kartendaten
    // (`DungeonMapData.level_name_prefix`), die Nummer ist die `gewoelbe_nr`
    // der ZIELebene -- dieselbe, die im Namensbanner steht.
    inline static const String MSG_TARGET_FORMAT = "NACH %s %d."_s;
    // KORRIGIERT 2026-08-13: hier stand "DU VERLÄSST DIE SCHATZHÖHLE." -- ein
    // erfundener Satz. Das Wort **SCHATZHÖHLE kommt in keinem der 18
    // Ortstreiber vor**. Das Original druckt beim Verlassen (twnm/twnp Z. 950,
    // erreicht aus Z. 940 `IFJTHEN…`, also nur von der obersten Ebene):
    //
    //     950 SYS5681:PRINT"{91}{9E}NACH DRAUSSEN. {13}":…
    //
    // `{9E}` ist Gelb, hier IngameScreen.PROMPT_COLOR (Farbzuordnung ueber
    // IngameScreen._LINE_COLOR_OVERRIDES). Das vorangestellte `{91}` (CRSR UP)
    // ueberschreibt die Zeile "NACH GEWÖLBE 0." aus Z. 930 -- der Spieler
    // sieht sie nie, deshalb steht sie auch hier nicht.
    inline static const String MSG_EXIT = "NACH DRAUSSEN."_s;
    // Z. 930 druckt die Gewoelbenummer auch beim Ausgang: `J` ist dann 0.
    static constexpr Int EXIT_LEVEL_NUMBER = 0;
    // Z. 960, je Zeile Tageslicht -- am Original gemessen (Nr. 375).
    static constexpr double EXIT_LIGHT_ROW_SECONDS = 0.028;
    // Z. 970 `FORI=0TO4E3:NEXT` -- 4001 Durchlaeufe der in Nr. 233 gemessenen
    // Schleife.
    static constexpr double EXIT_HOLD_SECONDS = 4.218;

    String last_message;
    // Die volle Zeilenfolge aus Z. 900-930. `last_message` bleibt die LETZTE
    // davon, damit die bestehenden Aufrufer und Tests unveraendert lesen
    // koennen.
    TypedArray<String> last_messages;

    String _finish(TypedArray<String> lines, String outcome);
    String _ladder_word(Int tile_code);
    String _blocked();
    String try_climb(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state);
    String _exit(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Int tile_code);
};

}  // namespace ddd
