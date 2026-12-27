#include "game/dungeon3d/dungeon_combat_state.h"

#include "game/character/character_data.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_equipment_calculator.h"
#include "game/combat/combat_equipment_values.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/dungeon3d/dungeon_flash_timing.h"
#include "game/dungeon3d/dungeon_monster_stats.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/loot/gold_service.h"
#include "game/loot/loot_roll_service.h"
#include "game/magic/astral_service.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/progression/progression_service.h"

namespace ddd {

const Dictionary& DungeonCombatState::Phase::dictionary() {
    static const Dictionary value = dict(
        {{"UNINITIALIZED"_s, UNINITIALIZED},
         {"PLAYER_TURN"_s, PLAYER_TURN},
         {"VICTORY"_s, VICTORY},
         {"DEFEAT"_s, DEFEAT},
         {"ESCAPED"_s, ESCAPED},
         {"MONSTER_FLED"_s, MONSTER_FLED}});
    return value;
}

DungeonCombatState::DungeonCombatState() {
    ranged_load_state = CombatAmmunitionService::INITIAL_LOAD_STATE;
}

const TypedArray<Int>& DungeonCombatState::MAGIC_ATTACK_MONSTER_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({
        11, 23, 29  // ZAUBERER, DÄMON, BALROG
    });
    return value;
}

const Dictionary& DungeonCombatState::SPELL_ZZ_BY_SPELL_ID() {
    static const Dictionary value = dict({
        {9, 1},  // DONNERKEIL     Z. 4506

        {10, 2},  // GIFT U. GALLE  Z. 4556

        {11, 3},  // FEUERBALL      Z. 4606

        {15, 5}  // TODESBLITZ     Z. 4808
    });
    return value;
}

const Dictionary& DungeonCombatState::SPELL_BASE_DAMAGE_BY_ZZ() {
    static const Dictionary value = dict({{1, 13}, {2, 0}, {3, 21}, {5, 36}});
    return value;
}

const TypedArray<Int>& DungeonCombatState::STATUS_SPELL_IDS() {
    static const TypedArray<Int> value = array_of<Int>({3, 6, 7, 14});
    return value;
}

// Ein Kampfschritt. `flash_color_index` -1 = keine Farbe (der Regelfall).
void DungeonCombatState::_append_step(String sound_event_id, Int flash_color_index) {
    last_combat_steps.append(dict({{"sound_event_id"_s, sound_event_id}, {"flash_color_index"_s, flash_color_index}}));
    if (flash_color_index >= 0) {
        last_flash_color_indices.append(flash_color_index);
    }
}

// Leert die Ausgabe der vorigen Aktion.
void DungeonCombatState::_begin_step(TypedArray<String> messages) {
    last_messages = messages.duplicate();
    last_message_color_spans = TypedArray<Dictionary>();
    last_flash_color_indices = TypedArray<Int>();
    last_combat_steps = TypedArray<Dictionary>();
}

// Haengt Zeilen an, vor deren erster das Original ein Farbbyte druckt.
void DungeonCombatState::_say(Int color_index, TypedArray<String> lines) {
    last_message_color_spans.append(dict({{"from"_s, last_messages.size()}, {"color_index"_s, color_index}}));
    last_messages.append_array(lines);
}

bool DungeonCombatState::initialize(Int index, Ref<CharacterData> p_character, Int level_number, Ref<RandomNumberGenerator> rng) {
    monster_stats = DungeonMonsterStats::get_stats(index);
    if (monster_stats.is_empty() || p_character == nullptr || rng == nullptr) {
        phase = Phase::UNINITIALIZED;
        return false;
    }
    monster_index = index;
    monster_name = to_string(monster_stats.get("name"_s, "MONSTER"_s)).to_upper();
    monster_graphic_id = to_int(monster_stats.get("graphic_id"_s, -1));
    monster_color_index = to_int(monster_stats.get("color_index"_s, 1));
    // Z. 1076: die Kampfvitalitaet ist das 1,5-fache des Tabellenwerts.
    monster_vitality_table_value = to_int(monster_stats.get("vitality_max"_s, 0));
    monster_vitality_max = Int(VITALITY_COMBAT_MULTIPLIER * double(monster_vitality_table_value));
    monster_vitality = monster_vitality_max;
    monster_poison_factor = 0;
    // Z. 1070 "LD=2" -- die erste Runde darf sofort schiessen.
    ranged_load_state = CombatAmmunitionService::INITIAL_LOAD_STATE;
    character = p_character;
    dungeon_level_number = maxi(level_number, 1);
    gold_level = dungeon_level_number;
    _rng = rng;
    phase = Phase::PLAYER_TURN;
    combat_finished = false;
    victory = false;
    defeat = false;
    escaped = false;
    monster_fled = false;
    experience_awarded = 0;
    experience_penalty = 0;
    gold_awarded = 0;
    _begin_step();
    // Z. 1076 faellt auf Z. 1100 durch: der erste Spielerzug beginnt mit
    // demselben `GOSUB3500` wie jeder spaetere. In der Praxis ein Leerlauf,
    // weil alle sieben Zaehler ausserhalb des Kampfes 0 sind (Z. 99 raeumt sie
    // ab, und die vier Statuszauber sind ausserhalb des Kampfes gesperrt) --
    // steht hier trotzdem, damit der Zyklus vollstaendig ist.
    _begin_player_turn();
    return true;
}

