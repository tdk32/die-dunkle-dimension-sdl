// Uebersetzt aus scripts/magic/spell_casting_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SpellCastQuote;
class SpellCastRequest;
class SpellCastResult;
class SpellData;

// Zentrale pruefende Schicht fuer Zauberwirkung. Keine UI. CombatState
// bleibt fuer bestehende Kampfzustandsmutationen zustaendig, nutzt diese
// Klasse fuer Reihenfolge, Atomaritaet und Diagnosestruktur.
class SpellCastingService : public RefCounted {
    DDD_CLASS(SpellCastingService, RefCounted)
public:
    inline static const String CONTEXT_COMBAT = "combat"_s;
    inline static const String CONTEXT_WORLD = "world"_s;
    // BEWUSSTE ABWEICHUNG vom Original, vom Nutzer am 2026-08-09 bestaetigt:
    // kein Stadttreiber kennt die Taste `Z`. `U$="Z"` kommt in twnd-twnj
    // ueberhaupt nicht vor, die Taste faellt dort in den `WIE BITTE..?`-Zweig
    // (Beleg: docs/non_combat_spell_world_effects_analysis.md Abschnitt 1.1;
    // die Treffer auf `ZAUBERSPRUCH` in twnd-twnh Z. 3011 gehoeren zum
    // Zauberlehrer-Dialog, nicht zu einem Menue). Entfernen waere ein
    // sichtbarer Funktionsverlust -- in der Stadt liesse sich dann gar nicht
    // mehr zaubern, auch nicht heilen. Siehe
    // docs/non_combat_spell_world_effects_implementation.md Abschnitt 4.
    inline static const String CONTEXT_CITY = "city"_s;
    inline static const String CONTEXT_DUNGEON = "dungeon"_s;
    inline static const String CONTEXT_MAGIC_ORDER = "magic_order"_s;
    // Der Ego-3D-Dungeon INNERHALB der Kampfschleife (twnm/twnp Z. 1137
    // `IFU$="Z"THENH=1:ZZ=0:GOSUB4000:GOTO1210`). Dieselbe Unterroutine wie
    // CONTEXT_DUNGEON -- der einzige Unterschied ist `H`/`KP`, und die beiden
    // sind immer gleich (`KP=.` in Z. 100, `KP=1` in Z. 1100), weshalb hier EIN
    // Kontext genuegt und kein zweiter Merker daneben.
    //
    // Bewusst ein EIGENER Kontext statt eines Schalters an CONTEXT_DUNGEON: die
    // Erkundung laesst nur `non_combat_only`/`both` zu, die Kampfschleife nur
    // `combat_only`/`both` -- zwei verschiedene Zulassungsregeln fuer denselben
    // Ort. Der Erkundungsfall bleibt dadurch unberuehrt.
    inline static const String CONTEXT_DUNGEON_COMBAT = "dungeon_combat"_s;
    // Z. 4041 `IFJ=5ORJ=12ORJ=13ORJ=8ORJ=16GOTO4060` -- eine ORTSregel, keine
    // Kampfregel: diese fuenf Zauber sind im Ego-3D-Dungeon ueberhaupt nicht
    // zauberbar, weder in der Erkundung noch im Kampf. In der Erkundung faellt
    // dieselbe Menge schon anders heraus (8/12/13/16 sind `combat_only`, 5 wird
    // in NonCombatSpellConversation abgefangen); im Kampf braucht es die Liste,
    // weil `combat_only` sie sonst durchliesse.
    //
    // Der Tabelleneintrag "J=13 -> 4050" waere eine Endlosschleife (4050 -> 4052
    // -> 4050) und ist durch genau diese Zeile unerreichbar -- toter Code im
    // Original, kein nachzubauendes Verhalten.
    static const TypedArray<Int>& DUNGEON_BLOCKED_SPELL_IDS();
    // Klang je Zauber auf der WELTKARTE. Die Reihenfolge IST die Sprungtabelle
    // des Originals (Stufe A4, siehe
    // docs/sound_effect_event_mapping_implementation.md Abschnitt 5.4 -- eine
    // Sprungliste bleibt eine Liste und wird kein `match`-Block):
    //
    //   300 ...IFJ<9THENONJGOTO302,307,321,312,302,337,342,326
    //   301 ONJ-8GOTO346,353,357,366,361,370,374,378
    //
    // `J` ist `ASC(U$)-64`, also A..P = 1..16 -- dieselbe Nummerierung wie
    // `SpellData.id`, deshalb greift `spell_id - 1` den Eintrag direkt ab.
    //
    // ACHTUNG, die Liste ist NICHT nach Zeilennummern sortiert: der zwoelfte
    // Eintrag springt nach Z. 366, der dreizehnte nach Z. 361. Wer sie der Reihe
    // nach den aufsteigenden Zeilen zuordnet, vertauscht FLAMMENSPUR und
    // FURCHTFLUCH.
    //
    // Zwei Eintraege sind leer, und das ist kein Loch in der Zuordnung: J=1
    // (MAG. LICHT) und J=5 (BANNBRECHER) springen beide nach Z. 302, und die
    // druckt nur "WOZU JETZT?" -- auf der Weltkarte sind sie stumm.
    static const TypedArray<String>& WORLD_CAST_SOUND_EVENTS();
    // Z. 304: `SYS6041:PRINT"GELINGT NICHT!":POKES+5,10:POKES+4,33:FORI=0TO45...`
    // -- ein einziger Fehlschlagklang fuer alle Zauber, weil jeder Zweig mit
    // `IFFNR(20)>CHGOTO304` dorthin springt.
    inline static const String WORLD_CAST_FAILED_SOUND_EVENT = "world_spell_fails"_s;
    // Klang je Zauber im EGO-DUNGEON. Eine zweite Sprungtabelle, und sie ist
    // NICHT deckungsgleich mit der der Weltkarte:
    //
    //   4050 IFJ<9THENONJGOTO4120,4150,4250,4200,4060,4350,4400,4060
    //   4052 ONJ-8GOTO4500,4550,4600,4060,4050,4750,4800,4060
    //
    // Die Unterschiede zur Weltkarte, jeder einzeln belegt:
    //
    // - **MAG. LICHT klingt hier**, auf der Weltkarte nicht (dort geht J=1 nach
    //   Z. 302 "WOZU JETZT?"). Genau umgekehrt bei TOTENBANN (J=8), FLAMMENSPUR
    //   (J=12), FURCHTFLUCH (J=13) und MAG. BOMBE (J=16): die sperrt Z. 4041
    //   schon vor der Tabelle.
    // - **Die Reihenfolge ist eine andere**: J=3 springt nach 4250
    //   (SCHUTZSCHILD), J=4 nach 4200 (WUNDERHEILUNG) -- auf der Weltkarte
    //   liegen dieselben zwei Zauber in umgekehrter Zeilenfolge.
    static const TypedArray<String>& DUNGEON_CAST_SOUND_EVENTS();
    // Z. 4091, dieselbe Bauform wie twna Z. 304.
    inline static const String DUNGEON_CAST_FAILED_SOUND_EVENT = "dungeon_spell_fails"_s;
    // Z. 299 (`twna`) bzw. Z. 4046 (`twnm`/`twnp`), wortgleich:
    //
    //   NEXT:PRINT"{81}DU KONZENTRIERST":SYS5681:PRINT"DICH...":SYS5681
    //
    // Zwei Zeilen, orange (`{81}` -- die zweite traegt kein eigenes Farbbyte und
    // erbt sie, siehe [[reference_a_petscii_colour_lasts_until_the_next_one]]).
    // Sie stehen NACH der Zutatenpruefung und VOR dem Verbrauch: wer sie sieht,
    // hat die Zutaten noch, verliert sie aber im selben Atemzug.
    static const TypedArray<String>& CONCENTRATION_MESSAGES();
    // Der Bannbrecher am Sonderort ist eine EIGENE Routine, nicht das
    // Zaubermenue aus Z. 291/4000 -- `twnk` Z. 3006-3016, in `twnl` und `twnq`
    // zeilengleich. Sie weicht in vier Punkten ab:
    //
    //   3006 IFPEEK(49308)=.THEN"DU KANNST DEN"/"SPRUCH NICHT!"   andere Worte
    //   3008 IFAS<30THEN"ZU WENIG"/"ASTRALENERGIE!"               anderer Text,
    //                                                             und VOR den Zutaten
    //   3010 IF...THEN"ZU WENIG ZUTATEN"                          EINE Zeile
    //   3012/3014 Zutaten und Astral abziehen
    //   3016 "DU KONZENTRIERST"/"DICH..."                         DANACH, nicht davor
    //
    // Es gibt hier auch keine Zaubernamenszeile: Z. 3000-3002 nennt den
    // Bannbrecher stattdessen im Fliesstext. Ein Abbruch kostet an diesen drei
    // Orten deshalb NICHTS -- anders als im allgemeinen Zaubermenue.
    static const Dictionary& MAGIC_ORDER_BLOCK_MESSAGES();
    // Sperrgruende aus `_late_context_block()` -- sie stehen absichtlich nicht in
    // `EARLY_BLOCK_REASONS`: die Zutaten sind verbraucht.
    inline static const String LATE_BLOCK_OUTSIDE_COMBAT = "outside_combat"_s;
    inline static const String LATE_BLOCK_LIGHT_IN_COMBAT = "magic_light_in_dungeon_combat"_s;
    // Die Sperrgruende, die im Original VOR der Konzentrationsmeldung liegen
    // (Z. 293-298 bzw. Z. 4020-4045). Alles danach kostet bereits Zutaten.
    static const TypedArray<String>& EARLY_BLOCK_REASONS();
    // Z. 4126: `POKE53281,7:FORI=1TO9:GOSUB30050:NEXT:POKE53281,0` -- MAG. LICHT
    // ist der einzige Dungeonzauber, dessen Klang eine ZAEHLSCHLEIFE ist. Alle
    // anderen zehn stehen als eigene Klangzeile da.
    static constexpr Int DUNGEON_MAG_LICHT_SOUND_REPEATS = 9;

