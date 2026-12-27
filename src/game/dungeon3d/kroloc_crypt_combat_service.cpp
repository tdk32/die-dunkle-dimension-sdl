#include "game/dungeon3d/kroloc_crypt_combat_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_equipment_calculator.h"
#include "game/combat/combat_equipment_values.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

const TypedArray<String>& KrolocCryptCombatService::MSG_LEAVE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DIE GRUFT."_s});
    return value;
}

// Ein Klangschritt in der Form, die Dungeon3DController._play_sound_steps()
// erwartet.
Dictionary KrolocCryptCombatService::_step(String sound_event_id, Int flash_color_index) {
    return dict({{"sound_event_id"_s, sound_event_id}, {"flash_color_index"_s, flash_color_index}, {"variant_index"_s, 0}});
}

bool KrolocCryptCombatService::has_defeated(Ref<GameFlagState> flag_state) {
    return flag_state != nullptr && flag_state->has_flag(DEFEATED_FLAG);
}

// Z. 5610/5611 drucken den Raumtext immer; erst Z. 5612 prueft, ob der Graf
// besiegt ist, und laesst dann nur den Angriff weg (Nr. 376).
// `sound_steps` nimmt die Klaenge auf (Ausgabeparameter, damit bestehende
// Aufrufer und Tests unveraendert bleiben).
TypedArray<String> KrolocCryptCombatService::enter_messages(Ref<GameFlagState> flag_state, TypedArray<Dictionary> sound_steps) {
    if (has_defeated(flag_state)) {
        return array_of<String>({MSG_ENTER_1});
    }
    // Z. 5617/5618: zwei Stimmen, gegenlaeufige Rampe -- hinter "DER GRAF
    // GREIFT DICH SOFORT AN!" (Z. 5616).
    sound_steps.append(_step(SOUND_ATTACKS_ON_ENTRY));
    // Nr. 324: Z. 5614 `SYS5681:PRINTSPC(15)"{05}{C7}{9D}";:…WAIT198,1:…
    // PRINT" {13}":SYS5681` und Z. 5616 `SYS5681:PRINT"{9F}DER GRAF GREIFT"`
    // -- die geraeumte Wartezeile plus eine Leerzeile, also ZWEI leere
    // Zeilen zwischen `KROLOC!` und `DER GRAF GREIFT` (am Original gemessen
    // 2026-12-23). Die Tastenpause steht vor BLANK_LINE, siehe
    // ENTER_KEY_PAUSE_INDEX.
    return array_of<String>({MSG_ENTER_1, BLANK_LINE, MSG_ENTER_2});
}

// Original Zeile 5640-5642: Angriff trifft NIE durch, nur Fehlschlag oder
// Parade (`FNR(20)>AT` -> Fehlschlag, sonst immer "PARIERT").
TypedArray<String> KrolocCryptCombatService::resolve_player_attack(
    Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, TypedArray<Dictionary> sound_steps, Dictionary message_color_indices) {
    // Nr. 324: Z. 5640 `…"GRAF KROLOC{13}":SYS5681:SYS5681` -- eine
    // Leerzeile vor dem Ergebnis (am Original gemessen 2026-12-23).
    TypedArray<String> messages = array_of<String>({MSG_ATTACK_INTRO, BLANK_LINE});
    Int attack_stat = character != nullptr ? character->attack : 0;
    if (rng->randi_range(1, 20) > attack_stat) {
        messages.append(MSG_ATTACK_MISS);
        // Z. 5641: der Klang steht HINTER dem Text.
        sound_steps.append(_step(SOUND_PLAYER_MISS));
        return messages;
    }
    // Z. 5642 `PRINT"{9C}DER VAMPIRGRAF{13}"` -- purpur. **Global nicht
    // eintragbar**, weil Z. 5644 dieselbe erste Zeile hellblau druckt; die
    // Tabelle haette den Block je zur Haelfte gefaerbt (Nr. 243.7).
    DungeonTurnResult::append_coloured(messages, message_color_indices, array({MSG_ATTACK_PARRIED}), DungeonTurnResult::COLOR_PURPLE);
    // Z. 5642.
    sound_steps.append(_step(SOUND_COUNT_PARRIES));
    return messages;
}