TypedArray<String> DungeonCombatState::build_encounter_messages() {
    // Z. 1012/1016: zwei Stimmen, gegenlaeufige Rampe -- der Klang steht
    // zwischen "GREIFT AN!" (Z. 1010) und "--- KONFLIKT ---". Er gehoert in
    // die Schrittliste, damit die Steuerung ihn auf demselben Weg spielt wie
    // alle anderen Kampfklaenge.
    _begin_step();
    _append_step("dungeon_combat_encounter_starts"_s);
    _say(COLOR_YELLOW, array_of<String>({monster_name, "GREIFT AN!"_s, ""_s}));
    _say(COLOR_WHITE, array_of<String>({"--- KONFLIKT ---"_s, ""_s}));
    _say(COLOR_YELLOW, array_of<String>({"DU BENUTZT"_s}));
    Ref<WeaponData> weapon = character != nullptr ? EquipmentCatalog::get_weapon(character->equipped_weapon_id) : Ref<WeaponData>(nullptr);
    Ref<ArmorData> armor = character != nullptr ? EquipmentCatalog::get_armor(character->equipped_armor_id) : Ref<ArmorData>(nullptr);
    Ref<ShieldData> shield = character != nullptr && character->equipped_shield_id >= 0
                                 ? EquipmentCatalog::get_shield(character->equipped_shield_id)
                                 : Ref<ShieldData>(nullptr);
    last_messages.append("%s,"_s % (weapon != nullptr ? weapon->item_name : "?"_s));
    String armor_name = armor != nullptr ? armor->item_name : "?"_s;
    if (shield != nullptr) {
        last_messages.append("%s,"_s % armor_name);
        last_messages.append("%s."_s % shield->item_name);
    } else {
        last_messages.append("%s."_s % armor_name);
    }
    // Z. 1076 `PRINT".":SYS5681`, dann Z. 1100 noch ein `SYS5681`.
    last_messages.append(""_s);
    return last_messages;
}

// Bewegungsversuch (Z. 1130 -> 1200). Verbraucht originalgetreu einen Zug
// (GOTO2000 = Gegnerzug), obwohl nichts passiert.
TypedArray<String> DungeonCombatState::attempt_move() {
    _begin_step(array_of<String>({"BEWEGEN...?"_s}));
    _say(COLOR_YELLOW, array_of<String>({"ERST KÄMPFEN!"_s}));
    _process_monster_turn();
    return last_messages;
}

// Leertaste (Z. 1134 `IFU$=" "THENZ=666:GOTO1110`). Sie setzt den
// Leerlaufzaehler ueber die Schwelle und faellt damit in Z. 1110
// (`IFZ>600THENPRINT"WARTEN...":GOTO2000`) -- dieselbe Meldung und derselbe
// Zugverbrauch wie beim Ablauf der Zaehlschleife. Bis 2026-08-12 antwortete
// dieser Port hier mit "WIE BITTE..?".
TypedArray<String> DungeonCombatState::wait_turn() {
    _begin_step(array_of<String>({"WARTEN..."_s}));
    _process_monster_turn();
    return last_messages;
}

// Unbekannte Taste (Z. 1190) -- ebenfalls zugverbrauchend.
TypedArray<String> DungeonCombatState::attempt_unknown_command() {
    _begin_step(array_of<String>({"WIE BITTE..?"_s}));
    _process_monster_turn();
    return last_messages;
}

// Z. 1108: eine Betaeubung steht VOR der Eingabeschleife und sperrt damit
// JEDE Taste, nicht nur den Angriff.
bool DungeonCombatState::is_player_stunned() {
    return character != nullptr && character->stunned;
}

// Z. 1108 `IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO2000` -- der Zug ist
// verbraucht, der Gegner kommt trotzdem dran.
TypedArray<String> DungeonCombatState::skip_stunned_turn() {
    _begin_step();
    _say(COLOR_PURPLE, array_of<String>({"DU BIST BETÄUBT."_s}));
    _process_monster_turn();
    return last_messages;
}

// Waffenwechsel (Z. 1136) und Inventur (Z. 1140) enden beide auf `GOTO2000`
// -- anders als im Weltkarten-Kampf, wo dieselben zwei Tasten mit `GOTO153`
// an den Eingabepunkt zurueckkehren und den Zug NICHT kosten (siehe
// CombatFieldController._perform_weapon_change()). Im Dungeon kostet jeder
// Menueausgang den Zug; dasselbe gilt fuer jeden Abbruch des Zaubermenues
// (Analyse Abschnitt 7, Regel 7).
TypedArray<String> DungeonCombatState::consume_turn_without_action() {
    _begin_step();
    if (phase != Phase::PLAYER_TURN || character == nullptr || _rng == nullptr) {
        return last_messages;
    }
    _process_monster_turn();
    return last_messages;
}

// Spielerangriff (Z. 1300-1660).
TypedArray<String> DungeonCombatState::attack() {
    _begin_step();
    if (phase != Phase::PLAYER_TURN || character == nullptr || _rng == nullptr) {
        return last_messages;
    }
    if (character->stunned) {
        return skip_stunned_turn();
    }
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(character->equipped_weapon_id);
    // Z. 1300 `IF(WA>10ANDWA<16)ORWA=17THENIFLD<2GOTO1900`, Z. 1900
    // `LD=1:PRINTW$(WA);:SYS5681:PRINT"LADEN..."`. Die Sperre steht VOR der
    // "ATTACKE MIT"-Zeile: eine Nachladerunde meldet nur den Waffennamen und
    // "LADEN...". Netto feuert eine Fernwaffe damit jede zweite Runde.
    // `weapon == null` (unbekannter Index) faellt hier bewusst NICHT in die
    // Sperre: Z. 1300 prueft den Waffenindex, ein unbekannter liegt nicht im
    // Nachladebereich 11-15/17.
    if (weapon != nullptr && !CombatAmmunitionService::can_fire_state(ranged_load_state, weapon)) {
        ranged_load_state = CombatAmmunitionService::RELOADING;
        last_messages.append(weapon->item_name);
        last_messages.append("LADEN..."_s);
        _process_monster_turn();
        return last_messages;
    }
    // Z. 1301, nur auf dem Angriffsweg -- der Zauber springt aus Z. 1210
    // direkt nach 1310 und hat deshalb KEINE "ATTACKE MIT"-Zeile.
    last_messages.append("ATTACKE MIT"_s);
    last_messages.append(weapon != nullptr ? weapon->item_name : "?"_s);
    _resolve_player_hit(0, weapon);
    return last_messages;
}

