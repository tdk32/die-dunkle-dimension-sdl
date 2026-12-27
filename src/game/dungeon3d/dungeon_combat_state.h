// Uebersetzt aus scripts/dungeon3d/dungeon_combat_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SpellCastResult;
class WeaponData;

// Kampfzustand und -logik der pseudo-3D-Dungeons (siehe
// docs/dungeon_combat_screen_analysis.md). Bewusst EIGENSTAENDIG neben
// CombatState, nicht als dessen Variante:
//
// - Es gibt **genau einen** Gegner (Original `M`/`ML`/`MG`, keine Arrays).
// - Es gibt **kein Kampffeld**: jeder Bewegungsversuch wird mit
//   "BEWEGEN...?" / "ERST KÄMPFEN!" abgewiesen (Z. 1130/1200). Damit
//   entfallen Position, Distanz, Sichtlinie, Geschossbahn und
//   Gegnerbewegung ersatzlos.
// - Die Meldungen sind anders umbrochen als auf der Weltkarte (schmaleres
//   Textfenster, siehe Analyse Abschnitt 5) -- sie duerfen NICHT aus
//   CombatState uebernommen werden.
// - Die Kampfwerte stammen aus der eigenen 32-Eintraege-Dungeontabelle
//   (DungeonMonsterStats), nicht aus CombatEnemyStats.
//
// Gemeinsam genutzt werden nur die bereits verifizierten, kampfsystem-
// unabhaengigen Bausteine: CombatEquipmentCalculator (Angriff/Parade/
// Ruestung/Schild des Spielers) und CombatStatusEffectService (Gift/
// Betaeubung). Trefferwurf- und Schadensformeln sind im Original identisch
// zur Weltkarte, nur die Tabellen unterscheiden sich.
//
// Verifiziert gegen `ddd.twnm.prg` (Schatzhoehle) Z. 1000-3260; der
// Kampfteil von `ddd.twnp.prg` (Burg Kroloc) ist damit zeilengleich.
class DungeonCombatState : public RefCounted {
    DDD_CLASS(DungeonCombatState, RefCounted)
public:
    static constexpr double VITALITY_COMBAT_MULTIPLIER = 1.5;  // Z. 1076 "ML=INT(1.5*PEEK(50628+M))"
    static constexpr Int POISON_FACTOR_MAX = 9;                // Z. 1640
    static constexpr double FLEE_VITALITY_THRESHOLD = 0.21;    // Z. 2020 "ML/... <.21"
    static constexpr Int FLEE_CHANCE_DENOMINATOR = 3;          // Z. 2020 "1=FNR(3)" -- 1/3, nicht 1/2 wie auf der Weltkarte
    static constexpr double MAGIC_ATTACK_CHANCE = 0.2;         // Z. 2910 "IFRND(TI)>.2GOTO2050"
    static constexpr Int KOBOLD_STEAL_DENOMINATOR = 3;         // Z. 2040 "FNR(3)=1"
    static constexpr Int STUN_TURNS_MIN = 2;                   // Z. 2410 "FNR(6)+1" -> 2..7
    static constexpr Int STUN_TURNS_MAX = 7;
    // Fest verdrahtete Original-Sonderfaelle (Z. 2030/2040), NICHT ueber
    // special_ability_id kodiert.
    static const TypedArray<Int>& MAGIC_ATTACK_MONSTER_INDICES();
    static constexpr Int KOBOLD_MONSTER_INDEX = 19;
    // Z. 2360 "J=PEEK(50788+M)": 1 = Vergiftung, jeder andere Wert > 0 =
    // Betaeubung. Anders als auf der Weltkarte wird der Effekt DIREKT aus der
    // Sonderfaehigkeit gelesen -- es gibt hier keinen Marker, dessen Farbe
    // entscheiden koennte.
    static constexpr Int ABILITY_POISON = 1;
    // Der Merker `ZZ` je Angriffszauber (Z. 4506/4556/4606/4808). Er entscheidet
    // in Z. 1210 `IFZZGOTO1310`, ob der Zauber die Trefferauflaesung des
    // normalen Angriffs durchlaeuft -- alle anderen Zauber gehen ueber Z. 1220
    // direkt in den Gegnerzug.
    static const Dictionary& SPELL_ZZ_BY_SPELL_ID();
    // Z. 1603 `IFZZTHENK=13:IFZZ>1THENK=.:IFZZ>2THENK=21:IFZZ>3THENK=13:IFZZ=5THENK=36`
    // -- kaskadierend zu lesen (in CBM-BASIC gilt alles hinter einem `THEN` nur,
    // wenn dessen Bedingung wahr war): ZZ=1 bleibt bei 13, ZZ=2 faellt auf 0,
    // ZZ=3 auf 21, ZZ=5 laeuft bis 36 durch. Ein `ZZ=4` gibt es nicht -- die
    // Kaskade hat dort eine Luecke, und kein Zauber setzt den Wert.
    static const Dictionary& SPELL_BASE_DAMAGE_BY_ZZ();
    // Z. 1510 `J=FNR(20):IFZZTHENJ=3`. Drei heisst: kein Fehlschlag (`J<=AT` ist
    // praktisch immer wahr), aber auch kein kritischer Treffer -- die
    // Sonderfaelle in Z. 1520-1522 verlangen `J<3`.
    static constexpr Int SPELL_FORCED_ATTACK_ROLL = 3;
    // Z. 1632/1640: nur `ZZ=2` (GIFT U. GALLE) erreicht die Vergiftungszeile,
    // und `1-(ZZ=2)` ist in BASIC `1-(-1) = 2`.
    static constexpr Int SPELL_POISON_ZZ = 2;
    static constexpr Int SPELL_POISON_AMOUNT = 2;
    // Z. 1632: das BLASROHR (Waffenindex 13) vergiftet um genau eins.
    static constexpr Int WEAPON_POISON_AMOUNT = 1;
    // Die vier Zauber, die im Kampf nur einen Statuszaehler setzen und `ZZ`
    // nicht anfassen (Z. 4264/4364/4408/4758) -- sie kosten den Zug trotzdem,
    // weil Z. 1220 in den Gegnerzug faellt. Die Dauer steht nicht hier, sondern
    // in CombatStatusEffectService.EFFECT_DURATIONS (13/13/23/13, dieselben
    // Zahlen wie im Weltkarten-Kampf).
    static const TypedArray<Int>& STATUS_SPELL_IDS();
    struct Phase {
        static constexpr Int UNINITIALIZED = 0;
        static constexpr Int PLAYER_TURN = 1;
        static constexpr Int VICTORY = 2;
        static constexpr Int DEFEAT = 3;
        static constexpr Int ESCAPED = 4;
        static constexpr Int MONSTER_FLED = 5;
        static const Dictionary& dictionary();
    };
    static constexpr Int COLOR_WHITE = 1;
    static constexpr Int COLOR_PURPLE = 4;
    static constexpr Int COLOR_YELLOW = 7;
    static constexpr Int COLOR_ORANGE = 8;
    static constexpr Int COLOR_LIGHT_RED = 10;
    static constexpr Int COLOR_LIGHT_GREEN = 13;
    static constexpr Int COLOR_LIGHT_BLUE = 14;
    // Ansage beim Kampfbeginn (Z. 1010/1070-1076): "<NAME>" / "GREIFT AN!" /
    // (Leerzeile) / "--- KONFLIKT ---" / (Leerzeile) / Ausruestungszeilen.
    // Die Ausruestungszeilen sind wortgleich zum Weltkarten-Kampf.
    // Die ersten Zeilen stehen allein, bis der Klang aus ist (Nr. 517).
    static constexpr Int ANNOUNCEMENT_LINE_COUNT = 3;
    // Die Tierregel der G64-Auflage (Nutzerentscheidung 2026-08-20, Beleg in
    // docs/original_edition_comparison.md Abschnitt 3.2). Der Dungeon schreibt
    // sie anders als die Weltkarte -- hier steht die Ausgabe VOR der
    // Punktezeile und ueberspringt sie, statt sie zu ueberschreiben:
    //
    //   G64 twnm/twnp 13101 IFPEEK(50820+M)=.THENSYS5681:PRINT"KEINE PUNKTE,{13}"
    //                       :SYS5681:PRINT"DA ES EIN TIER{13}"
    //   G64 twnm/twnp 13102 IFPEEK(50820+M)=.THENSYS5681:PRINT"WAR.":L=0:GOTO13130
    //
    // Drei Zeilen mit diesen Umbruechen, nicht die zwei der Weltkarte
    // (CombatState.ANIMAL_NO_POINTS_LINES) -- der Wortlaut ist derselbe, die
    // Zeilenteilung nicht.
    static const TypedArray<String>& ANIMAL_NO_POINTS_LINES();