    static bool _blank_line_before_late_exit(String usage_context);
    static TypedArray<String> dungeon_cast_sound_events(Int spell_id);
    static String bannbrecher_sound_event(String special_location_id);
    static String world_cast_sound_event(Int spell_id);
    static Ref<SpellCastQuote> quote(Ref<SpellCastRequest> request, Ref<CharacterData> character = nullptr);
    static Ref<SpellCastResult> begin_cast(Ref<SpellCastRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    static TypedArray<String> _block_messages(Ref<SpellCastRequest> request, String reason, TypedArray<String> fallback);
    static TypedArray<String> _spell_prologue(Ref<SpellCastQuote> quote_result);
    static TypedArray<String> _with_prologue(Ref<SpellCastQuote> quote_result, TypedArray<String> tail, bool blank_line = false);
    static String _late_context_block(Ref<SpellData> spell, Ref<SpellCastRequest> request);
    static bool _is_context_valid(Ref<SpellData> spell, String usage_context);
    static Int _astral_cost_for_request(Ref<SpellData> spell, Ref<SpellCastRequest> request);
    static Dictionary _ingredient_snapshot(Ref<CharacterData> character, TypedArray<Int> ingredient_ids);
    static TypedArray<Dictionary> _ingredient_delta(Dictionary before, Ref<CharacterData> character, TypedArray<Int> ingredient_ids);
    static bool _is_target_required(Ref<SpellData> spell);
    static bool _requires_combat_target_resolution(Ref<SpellData> spell);
    static String _combat_precondition_block(Ref<SpellData> spell, Ref<CharacterData> character);
};

}  // namespace ddd