// Zauberwirkung im Dungeonkampf (Z. 1137 -> 4000-4808 -> Z. 1210).
//
// `cast_result` kommt aus SpellCastingService/NonCombatSpellController: die
// Kenntnispruefung, der Zutatenverbrauch, der Astralabzug und der
// Charismawurf sind dort bereits gelaufen, ebenso die Wirkung der beiden
// Zauber ohne Kampfbezug (GIFT NEUTRAL., WUNDERHEILUNG). Hier steht nur, was
// die KAMPFSCHLEIFE danach tut -- also genau der Teil ab Z. 1210.
//
// Der Zug ist in JEDEM Fall verbraucht: ein Fehlschlag, ein abgewiesener
// Zauber und selbst ein leeres Menue ("KEINER") kehren ueber Z. 1220 in den
// Gegnerzug zurueck. Es gibt keinen kostenlosen Ausstieg.
TypedArray<String> DungeonCombatState::cast_spell(Int spell_id, Ref<SpellCastResult> cast_result) {
    _begin_step();
    if (phase != Phase::PLAYER_TURN || character == nullptr || _rng == nullptr) {
        return last_messages;
    }
    if (cast_result != nullptr && cast_result->success) {
        if (STATUS_SPELL_IDS().has(spell_id)) {
            // Z. 4264/4364/4408/4758 setzen nur einen Zaehler und kehren
            // zurueck -- `ZZ` bleibt 0, Z. 1220 faellt in den Gegnerzug.
            Ref<SpellData> spell = SpellCatalog::get_spell(spell_id);
            if (spell != nullptr) {
                CombatStatusEffectService::apply_buff(character, spell->status_type, spell_id);
            }
        }
        Int spell_zz = to_int(SPELL_ZZ_BY_SPELL_ID().get(spell_id, 0));
        if (spell_zz > 0) {
            // Z. 1210 `IFZZGOTO1310`: derselbe Block wie der Waffenangriff.
            _resolve_player_hit(spell_zz, nullptr);
            return last_messages;
        }
    }
    _process_monster_turn();
    return last_messages;
}

// Die gemeinsame Trefferauflaesung (Z. 1310-1660). Im Original ist das EIN
// Block fuer Angriff UND Zauber; der Zauber betritt ihn nur mit anderen
// Eingangswerten:
//
//   1510  J=FNR(20):IFZZTHENJ=3          Treffer garantiert, nie kritisch
//   1530  ...ORZZ>.GOTO1600              keine Parade
//   1603  IFZZTHENK=13:...               fester Grundschaden statt Waffenwurf
//   1604  L=PEEK(50692+M)                die Ruestung wirkt weiterhin
//
// `spell_zz == 0` heisst Waffenangriff. `weapon` wird nur dort gebraucht
// (Schadenswuerfel und Blasrohrgift) und ist auf dem Zauberweg `null`.
void DungeonCombatState::_resolve_player_hit(Int spell_zz, Ref<WeaponData> weapon) {
    // Z. 1310 `LD=0`, Z. 1315 `IFZZTHENZ=1:LD=2` -- der Waffenangriff leert den
    // Nachladezaehler (auch der Nahkampf, der ihn gar nicht liest), ein
    // Angriffszauber setzt ihn unmittelbar wieder auf 2 und kostet damit keine
    // Fernkampfrunde.
    ranged_load_state = spell_zz > 0 ? CombatAmmunitionService::LOADED : CombatAmmunitionService::EMPTY;
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    // Z. 1510: der Gegnername steht auf beiden Wegen an derselben Stelle.
    _say(COLOR_LIGHT_RED, array_of<String>({monster_name}));
    Int roll = spell_zz > 0 ? SPELL_FORCED_ATTACK_ROLL : _rng->randi_range(1, 20);
    if (roll > equipment->effective_attack) {
        last_messages.append("VERFEHLT!"_s);
        _append_step("dungeon_combat_player_miss"_s);
        _process_monster_turn();
        return;
    }
    bool is_critical = roll <= 2;
    if (is_critical) {
        // Z. 1520-1522: im Dungeon einzeilig "IST DURCH EINEN".
        last_messages.append("IST DURCH EINEN"_s);
        last_messages.append(roll == 1 ? "GLÜCKSTREFFER"_s : "GUTEN TREFFER"_s);
        _append_step("dungeon_combat_player_critical_hit"_s, 6);
    } else {
        // Z. 1530 `IFPEEK(50756+M)<FNR(20)ORZZ>.GOTO1600` -- ein Zauber ist
        // nicht parierbar, der Wurf entfaellt komplett (nicht: er misslingt).
        if (spell_zz == 0) {
            Int parry_roll = _rng->randi_range(1, 20);
            if (parry_roll <= to_int(monster_stats.get("parry_stat"_s, 0))) {
                last_messages.append("HAT PARIERT."_s);
                _append_step("dungeon_combat_enemy_parries"_s);
                _process_monster_turn();
                return;
            }
        }
        last_messages.append("IST"_s);
        _append_step("dungeon_combat_player_hits"_s, 5);
    }
    // Z. 1604 `IFJ=1THENL=.` -- nur der Gluecksstreffer ignoriert die
    // Ruestung, und `J=3` ist keiner. Gegen Zauber wirkt sie also immer.
    Int armor = roll == 1 ? 0 : to_int(monster_stats.get("armor"_s, 0));
    Int base_damage = spell_zz > 0 ? to_int(SPELL_BASE_DAMAGE_BY_ZZ().get(spell_zz, 0)) : _roll_weapon_damage(equipment->weapon_max_damage);
    // Z. 1606 `K=K-L:IFK<1THENK=1`. Deshalb macht GIFT U. GALLE trotz
    // Grundschaden 0 immer noch genau einen Punkt Schaden -- nicht keinen.
    Int damage = maxi(base_damage - armor, 1);
    // Z. 1610 `ML=ML-K:...:IFML<.THENML=.:Z2=1:GOTO1700`: genau null ist noch
    // `AUF DER FLUCHT.` (Nr. 458, wie Nr. 432 im Weltkampf).
    monster_vitality -= damage;
    if (monster_vitality < 0) {
        monster_vitality = 0;
        _kill_monster();
        return;
    }
    last_messages.append_array(_injury_lines());
    _apply_hit_poison(spell_zz, weapon);
    _process_monster_turn();
}