    Int monster_index = -1;
    String monster_name;
    Int monster_graphic_id = -1;
    Int monster_color_index = -1;
    Dictionary monster_stats;
    Int monster_vitality = 0;
    Int monster_vitality_max = 0;
    // **Der Nenner der beiden Verhaeltnisrechnungen ist der TABELLENwert, nicht
    // das Kampfmaximum** (Abweichung Nr. 138). Z. 1076 setzt
    // `ML=INT(1.5*PEEK(50628+M))`, aber Z. 1620 und Z. 2020 teilen beide durch
    // `PEEK(50628+M)` selbst:
    //
    //   1620 SYS5681:L=ML/PEEK(50628+M):IFL>.8THENPRINT"KAUM{13}"...
    //   2020 Z1=1:IFML/PEEK(50628+M)<.21AND1=FNR(3)GOTO2800
    //
    // Das Verhaeltnis startet also bei **1,5** und faellt bis 0 -- deshalb sagt
    // das Original ueber die erste Kampfhaelfte hinweg "KAUM ANGEKRATZT." und
    // laesst das Monster erst bei 14 % seiner Kampfvitalitaet fliehen, nicht bei
    // 21 %. Der Port teilte bis zum 2026-08-21 durch `monster_vitality_max` und
    // lag damit um den Faktor 1,5 daneben.
    Int monster_vitality_table_value = 0;
    Int monster_poison_factor = 0;
    Ref<CharacterData> character;
    Int phase = Phase::UNINITIALIZED;
    bool combat_finished = false;
    bool victory = false;
    bool defeat = false;
    bool escaped = false;
    bool monster_fled = false;
    // Nachladezaehler `LD` der Fernwaffen (Z. 1070 `LD=2`, Z. 1300/1900, Z. 1310,
    // Z. 1315, Z. 2000 `LD=LD+1`). Der Dungeonkampf fuehrt ihn wortgleich zum
    // Weltkarten-Kampf, deshalb dieselben Konstanten und dieselben
    // Zustandsuebergaenge aus CombatAmmunitionService -- nur ohne
    // CombatActorState, den es hier nicht gibt (ein Gegner, kein Kampffeld).
    // Siehe docs/combat_turn_head_analysis.md Abschnitt 5.
    Int ranged_load_state = 0;
    Int dungeon_level_number = 1;
    // Stufe des Siegesgoldes (Z. 1710). Der Dungeon setzt sie nach dem Standfeld,
    // siehe LootRollService.dungeon_gold_level() (Nr. 531).
    Int gold_level = 1;
    Int experience_awarded = 0;
    Int experience_penalty = 0;
    Int gold_awarded = 0;
    // Meldungen der zuletzt verarbeiteten Aktion (Spielerzug UND direkt
    // anschliessender Gegnerzug, in Bildschirmreihenfolge).
    TypedArray<String> last_messages;
    // Die Farben zu `last_messages` (Abweichung Nr. 383): `{from, color_index}`,
    // gueltig ab dieser Zeile bis zur naechsten Spanne -- wie im Original, wo ein
    // Farbbyte bis zum naechsten gilt. Zeilen vor der ersten Spanne sind weiss
    // (`{05}` der Eingabezeile, Z. 1109). Dieselbe Bauform wie
    // `CombatActionResult.messages_color_spans` (Nr. 286).
    TypedArray<Dictionary> last_message_color_spans;
    // Bildschirmblitze der letzten Aktion in Reihenfolge (Analyse Abschnitt 4:
    // POKE53281,<n>) -- reine Praesentationsangabe. Bewusst eine LISTE, weil
    // ein Zug mehrere Blitze erzeugen kann: erst der Spielertreffer, danach im
    // selben Durchlauf der Gegnertreffer.
    // 6 = kritischer Treffer, 5 = normaler Treffer, 2 = Gegnertreffer,
    // 1 = Gegnermagie, 8 = Koboldklau.
    TypedArray<Int> last_flash_color_indices;
    // Die Schritte der letzten Aktion, je mit optionalem Klang und optionalem
    // Blitz: `{"sound_event_id": String, "flash_color_index": int}`,
    // `flash_color_index == -1` heisst "kein Blitz".
    //
    // Bewusst EINE Liste von Paaren statt zweier paralleler Listen: die beiden
    // sind naemlich NICHT deckungsgleich. Im Original haben nur drei der sechs
    // Kampfausgaenge eine Farbe --
    //
    //   1512  PRINT"VERFEHLT!";:GOSUB30050              Klang, kein Blitz
    //   1540  GOSUB30052:PRINT"HAT PARIERT."            Klang, kein Blitz
    //   1520  IFJ<3THEN...:POKE53281,6:GOSUB30054       beides
    //   1600  PRINT"IST ";:POKE53281,5:GOSUB30054       beides
    //   2330  GOSUB30052:...PRINT"DU PARIERST."         Klang, kein Blitz
    //   2340  POKE53281,2:GOSUB30054                    beides
    //
    // -- wer sie als zwei Listen fuehrt und nach Position paart, haengt den
    // falschen Klang an den falschen Blitz.
    TypedArray<Dictionary> last_combat_steps;
    Ref<RandomNumberGenerator> _rng;