// Original Zeile 5644-5645: Zauber wirken nie.
TypedArray<String> KrolocCryptCombatService::resolve_player_spell(TypedArray<Dictionary> sound_steps, Dictionary message_color_indices) {
    // Z. 5645: der Klang steht am Ende der Absage.
    sound_steps.append(_step(SOUND_ABSORBS_MAGIC));
    // `ZAUBERSPRUCH` steht in Z. 5644 VOR dem Farbbyte und erbt damit das
    // `{05}` des Schleifenkopfs Z. 5620 -- weiss, wie jedes Aktionswort.
    // Erst `{9A}DER VAMPIRGRAF` faerbt, und Z. 5645 erbt es weiter (kein
    // Sprungziel, mit `grep -oE "(GOTO|GOSUB|THEN) ?5645"` gegengeprueft).
    // Nr. 324: Z. 5644 `PRINT"ZAUBERSPRUCH{13}";:SYS5681:SYS5681` -- eine
    // Leerzeile vor der Absage.
    TypedArray<String> messages = array_of<String>({MSG_SPELL_INTRO, BLANK_LINE});
    DungeonTurnResult::append_coloured(messages, message_color_indices, array({MSG_SPELL_ABSORBED}), DungeonTurnResult::COLOR_LIGHT_BLUE);
    return messages;
}

// Grafen-Gegenangriff (Original Zeile 5631-5637). Laeuft nach jeder
// Spieleraktion, die den Kampf nicht beendet. Rueckgabe: Dictionary mit
// `messages`, `damage`, `is_dead`.
Dictionary KrolocCryptCombatService::resolve_count_attack(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    // Nr. 324: Z. 5631 `…"DICH AN!{13}":SYS5681:SYS5681` -- eine Leerzeile
    // vor `ER VERFEHLT.`/`DU PARIERST.`/`ER TRIFFT DICH!`.
    TypedArray<String> messages = array_of<String>({MSG_COUNT_ATTACKS, BLANK_LINE});
    TypedArray<Dictionary> sound_steps;
    if (character == nullptr) {
        return dict({{"messages"_s, messages}, {"damage"_s, 0}, {"is_dead"_s, false}, {"sound_steps"_s, sound_steps}});
    }
    if (rng->randi_range(1, 20) < COUNT_MISS_THRESHOLD) {
        messages.append(MSG_COUNT_MISSES);
        // Z. 5632.
        sound_steps.append(_step(SOUND_COUNT_MISSES));
        return dict({{"messages"_s, messages}, {"damage"_s, 0}, {"is_dead"_s, false}, {"sound_steps"_s, sound_steps}});
    }
    if (rng->randi_range(1, 20) <= character->defense) {
        messages.append(MSG_COUNT_PARRIED);
        // Z. 5633.
        sound_steps.append(_step(SOUND_PLAYER_PARRIES));
        return dict({{"messages"_s, messages}, {"damage"_s, 0}, {"is_dead"_s, false}, {"sound_steps"_s, sound_steps}});
    }
    messages.append(MSG_COUNT_HITS);
    // Z. 5634: der einzige Schritt dieses Kampfes, der faerbt -- und die Farbe
    // steht beim Aufrufer, nicht im Klang.
    sound_steps.append(_step(SOUND_COUNT_HITS, COUNT_HIT_FLASH_COLOR));
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    Int damage = maxi(COUNT_BASE_DAMAGE - equipment->armor_value - equipment->shield_value, 0);
    character->vitality = maxi(character->vitality - damage, 0);
    bool is_dead = character->vitality <= 0;
    return dict({{"messages"_s, messages}, {"damage"_s, damage}, {"is_dead"_s, is_dead}, {"sound_steps"_s, sound_steps}});
}