// Rueckzug (Z. 1132 -> 1800-1830). Gegenprobe 2026-08-06: existiert in
// BEIDEN Dungeons (twnm und twnp sind hier zeilengleich) -- die frueher
// notierte Annahme "im Dungeon gibt es keine Flucht" ist damit widerlegt.
// Die Strafe ist monsterabhaengig (Z. 1810).
//
// **UMGESTELLT 2026-08-23 auf die G64** (Projektregel "bei Zweifel gilt die
// G64", AGENTS.md): dort steht `L=PEEK(50596+M)` -- dieselbe Tabelle wie
// die Erfahrungsbelohnung. Der Fluchtabzug ist damit fuer alle 32 Monster
// gleich der Belohnung, so wie es die ersten zwoelf schon immer waren.
//
// Die Referenzauflage schreibt `L=PEEK(50484+M)`, und diese Tabelle bei
// $C534 hat nur 12 statt 32 Byte Platz, weil ab 50496 der aus
// `ddd.code.prg` uebernommene Datenblock beginnt. Ab Monsterindex 12 las
// sie deshalb Zutaten-/Waffendaten als Erfahrungsabzug (176 bei
// HOEHLENSPINNE, 193 bei KRIECHENDES AUGE) -- ein echter Original-Bug,
// deterministisch und live in VICE bei $C534 bestaetigt, den der Port bis
// zum 2026-08-23 nachgebildet hat. Herleitung:
// docs/dungeon_monster_to_combat_entry_mapping.md Abschnitt 6.
//
// Die Zahl steht im Original mit dem BASIC-Vorzeichenleerzeichen im Text:
// twnm/twnp Z. 1822 `PRINT"DIR "L"PUNKTE"` -> "DIR  176 PUNKTE" (zwei
// Leerzeichen). Kein Schreibfehler unsererseits, sondern eine echte
// Ortsunterscheidung -- die Weltkarte (twna) schreibt an derselben Stelle
// `PRINT"DIR "MID$(STR$(L),2)" PUNKTE"` und die Drachenhoehle (twnn) den
// festen Text "DIR 200 PUNKTE", beide also mit EINEM Leerzeichen (siehe
// CombatEscapeService bzw. DragonLairController).
TypedArray<String> DungeonCombatState::flee() {
    _begin_step(array_of<String>({"RÜCKZUG"_s, ""_s, "-- DU FLIEHST --"_s, ""_s}));
    Int penalty = to_int(monster_stats.get("flee_experience_penalty"_s, 0));
    // Z. 1800: der Klang steht auf derselben Zeile wie "RÜCKZUG", noch vor
    // "-- DU FLIEHST --" (Z. 1802).
    _append_step("dungeon_combat_player_flees"_s);
    // Z. 1830 und Z. 13130 bringen je ein `SYS5681` mit, erst dann folgt das
    // der Eingabezeile (Z. 106): zwei Leerzeilen hinter "ABGEZOGEN!".
    _say(COLOR_YELLOW, array_of<String>({"FÜR DEINE"_s, "FEIGHEIT WERDEN"_s, "DIR  %d PUNKTE"_s % penalty, "ABGEZOGEN!"_s, ""_s, ""_s}));
    if (character != nullptr && penalty > 0) {
        ProgressionService::penalize_experience(character, penalty);
    }
    experience_penalty = penalty;
    escaped = true;
    combat_finished = true;
    phase = Phase::ESCAPED;
    // Z. 1830 endet auf `GOTO99` -- dieselbe Aufraeumzeile wie beim Sieg.
    CombatStatusEffectService::clear_all_counters(character);
    return last_messages;
}

// Z. 1602-1606: identische Schadensformel wie im Weltkarten-Kampf.
Int DungeonCombatState::_roll_weapon_damage(Int base_damage) {
    Int lower = Int(double(base_damage) / 3.0 + 0.8);
    Int damage = lower + _rng->randi_range(1, maxi(base_damage - lower, 1));
    if (character->strength > 11) {
        damage += Int(double(character->strength - 10) / 2.0);
    }
    return damage;
}

// Der Bezugswert beider Verhaeltnisrechnungen: `PEEK(50628+M)`, also der
// Tabellenwert. Aeltere Suiten setzen `monster_vitality_max` von Hand, ohne
// `monster_vitality_table_value` mitzusetzen -- fuer die wird er hier
// zurueckgerechnet, damit ein handgebauter Zustand dasselbe Verhaeltnis
// liefert wie ein regulaer gestarteter Kampf.
Int DungeonCombatState::_vitality_reference() {
    if (monster_vitality_table_value > 0) {
        return monster_vitality_table_value;
    }
    return Int(double(monster_vitality_max) / VITALITY_COMBAT_MULTIPLIER);
}