    DungeonCombatState();
    void _append_step(String sound_event_id, Int flash_color_index = -1);
    void _begin_step(TypedArray<String> messages = TypedArray<String>());
    void _say(Int color_index, TypedArray<String> lines);
    bool initialize(Int index, Ref<CharacterData> p_character, Int level_number, Ref<RandomNumberGenerator> rng);
    TypedArray<String> build_encounter_messages();
    TypedArray<String> attempt_move();
    TypedArray<String> wait_turn();
    TypedArray<String> attempt_unknown_command();
    bool is_player_stunned();
    TypedArray<String> skip_stunned_turn();
    TypedArray<String> consume_turn_without_action();
    TypedArray<String> attack();
    TypedArray<String> cast_spell(Int spell_id, Ref<SpellCastResult> cast_result);
    void _resolve_player_hit(Int spell_zz, Ref<WeaponData> weapon);
    TypedArray<String> flee();
    Int _roll_weapon_damage(Int base_damage);
    Int _vitality_reference();
    TypedArray<String> _injury_lines();
    void _apply_hit_poison(Int spell_zz, Ref<WeaponData> weapon);
    void _kill_monster(Int experience_divisor = 1);
    bool keeps_last_key();
    void _finish_victory(bool rewards_allowed);
    void _begin_player_turn();
    void _process_monster_turn();
    void _run_monster_turn();
    void _monster_flees();
    bool _try_magic_attack();
    void _kobold_steals_food();
    Int _roll_fnr(double span);
    void _resolve_monster_attack();
    void _apply_hit_side_effect();
    void _apply_stun(String message);
};

}  // namespace ddd