// BENUTZE-Befehl innerhalb der Gruft (Original Zeile 5300-5385). Nur
// `DOLC`/`EICH` werden erkannt; jedes andere Wort ist "NICHT JETZT"
// (Original Zeile 5360). Rueckgabe: Dictionary mit `messages`, `victory`.
Dictionary KrolocCryptCombatService::resolve_use_word(String keyword, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state) {
    String normalized = keyword.strip_edges().to_upper();
    if (normalized != "DOLC"_s && normalized != "EICH"_s) {
        return dict({{"messages"_s, array({MSG_USE_NOT_RECOGNIZED})}, {"victory"_s, false}});
    }
    if (quest_item_state == nullptr || !quest_item_state->has_quest_item(EICHENDOLCH_ITEM)) {
        return dict({{"messages"_s, array({MSG_USE_DONT_HAVE})}, {"victory"_s, false}});
    }
    if (flag_state != nullptr) {
        flag_state->set_flag(DEFEATED_FLAG, true);
    }
    // Z. 5383: neunundvierzig Anschlaege hintereinander. Als Folge, nicht
    // gleichzeitig -- im selben Bild angeschlagen bliebe genau einer uebrig.
    TypedArray<String> destruction;
    for (Int repeat = 0; repeat < DESTRUCTION_SOUND_REPEATS; ++repeat) {
        destruction.append(SOUND_COUNT_DESTROYED);
    }
    TypedArray<String> messages = array_of<String>({BLANK_LINE, MSG_KILL_1, MSG_KILL_2});
    for (Int blank = 0; blank < KILL_TRAILING_BLANK_LINES; ++blank) {
        messages.append(BLANK_LINE);
    }
    return dict({{"messages"_s, messages}, {"victory"_s, true}, {"sound_event_ids"_s, destruction}});
}

// Original Zeile 5700: Flucht aus der Gruft, ein Schritt rueckwaerts ohne
// Drehungsaenderung. Kein Fluchtabzug (siehe Klassenkommentar).
TypedArray<String> KrolocCryptCombatService::leave_messages() {
    TypedArray<String> lines;
    lines.append_array(MSG_LEAVE_LINES());
    return lines;
}

static const ClassBinder<KrolocCryptCombatService> binder_KrolocCryptCombatService(
    "KrolocCryptCombatService", "res://scripts/dungeon3d/kroloc_crypt_combat_service.gd", [](ClassInfo& c) {
        c.constant("MSG_ENTER_1", [] { return Variant(KrolocCryptCombatService::MSG_ENTER_1); });
        c.constant("MSG_ENTER_2", [] { return Variant(KrolocCryptCombatService::MSG_ENTER_2); });
        c.constant("MSG_ATTACK_INTRO", [] { return Variant(KrolocCryptCombatService::MSG_ATTACK_INTRO); });
        c.constant("MSG_ATTACK_MISS", [] { return Variant(KrolocCryptCombatService::MSG_ATTACK_MISS); });
        c.constant("MSG_ATTACK_PARRIED", [] { return Variant(KrolocCryptCombatService::MSG_ATTACK_PARRIED); });
        c.constant("MSG_SPELL_INTRO", [] { return Variant(KrolocCryptCombatService::MSG_SPELL_INTRO); });
        c.constant("MSG_SPELL_ABSORBED", [] { return Variant(KrolocCryptCombatService::MSG_SPELL_ABSORBED); });
        c.constant("MSG_COUNT_ATTACKS", [] { return Variant(KrolocCryptCombatService::MSG_COUNT_ATTACKS); });
        c.constant("MSG_COUNT_MISSES", [] { return Variant(KrolocCryptCombatService::MSG_COUNT_MISSES); });
        c.constant("MSG_COUNT_PARRIED", [] { return Variant(KrolocCryptCombatService::MSG_COUNT_PARRIED); });
        c.constant("MSG_COUNT_HITS", [] { return Variant(KrolocCryptCombatService::MSG_COUNT_HITS); });
        c.constant("MSG_UNKNOWN_COMMAND", [] { return Variant(KrolocCryptCombatService::MSG_UNKNOWN_COMMAND); });
        c.constant("MSG_WAIT", [] { return Variant(KrolocCryptCombatService::MSG_WAIT); });
        c.constant("MSG_USE_NOT_RECOGNIZED", [] { return Variant(KrolocCryptCombatService::MSG_USE_NOT_RECOGNIZED); });
        c.constant("MSG_USE_DONT_HAVE", [] { return Variant(KrolocCryptCombatService::MSG_USE_DONT_HAVE); });
        c.constant("MSG_KILL_1", [] { return Variant(KrolocCryptCombatService::MSG_KILL_1); });
        c.constant("MSG_KILL_2", [] { return Variant(KrolocCryptCombatService::MSG_KILL_2); });
        c.constant("MSG_LEAVE_LINES", [] { return Variant(KrolocCryptCombatService::MSG_LEAVE_LINES()); });
    });

}  // namespace ddd