// Z. 1620-1628 -- im Dungeon ZWEIZEILIG umbrochen (schmaleres Textfenster).
TypedArray<String> DungeonCombatState::_injury_lines() {
    Int reference = _vitality_reference();
    if (reference <= 0) {
        return array_of<String>({"VERWUNDET."_s});
    }
    // Z. 1620: `L=ML/PEEK(50628+M)` -- der Tabellenwert, nicht `ML`s Maximum.
    double ratio = double(monster_vitality) / double(reference);
    if (ratio > 0.8) {
        return array_of<String>({"KAUM"_s, "ANGEKRATZT."_s});
    }
    if (ratio > 0.6) {
        return array_of<String>({"LEICHT"_s, "VERLETZT."_s});
    }
    if (ratio > 0.4) {
        return array_of<String>({"VERWUNDET."_s});
    }
    if (ratio > 0.2) {
        return array_of<String>({"SCHWER"_s, "VERLETZT."_s});
    }
    return array_of<String>({"AUF DER"_s, "FLUCHT."_s});
}

// Z. 1632-1660. Die Zeile hat GENAU ZWEI Eintrittsbedingungen:
//
//   1632 IF(ZZ>.ANDZZ<>2)OR(ZZ=.ANDWA<>13)GOTO2000
//   1640 MG=MG+1-(ZZ=2):IFMG>9THENMG=9
//
// -- der Zauber GIFT U. GALLE (`ZZ=2`) und das BLASROHR (Waffenindex 13,
// `poison_on_hit`). Der Zauber vergiftet um zwei, das Blasrohr um eins; die
// drei Meldungszeilen sind fuer beide dieselben.
void DungeonCombatState::_apply_hit_poison(Int spell_zz, Ref<WeaponData> weapon) {
    Int amount = 0;
    if (spell_zz == SPELL_POISON_ZZ) {
        amount = SPELL_POISON_AMOUNT;
    } else if (spell_zz == 0 && weapon != nullptr && weapon->poison_on_hit) {
        amount = WEAPON_POISON_AMOUNT;
    }
    if (amount <= 0) {
        return;
    }
    monster_poison_factor = mini(monster_poison_factor + amount, POISON_FACTOR_MAX);
    _say(COLOR_LIGHT_GREEN, array_of<String>({monster_name}));
    last_messages.append("IST MIT FAKTOR %d"_s % monster_poison_factor);
    last_messages.append("VERGIFTET."_s);
}

const TypedArray<String>& DungeonCombatState::ANIMAL_NO_POINTS_LINES() {
    static const TypedArray<String> value = array_of<String>({"KEINE PUNKTE,"_s, "DA ES EIN TIER"_s, "WAR."_s});
    return value;
}

// Z. 1700-1710 + 13100 + 3200-3230. `experience_divisor` = 2 beim Gifttod
// (Z. 2016 "Z2=2"). Gold: Z. 1710 "G=FNR(Ebene*4)+1" -- monsterunabhaengig.
void DungeonCombatState::_kill_monster(Int experience_divisor) {
    Int base_experience = to_int(monster_stats.get("experience_reward"_s, 0));
    Int experience = Int((double(base_experience) + 0.5) / double(maxi(experience_divisor, 1)));
    last_messages.append("GETÖTET!"_s);
    last_messages.append(""_s);
    _say(COLOR_LIGHT_RED, array_of<String>({"DU ERHÄLST"_s}));
    // Z. 3200 "IFL<1ORPEEK(50820+M)=." -- Monster mit der Tierkennung
    // (`xp_sign_positive: false`) geben weder Erfahrung noch Gold.
    bool rewards_allowed = truthy(monster_stats.get("xp_sign_positive"_s, true));
    if (rewards_allowed) {
        // Z. 13115: die Singularform, siehe CombatState.experience_points_line().
        last_messages.append(CombatState::experience_points_line(experience));
    } else {
        last_messages.append_array(ANIMAL_NO_POINTS_LINES());
    }
    last_messages.append(""_s);
    if (character != nullptr && rewards_allowed) {
        ProgressionService::grant_experience(character, experience);
        experience_awarded = experience;
    }
    _finish_victory(rewards_allowed);
}

// Punkte (Z. 13160) und Beute (Z. 3230) drucken den Statuskasten neu, und
// Z. 10000 ueberschreibt dabei `U$`. Nur ein geflohenes Tier laesst die
// letzte Taste stehen (Nr. 463).
bool DungeonCombatState::keeps_last_key() {
    return monster_fled && gold_awarded == 0;
}

void DungeonCombatState::_finish_victory(bool rewards_allowed) {
    _say(COLOR_WHITE, array_of<String>({"----- SIEG -----"_s, ""_s}));
    if (rewards_allowed) {
        // Z. 1710: Gold haengt am Standfeld, nicht am Monster.
        // Die Formel steht in LootRollService.roll_dungeon_gold() -- dort
        // und nur dort, siehe deren Klassendoku.
        //
        // KORRIGIERT 2026-08-21 (Abweichungen Nr. 126 und Nr. 127): hier
        // stand `randi_range(1, Ebene*4)` als ZWEITE, eigene Umsetzung
        // derselben Originalzeile, und ihr fehlte das `+1` -- jeder
        // Dungeonsieg gab ein Goldstueck zu wenig.
        gold_awarded = LootRollService::roll_dungeon_gold(gold_level, _rng);
        if (character != nullptr) {
            GoldService::add_gold(character, gold_awarded);  // Z. 3220 (Nr. 464)
        }
        _say(COLOR_YELLOW, array_of<String>({"DU ERBEUTEST"_s}));
        last_messages.append("%d GOLDSTÜCKE!"_s % gold_awarded);
        last_messages.append(""_s);
    }
    victory = true;
    combat_finished = true;
    phase = Phase::VICTORY;
    // Z. 3200/3230 enden auf `GOTO99`, und Z. 99 raeumt alle sieben
    // Statuszaehler ab (siehe CombatStatusEffectService.clear_all_counters()).
    CombatStatusEffectService::clear_all_counters(character);
}

