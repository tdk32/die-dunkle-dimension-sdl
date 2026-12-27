#include "game/quests/keyword_interaction_service.h"

#include "game/character/character_data.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_service.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/keyword_interaction_request.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/world/travel_state.h"

namespace ddd {

KeywordInteractionService::KeywordInteractionService() {
    catalog = make<KeywordCatalog>();
}

const TypedArray<String>& KeywordInteractionService::UNMATCHED_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& KeywordInteractionService::REQUIRABLE_ATTRIBUTES() {
    static const TypedArray<String> value = array_of<String>({"strength"_s, "dexterity"_s, "intelligence"_s, "charisma"_s});
    return value;
}

void KeywordInteractionService::_init(Ref<KeywordCatalog> keyword_catalog) {
    catalog = keyword_catalog != nullptr ? keyword_catalog : make<KeywordCatalog>();
    if (catalog->keywords.is_empty() && catalog->rules.is_empty()) {
        catalog->load_default();
    }
}

Ref<RefCounted> KeywordInteractionService::interact(Ref<RefCounted> request) {
    Ref<KeywordInteractionResult> result = make<KeywordInteractionResult>();
    if (request == nullptr) {
        return result->block("request_missing"_s);
    }
    result->npc_id = prop(request, "npc_id"_s).to<String>();
    result->location_id = prop(request, "location_id"_s).to<String>();
    set_prop(request, "normalized_keyword"_s, KeywordCatalog::normalize_keyword(prop(request, "keyword_text"_s).to<String>()));
    Dictionary rule = catalog->get_rule(
        prop(request, "location_id"_s).to<String>(), prop(request, "npc_id"_s).to<String>(),
        prop(request, "normalized_keyword"_s).to<String>());
    // Z. 440-441: ein Wort, dessen Sprungbedingung nicht zutrifft, faellt auf
    // dieselbe Absage wie ein voellig unbekanntes Wort. `requires_travel_mode`
    // gehoert deshalb hierher und nicht zu den `prerequisite_*`-Feldern: die
    // Bedingung steht im Original in der SPRUNGzeile (Z. 422
    // `IFH=9ANDN$="EINH"ANDPEEK(49157)=1GOTO1200`), nicht im Zielblock.
    if (rule.is_empty() || !_travel_mode_allows(request, rule)) {
        result->matched = false;
        result->messages = UNMATCHED_LINES().duplicate();
        return result;
    }
    result->matched = true;
    result->keyword_id = to_string(rule.get("keyword_id"_s, ""_s));
    // Wortergaenzung des Originals (`3030 PRINT"L{13}"` -> TAFEL). Gilt fuer
    // jeden Ausgang der Regel, auch fuer Ablehnungen und Kostenabbrueche --
    // das Original druckt sie unmittelbar nach dem Sprung, vor jeder
    // Fallunterscheidung.
    result->echo = to_string(rule.get("echo"_s, ""_s));
    // `ddd.twnk.prg` Z. 2810 `PRINT"{9D}ÜLER"`: die Wortergaenzung
    // ueberschreibt so viele getippte Zeichen, statt nur anzuhaengen.
    result->echo_backspaces = to_int(rule.get("echo_backspaces"_s, 0));
    // `ddd.twng.prg` Z. 1120 der G64 (`PRINT"{11}{13}"`): keine
    // Wortergaenzung und auch kein Leerzeichen -- der Eingabecursor bleibt
    // stehen (Abweichung Nr. 214.8.2).
    result->echo_keeps_cursor = truthy(rule.get("echo_keeps_cursor"_s, false));
    result->flags_before = _snapshot_flags(request, rule);
    String repeat_flag = to_string(rule.get("repeat_block_flag_id"_s, ""_s));
    if (!repeat_flag.is_empty() && prop(request, "flag_state"_s) != nullptr
        && truthy(invoke(prop(request, "flag_state"_s), "has_flag"_s, repeat_flag))) {
        result->repeat_blocked = true;
        result->success = true;
        // **`repeat_falls_through`: die Regel greift danach GAR NICHT MEHR**
        // (Abweichung Nr. 142). Bei `twnj` Z. 423
        // (`IFH=7ANDN$="FLOE"ANDPEEK(49350)=.GOTO1130`) und Z. 435 (Kompass)
        // steht die Flagbedingung in der SPRUNGzeile: ist das Flag gesetzt,
        // trifft keine weitere Verteilerzeile zu, und das Schluesselwort
        // faellt in die Sammelabsage Z. 497/498. Es gibt dort keinen
        // eigenen Wiederholungstext -- und auch keine Wortergaenzung, denn
        // Z. 497 druckt ein Leerzeichen statt "TE".
        if (truthy(rule.get("repeat_falls_through"_s, false))) {
            result->matched = false;
            result->echo = ""_s;
            result->echo_backspaces = 0;
            result->echo_keeps_cursor = false;
            result->messages = UNMATCHED_LINES().duplicate();
            result->flags_after = _snapshot_flags(request, rule);
            return result;
        }
        _set_messages(result, rule, "repeat_messages"_s);
        result->flags_after = _snapshot_flags(request, rule);
        return result;
    }
    String prerequisite_error = _check_prerequisites(request, rule);
    if (!prerequisite_error.is_empty()) {
        _set_messages(result, rule, "blocked_messages"_s);
        if (result->messages.is_empty()) {
            result->messages = array_of<String>({"DAS GEHT NOCH"_s, "NICHT."_s});
        }
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(prerequisite_error);
    }
    if (!_check_followup(request, rule, result)) {
        result->flags_after = _snapshot_flags(request, rule);
        return result;
    }
    Array confirm_gates = rule.get("confirm_gates"_s, Array()).to<Array>();
    if (!confirm_gates.is_empty() && !truthy(prop(request, "gates_confirmed"_s))) {
        result->needs_confirmation = true;
        result->confirm_gates = confirm_gates;
        _set_messages(result, confirm_gates[0].to<Dictionary>(), "prompt_messages"_s);
        result->flags_after = _snapshot_flags(request, rule);
        return result;
    }
    // Z. 1208/1210 (`IFGE<9THEN...GOTO400`): die Gewandtheitssperre des
    // Reittierkaufs sitzt NACH der J/N-Frage und VOR der Bezahlung -- wer zu
    // ungeschickt ist, erfaehrt den Preis gar nicht erst.
    String attribute_block = _check_required_attribute(request, rule);
    if (!attribute_block.is_empty()) {
        if (attribute_block.begins_with("attribute_too_low"_s)) {
            _set_messages(result, rule, "attribute_blocked_messages"_s);
        }
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(attribute_block);
    }
    // `ddd.twni.prg` Z. 1145 (`IFPEEK(49355)THENPRINT"HAST DU DOCH!%"`):
    // die Besitzsperre des Lampenkaufs sitzt wie die Gewandtheitssperre
    // NACH der J/N-Frage und VOR der Bezahlung. Sie ist deshalb bewusst
    // nicht `prerequisite_absent_flag_ids` (die greifen vor den Gates) und
    // nicht `repeat_block_flag_id` (der greift noch frueher).
    Dictionary owned_block = rule.get("blocked_by_flag"_s, Dictionary()).to<Dictionary>();
    if (!owned_block.is_empty()) {
        String owned_flag = to_string(owned_block.get("flag_id"_s, ""_s));
        if (prop(request, "flag_state"_s) == nullptr
            || !truthy(invoke(prop(prop(request, "flag_state"_s), "catalog"_s), "has_flag"_s, owned_flag))) {
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("unknown_flag:%s"_s % owned_flag);
        }
        if (truthy(invoke(prop(request, "flag_state"_s), "has_flag"_s, owned_flag))) {
            result->messages = _string_array(owned_block.get("messages"_s, Array()));
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("already_owned:%s"_s % owned_flag);
        }
    }
    // Z. 1133-1137: die zweistellige Stueckzahl steht zwischen dem J/N-Gate
    // und der Preisfrage -- sie bestimmt den Preis (Z. 1138 `Z=J*2`).
    Dictionary quantity_prompt = rule.get("quantity_prompt"_s, Dictionary()).to<Dictionary>();
    if (!quantity_prompt.is_empty()) {
        if (!truthy(prop(request, "quantity_supplied"_s))) {
            result->needs_confirmation = true;
            result->quantity_prompt = quantity_prompt;
            _set_messages(result, rule, "quantity_prompt_messages"_s);
            result->flags_after = _snapshot_flags(request, rule);
            return result;
        }
        // Z. 1137 `IFJ=.THENPRINT"OH.%":GOTO400` -- null Stueck kosten
        // nichts und fragen auch nicht nach Bezahlung.
        if (prop(request, "quantity"_s) <= 0 && quantity_prompt.has("zero_messages"_s)) {
            result->messages = _string_array(quantity_prompt.get("zero_messages"_s, Array()));
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("zero_quantity"_s);
        }
        // `ddd.twni.prg` Z. 3060 `IFJ<5THENPRINT"DU SPINNST JA.%"`: die
        // Alraunen-Auskunft hat statt der Null-Ausnahme ein Mindestgebot.
        if (prop(request, "quantity"_s) < to_int(quantity_prompt.get("minimum"_s, 0))) {
            result->messages = _string_array(quantity_prompt.get("below_minimum_messages"_s, Array()));
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("below_minimum_quantity"_s);
        }
    }
    Dictionary quiz = rule.get("quiz"_s, Dictionary()).to<Dictionary>();
    if (!quiz.is_empty() && !truthy(prop(request, "confirmed"_s))) {
        result->needs_confirmation = true;
        result->quiz = quiz;
        result->quiz_decline_messages = _string_array(quiz.get("intro_decline_messages"_s, Array()));
        _set_messages(result, quiz, "intro_confirm_messages"_s);
        result->flags_after = _snapshot_flags(request, rule);
        return result;
    }
    Dictionary cost = rule.get("cost"_s, Dictionary()).to<Dictionary>();
    // Z. 1220 `Z=320-CH*10`: der Preis kann vom Charisma abhaengen und steht
    // dann nicht als Zahl in der Regel. Einmal aufgeloest, gilt derselbe Wert
    // fuer Preisfrage, Golddeckung und Abbuchung.
    Int cost_gold = _resolve_cost_gold(request, cost);
    if (!cost.is_empty()) {
        if (!truthy(prop(request, "confirmed"_s))) {
            result->needs_confirmation = true;
            result->cost = cost.duplicate();
            result->cost.set("gold"_s, cost_gold);
            result->cost_decline_messages = _string_array(rule.get("cost_decline_messages"_s, Array()));
            result->cost_decline_ends_conversation = truthy(rule.get("cost_decline_ends_conversation"_s, false));
            // **Kurzform bei gesetztem Flag** (Abweichung Nr. 147). `twnj`
            // hat fuer den Bettler ZWEI Verteilerzeilen, die sich nur im
            // Sprungziel unterscheiden:
            //
            //     412 IFH=7ANDN$="BETT"ANDPEEK(49350)=.GOTO1120
            //     422 IFH=7ANDN$="BETT"THENPRINT"LER{13}":GOSUB800:GOTO1125
            //
            // Vor dem Floetenkauf beginnt der Block bei Z. 1120 mit der
            // Floetenerzaehlung und laeuft ueber den Wartepunkt in Z. 1124
            // in die Goldbitte. Danach greift Z. 412 nicht mehr, und Z. 422
            // springt DIREKT auf 1125 -- dieselbe Bitte, ohne die
            // Vorgeschichte. Es ist keine Sperre (`repeat_block_flag_id`),
            // der Bettler nimmt das Goldstueck weiterhin.
            Dictionary short_form = rule.get("cost_prompt_short_form"_s, Dictionary()).to<Dictionary>();
            String short_flag = to_string(short_form.get("flag_id"_s, ""_s));
            if (!short_flag.is_empty() && prop(request, "flag_state"_s) != nullptr
                && truthy(invoke(prop(request, "flag_state"_s), "has_flag"_s, short_flag))) {
                _set_messages(result, short_form, "messages"_s);
            } else {
                _set_messages(result, rule, "cost_prompt_messages"_s);
            }
            result->messages = _fill_gold_placeholder(result->messages, cost_gold);
            result->flags_after = _snapshot_flags(request, rule);
            return result;
        }
        if (cost_gold > 0) {
            if (prop(request, "character_state"_s) == nullptr || prop(prop(request, "character_state"_s), "gold"_s) < cost_gold) {
                _set_messages(result, rule, "insufficient_gold_messages"_s);
                if (result->messages.is_empty()) {
                    result->messages = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
                }
                result->flags_after = _snapshot_flags(request, rule);
                return result->block("insufficient_gold"_s);
            }
        }
    }
    TypedArray<String> set_flags = _string_array(rule.get("set_flag_ids"_s, Array()));
    if (cost_gold > 0 && prop(request, "character_state"_s) != nullptr) {
        Int gold_before = prop(prop(request, "character_state"_s), "gold"_s).to<Int>();
        set_prop(prop(request, "character_state"_s), "gold"_s, clampi(gold_before - cost_gold, 0, GOLD_MAXIMUM));
        result->rewards.set("gold_before"_s, gold_before);
        result->rewards.set("gold_after"_s, prop(prop(request, "character_state"_s), "gold"_s));
        result->rewards.set("gold_delta"_s, prop(prop(request, "character_state"_s), "gold"_s) - gold_before);
    }
    TypedArray<String> grant_items = _string_array(rule.get("grant_item_ids"_s, Array()));
    TypedArray<String> consume_items = _string_array(rule.get("consume_item_ids"_s, Array()));
    String target_error = _validate_mutation_targets(request, set_flags, grant_items, consume_items);
    if (!target_error.is_empty()) {
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(target_error);
    }
    for (String item_id : consume_items) {
        if (prop(request, "quest_item_state"_s) == nullptr
            || !truthy(invoke(prop(request, "quest_item_state"_s), "has_quest_item"_s, item_id))) {
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("missing_item:%s"_s % item_id);
        }
    }
    for (String flag_id : set_flags) {
        if (prop(request, "flag_state"_s) == nullptr || !truthy(invoke(prop(request, "flag_state"_s), "set_flag"_s, flag_id, true))) {
            result->flags_after = _snapshot_flags(request, rule);
            return result->block("set_flag_failed:%s"_s % flag_id);
        }
    }
    for (String item_id : consume_items) {
        invoke(prop(request, "quest_item_state"_s), "consume_quest_item"_s, item_id);
        result->consumed_items.append(item_id);
    }
    for (String item_id : grant_items) {
        if (prop(request, "quest_item_state"_s) != nullptr
            && truthy(invoke(prop(request, "quest_item_state"_s), "grant_quest_item"_s, item_id))) {
            result->granted_items.append(item_id);
        }
    }
    String equipment_error = _grant_equipment(request, result, rule);
    if (!equipment_error.is_empty()) {
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(equipment_error);
    }
    String vehicle_error = _grant_vehicle(request, result, rule);
    if (!vehicle_error.is_empty()) {
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(vehicle_error);
    }
    String counter_error = _add_to_counter_flag(request, result, rule);
    if (!counter_error.is_empty()) {
        result->flags_after = _snapshot_flags(request, rule);
        return result->block(counter_error);
    }
    Dictionary reward = rule.get("reward"_s, Dictionary()).to<Dictionary>();
    if (!reward.is_empty()) {
        _apply_reward(request, result, reward);
    }
    _set_messages(result, rule, "messages"_s);
    // Z. 1222 `X=29:Y=36` steht VOR dem `GOTO897` -- der Kauf versetzt den
    // Spieler in die Stalltasche vor dem Ausgang. Angewendet wird das erst
    // vom Stadtcontroller, hier wird es nur weitergereicht.
    Dictionary move_target = rule.get("move_player_to"_s, Dictionary()).to<Dictionary>();
    if (!move_target.is_empty()) {
        result->player_position = Vector2i(to_int(move_target.get("x"_s, 0)), to_int(move_target.get("y"_s, 0)));
        result->has_player_position = true;
    }
    // Z. 1222 `GOTO897` statt `GOTO400`.
    result->ends_conversation = truthy(rule.get("ends_conversation"_s, false));
    result->quest_step_before = to_string(rule.get("quest_step_before"_s, ""_s));
    result->quest_step_after = to_string(rule.get("quest_step_after"_s, ""_s));
    result->flags_after = _snapshot_flags(request, rule);
    result->success = true;
    return result;
}

// Z. 1220 `Z=320-CH*10` (Ackbah, Pferd) bzw. `Z=900-CH*25` (Gaht, Einhorn):
// der Preis haengt am Charisma. Regeln mit festem Preis nennen weiterhin nur
// `gold`. Negativ werden kann die Formel nicht -- das Charisma ist bei 18
// gedeckelt, also bleiben mindestens 140 bzw. 450 Gold stehen.
Int KeywordInteractionService::_resolve_cost_gold(Ref<RefCounted> request, Dictionary cost) {
    // `ddd.twni.prg` Z. 1138 `Z=J*2`: der Fackelpreis haengt an der
    // getippten Stueckzahl.
    if (cost.has("gold_per_unit"_s)) {
        return (to_int(cost.get("gold_per_unit"_s, 0)) * prop(request, "quantity"_s)).to<Int>();
    }
    if (!cost.has("gold_base"_s)) {
        return to_int(cost.get("gold"_s, 0));
    }
    Int gold = to_int(cost.get("gold_base"_s, 0));
    Int per_charisma = to_int(cost.get("gold_per_charisma"_s, 0));
    if (per_charisma != 0 && prop(request, "character_state"_s) != nullptr) {
        gold += per_charisma * to_int(prop(prop(request, "character_state"_s), "charisma"_s));
    }
    return gold;
}

// Z. 9000 `PRINT"ABER"Z"GOLD-"`: BASIC druckt die Zahl mit fuehrendem
// Leerzeichen, die fertige Zeile heisst also "ABER 140 GOLD-".
TypedArray<String> KeywordInteractionService::_fill_gold_placeholder(TypedArray<String> lines, Int gold) {
    TypedArray<String> out;
    for (String line : lines) {
        out.append(line.replace(GOLD_PLACEHOLDER, str(gold)));
    }
    return out;
}

// Z. 422 `...ANDPEEK(49157)=1GOTO1200`: der Einhornhandel in Gaht ist nur
// zu Fuss ansprechbar. Ohne Reisezustand ist die Bedingung nicht pruefbar --
// dann gilt sie als nicht erfuellt, damit ein fehlender Zustand auffaellt,
// statt die Sperre stillschweigend aufzuheben.
bool KeywordInteractionService::_travel_mode_allows(Ref<RefCounted> request, Dictionary rule) {
    Array allowed = rule.get("requires_travel_mode"_s, Array()).to<Array>();
    if (allowed.is_empty()) {
        return true;
    }
    if (prop(request, "travel_state"_s) == nullptr) {
        return false;
    }
    // JSON liefert Zahlen als float -- `Array.has(int)` waere hier eine
    // Typfalle, deshalb der ausgeschriebene Vergleich.
    for (Variant value : allowed) {
        if (to_int(value) == prop(prop(request, "travel_state"_s), "mode"_s)) {
            return true;
        }
    }
    return false;
}

// Z. 1208 `IFGE<9`: eine Mindestanforderung an ein Grundattribut, die den
// ganzen Handel absagt. Leerer Rueckgabewert heisst "keine Sperre".
String KeywordInteractionService::_check_required_attribute(Ref<RefCounted> request, Dictionary rule) {
    Dictionary requirement = rule.get("requires_attribute"_s, Dictionary()).to<Dictionary>();
    if (requirement.is_empty()) {
        return ""_s;
    }
    String attribute = to_string(requirement.get("attribute"_s, ""_s));
    if (!REQUIRABLE_ATTRIBUTES().has(attribute)) {
        return "unknown_attribute:%s"_s % attribute;
    }
    if (prop(request, "character_state"_s) == nullptr) {
        return "no_character_state"_s;
    }
    if (to_int(invoke(prop(request, "character_state"_s), "get"_s, attribute)) >= to_int(requirement.get("minimum"_s, 0))) {
        return ""_s;
    }
    return "attribute_too_low:%s"_s % attribute;
}

// `grant_equipment` legt Ausruestung in den Besitz des Charakters
// (Abweichung Nr. 214.6).
//
// **Warum das ein eigener Effekt sein muss:** das Original schreibt mit
// `POKE49248+K,1` in EIN Besitz-Array, aus dem sich Laden UND Questgewinne
// bedienen. Der Port trennt Questgegenstaende (`QuestItemState`) von
// Ausruestung (`CharacterData.owned_*_ids`) -- `grant_item_ids` erreicht
// das zweite nicht.
//
// Der belegte Fall: `twnh` Z. 1180 `POKE49272,1` nach dem Erfahrungsquiz.
// `49272 = 49248 + 24`, und `W$(24)` ist `MAGISCHE RUESTUNG` -- der
// Quizgewinn IST die Ruestung. Sie ist im ganzen Spiel nirgends kaeuflich
// (Z. 2003/2024 sparen den Buchstaben `G` doppelt aus), dies ist also der
// einzige Weg zu ihr. Und ohne sie sperrt die Schatzkammertuer
// (`DungeonItemUseService`, Nr. 173) -- die Questkette um den
// Kristallsplitter war im Port unerreichbar.
String KeywordInteractionService::_grant_equipment(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule) {
    Array entries = rule.get("grant_equipment"_s, Array()).to<Array>();
    if (entries.is_empty()) {
        return ""_s;
    }
    if (prop(request, "character_state"_s) == nullptr) {
        return "grant_equipment_without_character"_s;
    }
    for (Variant raw : entries) {
        Dictionary entry = raw.to<Dictionary>();
        String slot = to_string(entry.get("slot"_s, ""_s));
        Int item_id = to_int(entry.get("id"_s, -1));
        if (!array({EquipmentService::SLOT_WEAPON, EquipmentService::SLOT_ARMOR, EquipmentService::SLOT_SHIELD}).has(slot)) {
            return "grant_equipment_unknown_slot:%s"_s % slot;
        }
        if (InventoryService::grant_item(prop(request, "character_state"_s).to<CharacterData>(), slot, item_id)) {
            invoke(prop(result, "granted_equipment"_s), "append"_s, dict({{"slot"_s, slot}, {"id"_s, item_id}}));
        }
    }
    return ""_s;
}

// `grant_vehicle` legt ein Fahrzeug auf seinen Standort, statt ein
// Questitem zu vergeben -- Originalmuster `ddd.twne.prg` Z. 1180
// (`POKE49160,48:POKE49164,35` nach dem Kauf der Einmann-Segeljolle,
// siehe docs/ship_system_analysis.md Abschnitt 3). Leerer Rueckgabewert
// heisst "nichts zu tun oder erfolgreich".
String KeywordInteractionService::_grant_vehicle(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule) {
    Dictionary vehicle = rule.get("grant_vehicle"_s, Dictionary()).to<Dictionary>();
    if (vehicle.is_empty()) {
        return ""_s;
    }
    if (prop(request, "travel_state"_s) == nullptr) {
        return "no_travel_state"_s;
    }
    Int slot = to_int(vehicle.get("slot"_s, 0));
    if (slot < TravelState::FIRST_VEHICLE_SLOT || slot > TravelState::LAST_VEHICLE_SLOT) {
        return "unknown_vehicle_slot:%d"_s % slot;
    }
    // Bewusst OHNE Besitzpruefung: Z. 1180 sind zwei blanke POKEs ohne
    // jede Bedingung, und der Kauf traegt im Original keinen
    // Wiederholungsschutz. Wer ein zweites Mal zahlt, bekommt sein Schiff
    // an den Ankerplatz zurueckgelegt -- das ist Originalverhalten, kein
    // Versehen, und die einzige Moeglichkeit, ein weit entfernt
    // abgestelltes Schiff wieder in die Naehe zu holen.
    Vector2i position = Vector2i(to_int(vehicle.get("x"_s, 0)), to_int(vehicle.get("y"_s, 0)));
    invoke(prop(request, "travel_state"_s), "acquire_vehicle"_s, slot, position);
    prop(result, "rewards"_s).set("vehicle_slot"_s, slot);
    prop(result, "rewards"_s).set("vehicle_position"_s, position);
    return ""_s;
}

// `ddd.twni.prg` Z. 1138-1139: `I=PEEK(49356)+J : IFI>99THENI=99 :
// POKE49356,I`. Ein Zaehler-Weltflag wird um `per_unit * Stueckzahl`
// erhoeht und dabei am Maximum des Katalogs gekappt -- der Deckel greift
// NACH der Bezahlung, wer mit vollem Vorrat kauft zahlt trotzdem.
String KeywordInteractionService::_add_to_counter_flag(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule) {
    Dictionary counter = rule.get("add_to_flag"_s, Dictionary()).to<Dictionary>();
    if (counter.is_empty()) {
        return ""_s;
    }
    String flag_id = to_string(counter.get("flag_id"_s, ""_s));
    if (prop(request, "flag_state"_s) == nullptr || prop(prop(request, "flag_state"_s), "catalog"_s) == nullptr
        || !truthy(invoke(prop(prop(request, "flag_state"_s), "catalog"_s), "has_flag"_s, flag_id))) {
        return "unknown_flag:%s"_s % flag_id;
    }
    Int amount = to_int(counter.get("per_unit"_s, 1)) * maxi(prop(request, "quantity"_s).to<Int>(), 1);
    Int before = to_int(invoke(prop(request, "flag_state"_s), "get_value"_s, flag_id));
    Int maximum = to_int(invoke(prop(prop(request, "flag_state"_s), "catalog"_s), "get_maximum"_s, flag_id));
    Int after = mini(before + amount, maximum);
    if (!truthy(invoke(prop(request, "flag_state"_s), "set_value"_s, flag_id, after))) {
        return "set_flag_failed:%s"_s % flag_id;
    }
    prop(result, "rewards"_s).set("flag_id"_s, flag_id);
    prop(result, "rewards"_s).set("flag_before"_s, before);
    prop(result, "rewards"_s).set("flag_after"_s, after);
    return ""_s;
}

String KeywordInteractionService::_validate_mutation_targets(
    Ref<RefCounted> request, TypedArray<String> set_flags, TypedArray<String> grant_items, TypedArray<String> consume_items) {
    for (String flag_id : set_flags) {
        if (prop(request, "flag_state"_s) == nullptr || prop(prop(request, "flag_state"_s), "catalog"_s) == nullptr
            || !truthy(invoke(prop(prop(request, "flag_state"_s), "catalog"_s), "has_flag"_s, flag_id))) {
            return "unknown_flag:%s"_s % flag_id;
        }
    }
    for (String item_id : grant_items) {
        if (prop(request, "quest_item_state"_s) == nullptr
            || !truthy(invoke(prop(prop(request, "quest_item_state"_s), "definitions"_s), "has"_s, item_id))) {
            return "unknown_item:%s"_s % item_id;
        }
    }
    for (String item_id : consume_items) {
        if (prop(request, "quest_item_state"_s) == nullptr
            || !truthy(invoke(prop(prop(request, "quest_item_state"_s), "definitions"_s), "has"_s, item_id))) {
            return "unknown_item:%s"_s % item_id;
        }
    }
    return ""_s;
}

String KeywordInteractionService::_check_prerequisites(Ref<RefCounted> request, Dictionary rule) {
    for (String flag_id : _string_array(rule.get("prerequisite_flag_ids"_s, Array()))) {
        if (prop(request, "flag_state"_s) == nullptr || !truthy(invoke(prop(request, "flag_state"_s), "has_flag"_s, flag_id))) {
            return "missing_flag:%s"_s % flag_id;
        }
    }
    for (String flag_id : _string_array(rule.get("prerequisite_absent_flag_ids"_s, Array()))) {
        if (prop(request, "flag_state"_s) == nullptr || truthy(invoke(prop(request, "flag_state"_s), "has_flag"_s, flag_id))) {
            return "present_flag:%s"_s % flag_id;
        }
    }
    for (String item_id : _string_array(rule.get("required_item_ids"_s, Array()))) {
        if (prop(request, "quest_item_state"_s) == nullptr
            || !truthy(invoke(prop(request, "quest_item_state"_s), "has_quest_item"_s, item_id))) {
            return "missing_item:%s"_s % item_id;
        }
    }
    return ""_s;
}

bool KeywordInteractionService::_check_followup(Ref<RefCounted> request, Dictionary rule, Ref<RefCounted> result) {
    String expected = to_string(rule.get("required_followup_text"_s, ""_s));
    if (expected.is_empty()) {
        return true;
    }
    String actual = KeywordCatalog::normalize_keyword(prop(request, "followup_text"_s).to<String>());
    if (actual == expected) {
        return true;
    }
    _set_messages(cast<KeywordInteractionResult>(result), rule, "wrong_followup_messages"_s);
    if (truthy(invoke(prop(result, "messages"_s), "is_empty"_s))) {
        set_prop(result, "messages"_s, array({"UNMÖGLICH, MEINE"_s, "MÄNNER HABEN DA"_s, "SCHON GESUCHT."_s}));
    }
    set_prop(result, "blocked_reason"_s, "wrong_followup:%s"_s % actual);
    return false;
}

void KeywordInteractionService::_apply_reward(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary reward) {
    if (prop(request, "character_state"_s) == nullptr) {
        return;
    }
    Int gold = to_int(reward.get("gold"_s, 0));
    if (gold != 0) {
        Int before = prop(prop(request, "character_state"_s), "gold"_s).to<Int>();
        set_prop(prop(request, "character_state"_s), "gold"_s, clampi(before + gold, 0, GOLD_MAXIMUM));
        prop(result, "rewards"_s).set("gold_before"_s, before);
        prop(result, "rewards"_s).set("gold_after"_s, prop(prop(request, "character_state"_s), "gold"_s));
        prop(result, "rewards"_s).set("gold_delta"_s, prop(prop(request, "character_state"_s), "gold"_s) - before);
    }
}

Dictionary KeywordInteractionService::_snapshot_flags(Ref<RefCounted> request, Dictionary rule) {
    if (request == nullptr || prop(request, "flag_state"_s) == nullptr) {
        return Dictionary();
    }
    TypedArray<String> ids;
    for (String key : array_of<String>({"prerequisite_flag_ids"_s, "prerequisite_absent_flag_ids"_s, "set_flag_ids"_s})) {
        for (String flag_id : _string_array(rule.get(key, Array()))) {
            if (!ids.has(flag_id)) {
                ids.append(flag_id);
            }
        }
    }
    String repeat_flag = to_string(rule.get("repeat_block_flag_id"_s, ""_s));
    if (!repeat_flag.is_empty() && !ids.has(repeat_flag)) {
        ids.append(repeat_flag);
    }
    return invoke(prop(request, "flag_state"_s), "snapshot"_s, ids).to<Dictionary>();
}

TypedArray<String> KeywordInteractionService::_string_array(Variant value) {
    TypedArray<String> result;
    if (is<Array>(value)) {
        for (Variant item : each<Variant>(value)) {
            result.append(to_string(item));
        }
    }
    return result;
}

// Setzt `messages` samt der zugehoerigen Seitenumbrueche. Die Texte in
// data/quests/dialogue_rules.json stehen als Original-PRINT-Zeilen; wo das
// Original mitten in der Rede ein GOSUB960 hat, nennt
// `<feld>_page_break_after` die 0-basierten Zeilenindizes davor.
void KeywordInteractionService::_set_messages(Ref<KeywordInteractionResult> result, Dictionary source, String field) {
    result->messages = _string_array(source.get(field, Array()));
    result->message_page_breaks = _int_array(source.get("%s_page_break_after"_s % field, Array()));
    // `<feld>_page_break_blank_lines` nennt je Zeilenindex, wie viele
    // Leerzeilen HINTER dem dortigen Umbruch stehen (Abweichung Nr. 270).
    result->message_page_break_blank_lines = _int_map(source.get("%s_page_break_blank_lines"_s % field, Dictionary()));
    result->message_leading_blank_lines = to_int(source.get("%s_leading_blank_lines"_s % field, 0));
    // `<feld>_emphasis` nennt je Zeilenindex die Zahl der weiss
    // hervorgehobenen Zeichen am Zeilenanfang (Z. 2842).
    result->message_emphasis = _int_map(source.get("%s_emphasis"_s % field, Dictionary()));
    // `<feld>_delays` nennt je Zeilenindex eine Kunstpause in Sekunden
    // (`FORI=1TO2E3:NEXT`, twni Z. 3050/3051).
    result->message_delays = _float_map(source.get("%s_delays"_s % field, Dictionary()));
    // `<feld>_tail_colour` nennt je Zeilenindex, ab welchem Zeichen die
    // Zeile ein eigenes Farbsteuerbyte traegt (twnc Z. 1154, Nr. 295).
    result->message_tail_colours = _tail_colour_map(source.get("%s_tail_colour"_s % field, Dictionary()));
}

// Zeilenindex -> `{"split": int, "petscii": int}`. Ein Eintrag ohne
// brauchbares `split` oder `petscii` faellt weg. Ein ausgeschriebenes
// `split` 0 faerbt die ganze Zeile (Nr. 443).
Dictionary KeywordInteractionService::_tail_colour_map(Variant value) {
    Dictionary out;
    if (!is<Dictionary>(value)) {
        return out;
    }
    for (Variant key : value.to<Dictionary>().keys()) {
        Variant entry = value.to<Dictionary>()[key];
        if (!is<Dictionary>(entry)) {
            continue;
        }
        Int split = to_int(entry.to<Dictionary>().get("split"_s, -1));
        Int petscii = to_int(entry.to<Dictionary>().get("petscii"_s, -1));
        if (split < 0 || petscii < 0) {
            continue;
        }
        out.set(to_int(key), dict({{"split"_s, split}, {"petscii"_s, petscii}}));
    }
    return out;
}

Dictionary KeywordInteractionService::_float_map(Variant value) {
    Dictionary out;
    if (is<Dictionary>(value)) {
        for (Variant key : value.to<Dictionary>().keys()) {
            out.set(to_int(key), to_float(value.to<Dictionary>()[key]));
        }
    }
    return out;
}

Dictionary KeywordInteractionService::_int_map(Variant value) {
    Dictionary out;
    if (is<Dictionary>(value)) {
        for (Variant key : value.to<Dictionary>().keys()) {
            out.set(to_int(key), to_int(value.to<Dictionary>()[key]));
        }
    }
    return out;
}

TypedArray<Int> KeywordInteractionService::_int_array(Variant value) {
    TypedArray<Int> out;
    if (is<Array>(value)) {
        for (Variant item : each<Variant>(value)) {
            out.append(to_int(item));
        }
    }
    return out;
}

static const ClassBinder<KeywordInteractionService> binder_KeywordInteractionService(
    "KeywordInteractionService", "res://scripts/quests/keyword_interaction_service.gd",
    [](ClassInfo& c) { c.field("catalog", &KeywordInteractionService::catalog); });

}  // namespace ddd