// Zugbeginn des Spielers -- Z. 1100 `KP=1:GOSUB3500`. Erreicht wird die Zeile
// aus fuenf Richtungen: vom Kampfbeginn (Z. 1076 faellt durch), nach dem
// vollstaendigen Gegnerzug (Z. 2490), aus den beiden Zauberabspruengen
// (Z. 2002/2004) und aus jedem vorzeitigen Ende des Gegnerzugs (Z. 2050
// Fehlschlag, Z. 2330 Parade). Deshalb steht der Aufruf hier an JEDEM
// Ausgang von _process_monster_turn() und nicht an dessen Anfang.
//
// KORRIGIERT 2026-08-12: der Abbau lag am Anfang des Gegnerzugs. Das ist
// nicht dieselbe Stelle -- der Gegnerzug LIEST drei der Zaehler (Z. 2320
// Betaeubung sperrt die Parade, Z. 2341 SCHUTZSCHILD verdoppelt die
// Ruestung, Z. 2342 Betaeubung sperrt den Schild). Ein Zauber schuetzte
// dadurch einen Gegnerzug zu wenig, eine Betaeubung kostete einen
// Spielerzug zu viel. Siehe docs/combat_turn_head_analysis.md Abschnitt 3.
void DungeonCombatState::_begin_player_turn() {
    if (character == nullptr) {
        return;
    }
    CombatStatusEffectService::advance_buffs(character);
    CombatStatusEffectService::advance_stun(character);
}

// Gegnerzug (Z. 2000-2490) mit anschliessendem Zugkopf des Spielers. Jeder
// Ausgang der Zeilen 2000-2490 endet im Original auf Z. 1100 -- ausser den
// beiden, die den Kampf beenden (Z. 1700 Gifttod, Z. 2800 Gegnerflucht,
// Z. 13000 Spielertod). Deshalb liegt der `_begin_player_turn()`-Aufruf hier
// an EINER Stelle statt an sechs.
void DungeonCombatState::_process_monster_turn() {
    if (combat_finished || character == nullptr || _rng == nullptr) {
        return;
    }
    _run_monster_turn();
    if (!combat_finished) {
        _begin_player_turn();
    }
}

void DungeonCombatState::_run_monster_turn() {
    // Z. 2000 `LD=LD+1` -- bedingungslos und VOR den beiden Abspruengen aus
    // Z. 2002/2004: ein uebersprungener Gegnerzug laedt trotzdem nach.
    ranged_load_state = CombatAmmunitionService::advanced_state(ranged_load_state);
    // Z. 2002 `IFPEEK(49283)GOTO1100` -- ZEIT GEFRIER. ueberspringt den
    // Gegnerzug vollstaendig, der Spieler ist sofort wieder dran.
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_FREEZE_TIME)) {
        return;
    }
    // Z. 2004 `J=PEEK(49282):IFJTHENIFJ/2>INT(J/2)GOTO1100` -- GEWANDTHEIT
    // wirkt bei UNGERADEM Restzaehler, also in jedem zweiten Zug. Von 23
    // Zuegen abwaerts gezaehlt faellt der erste uebersprungene Gegnerzug
    // damit unmittelbar auf den Zauber selbst.
    Int agility_turns = to_int(character->active_effect_turns.get(CombatStatusEffectService::EFFECT_AGILITY, 0));
    if (agility_turns > 0 && agility_turns % 2 == 1) {
        return;
    }
    // Z. 2005 `IFFNR(7)=7ANDAS<AMTHENGOSUB3302` -- die Astralregeneration des
    // Kampfes, mit einem anderen Nenner als die der Erkundung (Z. 3300
    // `FNR(2)`). Sie steht HINTER den beiden Abspruengen: ein uebersprungener
    // Gegnerzug regeneriert nicht.
    AstralService::regenerate_in_combat(character, _rng);
    // Z. 2012-2016: Gift-Tick, Tod durch Gift gibt nur die halbe Erfahrung.
    if (monster_poison_factor > 0) {
        // Z. 2013 `ML=ML-FNR(MG):IFMLGOTO2020`: das Gift toetet nur bei genau
        // null. Darunter lebt der Gegner weiter, bis ihn der naechste Treffer faellt.
        monster_vitality -= _rng->randi_range(1, monster_poison_factor);
        if (monster_vitality == 0) {
            _say(COLOR_LIGHT_RED, array_of<String>({monster_name, "WURDE DURCH GIFT"_s}));
            _kill_monster(2);
            return;
        }
    }
    // Z. 2020: Monsterflucht unter 21 % Vitalitaet mit 1/3 (nicht 1/2).
    Int flee_reference = _vitality_reference();
    if (flee_reference > 0 && double(monster_vitality) / double(flee_reference) < FLEE_VITALITY_THRESHOLD
        && _rng->randi_range(1, FLEE_CHANCE_DENOMINATOR) == 1) {
        _monster_flees();
        return;
    }
    // Z. 2030/2040: fest verdrahtete Sonderfaelle vor dem Nahkampf.
    if (MAGIC_ATTACK_MONSTER_INDICES().has(monster_index)) {
        if (_try_magic_attack()) {
            return;
        }
    } else if (monster_index == KOBOLD_MONSTER_INDEX && _rng->randi_range(1, KOBOLD_STEAL_DENOMINATOR) == 1) {
        _kobold_steals_food();
        return;
    }
    _resolve_monster_attack();
}

// Z. 2800-2810: das Monster verschwindet, der Kampf endet aber wie ein Sieg
// (GOTO1710 mit L=1) -- inklusive Beute, aber ohne Toetungsmeldung.
void DungeonCombatState::_monster_flees() {
    // Z. 2800: `GOSUB30052` steht VOR dem Namen -- der Klang kommt zuerst.
    _append_step("dungeon_combat_enemy_flees"_s);
    _say(COLOR_LIGHT_GREEN, array_of<String>({monster_name, "IST GEFLOHEN."_s}));
    monster_fled = true;
    _finish_victory(truthy(monster_stats.get("xp_sign_positive"_s, true)));
    phase = Phase::MONSTER_FLED;
}

// Z. 2910-2930: nur mit 20 % Wahrscheinlichkeit; Klugheitswurf wehrt ab,
// aktiver Lichtschild blockt vollstaendig. Liefert true, wenn der
// Magieangriff den Zug verbraucht hat.
bool DungeonCombatState::_try_magic_attack() {
    if (_rng->randf() > MAGIC_ATTACK_CHANCE) {
        return false;
    }
    _append_step("dungeon_combat_enemy_casts_spell"_s, 1);
    // Z. 2920 beginnt mit einem eigenen `SYS5681`: ein abgewehrter Zauber
    // hinterlaesst nur eine Leerzeile, der Zauberbann steht unter einer.
    if (_rng->randi_range(1, 20) <= character->intelligence) {
        last_messages.append(""_s);
        return true;
    }
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD)) {
        // Z. 2922: `POKE53281,10:POKE53280,10:GOSUB30052` -- ein zweiter
        // Anschlag derselben Unterroutine, diesmal in Hellgruen. Das Original
        // faerbt dabei AUCH den Rahmen; der hat im Port keine Flaeche,
        // deshalb hier nur der Hintergrund. Das ist seit dem 2026-08-28 eine
        // entschiedene Abweichung, kein offener Punkt -- Begruendung und
        // Reichweite in `IngameScreen.apply_screen_flash()` und in
        // Abweichung Nr. 223.
        _append_step("dungeon_combat_spell_warded"_s, 10);
        last_messages.append(""_s);
        _say(COLOR_LIGHT_BLUE, array_of<String>({"ZAUBERBANN"_s, "ABGEWEHRT!"_s}));
        return true;
    }
    _say(COLOR_PURPLE, array_of<String>({"DIE MAGIE DES"_s, "%sS"_s % monster_name, "HAT DICH"_s}));
    // Z. 2930: `POKE53281,0:GOSUB30054` -- der Einschlag setzt die Farbe
    // zurueck und klingt, bevor Z. 2410 die Betaeubung anwendet.
    last_combat_steps.back().set("flash_seconds"_s, DungeonFlashTiming::SPELL_HITS_SECONDS);
    _append_step("dungeon_combat_enemy_spell_hits"_s);
    _apply_stun("BETÄUBT!"_s);
    return true;
}

// Z. 2940-2946: KOBOLD stiehlt Nahrung statt anzugreifen.
void DungeonCombatState::_kobold_steals_food() {
    _append_step("dungeon_goblin_steals_food"_s, 8);
    _say(COLOR_ORANGE, array_of<String>({"KOBOLD STIEHLT"_s, "DIR NAHRUNG!"_s}));
    // Z. 2944 `NA-FNR(NA/4)-4` -- auch hier bleibt der Bruch stehen (Nr. 545).
    Int loss = _roll_fnr(character->food / 4.0) + 4;
    character->food = maxi(character->food - loss, 0);
}

// Z. 11004 `DEFFNR(X)=INT(X*RND(TI)+1)` mit gebrochenem X: der angebrochene
// oberste Punkt kommt vor, nur seltener.
Int DungeonCombatState::_roll_fnr(double span) {
    return clampi(Int(span * _rng->randf()) + 1, 1, maxi(ceili(span), 1));
}

// Z. 2050-2350: Trefferwurf, Paradewurf, Schaden.
void DungeonCombatState::_resolve_monster_attack() {
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    if (_rng->randi_range(1, 20) > to_int(monster_stats.get("attack_stat"_s, 0))) {
        // KORRIGIERT 2026-08-10: hier stand "Z. 2050: Fehlschlag ist im
        // Original stumm". Die Zeile lautet
        // `IFFNR(20)>PEEK(50724+M)THENGOSUB30050:GOTO1100` -- sie ruft sehr
        // wohl eine Klangunterroutine. Stumm ist nur der TEXT: der Fehlschlag
        // des Monsters meldet sich mit keinem Wort, nur mit einem Ton.
        _append_step("dungeon_combat_enemy_misses"_s);
        return;
    }
    if (_rng->randi_range(1, 20) <= equipment->effective_parry && !character->stunned) {
        _say(COLOR_PURPLE, array_of<String>({"DU PARIERST."_s}));
        _append_step("dungeon_combat_player_parries"_s);
        return;
    }
    _append_step("dungeon_combat_enemy_hits"_s, 2);
    // Z. 2340 `K=PEEK(50660+M)/2+2` -- BASIC rechnet mit dem halben Punkt
    // weiter, er oeffnet einen Schadenspunkt nach oben (Nr. 545, wie Nr. 430).
    double base_damage = to_float(monster_stats.get("attack_damage_base"_s, 0)) / 2.0 + 2.0;
    Int lower = Int(base_damage / 3.0 + 0.8);
    // Z. 2341 `ZZ=RS:IFPEEK(49284)THENZZ=ZZ+ZZ` -- der SCHUTZSCHILD
    // verdoppelt den Ruestungswert. (`ZZ` ist hier NICHT der Zaubermerker,
    // sondern eine wiederverwendete Hilfsvariable; das Original setzt sie im
    // Gegnerzug neu, ohne dass ein Zauber davon etwas mitbekaeme.)
    Int armor_reduction = equipment->armor_value;
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_SHIELD)) {
        armor_reduction += armor_reduction;
    }
    // KORRIGIERT: hier stand `armor_value - shield_value`, der Schild ERHOEHTE
    // also den erlittenen Schaden. Z. 2342 lautet
    // `K=L+FNR(K-L)-ZZ+SH*(PEEK(49279)=0)` -- in CBM-BASIC ist eine wahre
    // Vergleichsoperation `-1`, `+SH*(-1)` zieht den Schildwert also ab.
    // Beide Abzuege wirken in dieselbe Richtung, der Schild aber nur, solange
    // der Spieler nicht betaeubt ist.
    Int reduction = armor_reduction + (!character->stunned ? equipment->shield_value : 0);
    Int damage = maxi(lower + _roll_fnr(base_damage - lower) - reduction, 1);
    // Z. 2344-2350 -- im Dungeon anders umbrochen als auf der Weltkarte:
    // "<NAME>" / "HAT DICH" / "<Intensitaet>" / "GETROFFEN!".
    _say(COLOR_LIGHT_GREEN, array_of<String>({monster_name, "HAT DICH"_s}));
    String prefix = damage == 1 || damage > 12 ? "SEHR "_s : ""_s;
    if (damage < 4) {
        last_messages.append("%sSCHWACH"_s % prefix);
    } else if (damage < 7) {
        last_messages.append("%sLEICHT"_s % prefix);
    } else if (damage >= 10) {
        last_messages.append("%sSCHWER"_s % prefix);
    } else {
        // 7 bis 9 Punkte: Z. 2348 springt ohne Wort nach Z. 2350, deren
        // `SYS5681` auf das aus Z. 2344 folgt -- eine Leerzeile.
        last_messages.append(""_s);
    }
    last_messages.append("GETROFFEN!"_s);
    character->vitality = maxi(character->vitality - damage, 0);
    if (character->vitality <= 0) {
        defeat = true;
        combat_finished = true;
        phase = Phase::DEFEAT;
        return;
    }
    _apply_hit_side_effect();
}

// Z. 2360-2430: der Zusatzeffekt liest die Sonderfaehigkeit DIREKT (1 =
// Gift, jeder andere Wert > 0 = Betaeubung) -- im Weltkarten-Kampf
// entscheidet stattdessen die Markerfarbe, die es hier nicht gibt.
void DungeonCombatState::_apply_hit_side_effect() {
    Int ability = to_int(monster_stats.get("special_ability_id"_s, 0));
    if (ability == 0 || _rng->randi_range(1, 20) <= character->dexterity) {
        return;
    }
    // Z. 2400 `PRINT" "` loescht das Ausrufezeichen von "GETROFFEN!", und
    // "UND " steht mit der Wirkung auf EINER Zeile.
    last_messages.set(last_messages.size() - 1, "GETROFFEN"_s);
    if (ability == ABILITY_POISON) {
        character->poison_level = mini(character->poison_level + 1, POISON_FACTOR_MAX);
        last_messages.append("UND VERGIFTET!"_s);
        return;
    }
    _apply_stun("UND BETÄUBT!"_s);
}

// Z. 2410 schliesst mit einem eigenen `SYS5681`: danach steht eine Leerzeile.
void DungeonCombatState::_apply_stun(String message) {
    CombatStatusEffectService::apply_player_stun(character, _rng->randi_range(STUN_TURNS_MIN, STUN_TURNS_MAX));
    last_messages.append(message);
    last_messages.append(""_s);
}

static const ClassBinder<DungeonCombatState> binder_DungeonCombatState(
    "DungeonCombatState", "res://scripts/dungeon3d/dungeon_combat_state.gd", [](ClassInfo& c) {
        c.constant("Phase", [] { return Variant(DungeonCombatState::Phase::dictionary()); });
        c.field("monster_index", &DungeonCombatState::monster_index);
        c.field("monster_vitality", &DungeonCombatState::monster_vitality);
        c.field("character", &DungeonCombatState::character);
        c.field("victory", &DungeonCombatState::victory);
        c.field("gold_level", &DungeonCombatState::gold_level);
        c.constant("COLOR_YELLOW", [] { return Variant(DungeonCombatState::COLOR_YELLOW); });
        c.constant("COLOR_LIGHT_RED", [] { return Variant(DungeonCombatState::COLOR_LIGHT_RED); });
        c.constant("COLOR_LIGHT_GREEN", [] { return Variant(DungeonCombatState::COLOR_LIGHT_GREEN); });
        c.constant("COLOR_LIGHT_BLUE", [] { return Variant(DungeonCombatState::COLOR_LIGHT_BLUE); });
        c.field("last_combat_steps", &DungeonCombatState::last_combat_steps);
        c.field("_rng", &DungeonCombatState::_rng);
        c.method("attempt_unknown_command", &DungeonCombatState::attempt_unknown_command);
        c.method("attack", &DungeonCombatState::attack);
        c.method("flee", &DungeonCombatState::flee);
    });

}  // namespace ddd
