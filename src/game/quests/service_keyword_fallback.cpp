#include "game/quests/service_keyword_fallback.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/keyword_catalog.h"

namespace ddd {

const TypedArray<String>& ServiceKeywordFallback::GATE_FIELDS() {
    static const TypedArray<String> value = array_of<String>(
        {"confirm_gates"_s, "cost"_s, "cost_prompt_messages"_s, "cost_prompt_short_form"_s, "quiz"_s, "quiz_questions"_s,
         "quantity_prompt"_s, "grant_item_ids"_s, "set_flag_ids"_s, "clear_flag_ids"_s, "reward"_s, "repeat_block_flag_id"_s,
         "required_followup_text"_s, "prerequisite_flag_ids"_s, "prerequisite_absent_flag_ids"_s, "travel_modes"_s});
    return value;
}

Ref<KeywordCatalog>& ServiceKeywordFallback::_catalog() {
    static Ref<KeywordCatalog> value = nullptr;
    return value;
}

Int& ServiceKeywordFallback::_catalog_stamp() {
    static Int value = -1;
    return value;
}

// Der Zwischenspeicher haelt den Regelkatalog fuer die ganze Laufzeit --
// im Spiel richtig, im Editor eine Falle: dort aendert sich
// `dialogue_rules.json` waehrend der Sitzung. Am 2026-08-23 hat das fuenf
// Tests rot gemeldet, obwohl die Daten stimmten (dieselbe Suite lief
// headless gruen). Ein Neuschreiben der Skriptdatei loest es nicht, der
// statische Wert ueberlebt den Reload.
//
// Der Zeitstempel der Regeldatei kostet einen Dateisystemzugriff und macht
// den Zwischenspeicher selbstheilend. In einem exportierten Spiel liegt
// die Datei im PCK und `get_modified_time` liefert konstant 0 -- dann
// greift der Zwischenspeicher wie bisher.
Ref<KeywordCatalog> ServiceKeywordFallback::_shared_catalog() {
    Int stamp = FileAccess::get_modified_time(KeywordCatalog::RULES_PATH);
    if (_catalog() != nullptr && stamp == _catalog_stamp()) {
        return _catalog();
    }
    Ref<KeywordCatalog> fresh = make<KeywordCatalog>();
    if (!fresh->load_default()) {
        return _catalog();
    }
    _catalog() = fresh;
    _catalog_stamp() = stamp;
    return _catalog();
}

bool ServiceKeywordFallback::has_gate(Dictionary rule) {
    for (String field : GATE_FIELDS()) {
        if (!rule.has(field)) {
            continue;
        }
        Variant value = rule[field];
        if (is<Array>(value) && value.to<Array>().is_empty()) {
            continue;
        }
        if (is<Dictionary>(value) && value.to<Dictionary>().is_empty()) {
            continue;
        }
        if (is<String>(value) && to_string(value).is_empty()) {
            continue;
        }
        return true;
    }
    return false;
}

// Die Antwortzeilen einer torlosen Regel dieses NPC -- oder ein leeres
// Array, wenn es keine gibt oder sie ein Tor traegt.
TypedArray<String> ServiceKeywordFallback::lines_for(String location_id, String npc_id, String keyword) {
    TypedArray<String> empty;
    Ref<KeywordCatalog> catalog = _shared_catalog();
    if (catalog == nullptr) {
        return empty;
    }
    String normalized = KeywordCatalog::normalize_keyword(keyword);
    if (normalized.is_empty()) {
        return empty;
    }
    Dictionary rule = catalog->get_rule(location_id, npc_id, normalized);
    if (rule.is_empty() || has_gate(rule)) {
        return empty;
    }
    TypedArray<String> lines;
    for (Variant line : each<Variant>(rule.get("messages"_s, Array()))) {
        lines.append(to_string(line));
    }
    return lines;
}

// Die Wortergaenzung derselben Regel (Original: `PRINT"ULLAH{13}"` direkt
// nach dem Sprung). Leer, wenn es keine gibt.
String ServiceKeywordFallback::echo_for(String location_id, String npc_id, String keyword) {
    Ref<KeywordCatalog> catalog = _shared_catalog();
    if (catalog == nullptr) {
        return ""_s;
    }
    String normalized = KeywordCatalog::normalize_keyword(keyword);
    if (normalized.is_empty()) {
        return ""_s;
    }
    Dictionary rule = catalog->get_rule(location_id, npc_id, normalized);
    if (rule.is_empty() || has_gate(rule)) {
        return ""_s;
    }
    return to_string(rule.get("echo"_s, ""_s));
}

// `twng` Z. 1120 der G64 lautet `PRINT"{11}{13}"` -- CRSR RUNTER statt der
// Wortergaenzung. Das schreibt an der Cursorstelle NICHTS, der Eingabecursor
// aus Z. 930 bleibt also stehen (Abweichung Nr. 214.8.2, in VICE gemessen).
//
// Ausgerechnet `OPEC` ist der Verteilerzweig OHNE `IFH=`-Bedingung -- er
// gilt fuer jede Rolle Ackbahs, also gerade fuer die Dienstleister, die
// diesen Rueckfallweg brauchen. Ohne diese Abfrage haetten die
// Nicht-Dienstleister den stehenden Cursor und Heiler, Wirt, Kraeuterweib
// und Trainer ein Leerzeichen: zwei Umsetzungen derselben Originalzeile.
bool ServiceKeywordFallback::keeps_cursor_for(String location_id, String npc_id, String keyword) {
    Ref<KeywordCatalog> catalog = _shared_catalog();
    if (catalog == nullptr) {
        return false;
    }
    String normalized = KeywordCatalog::normalize_keyword(keyword);
    if (normalized.is_empty()) {
        return false;
    }
    Dictionary rule = catalog->get_rule(location_id, npc_id, normalized);
    if (rule.is_empty() || has_gate(rule)) {
        return false;
    }
    return truthy(rule.get("echo_keeps_cursor"_s, false));
}

// Der fertige Wortergaenzungsschritt einer Dienstleisterklasse -- die
// vollstaendige Reihenfolge des Originals an EINER Stelle, damit die fuenf
// Klassen nicht auseinanderdriften:
//
//   1. `preset_echo`: die Ergaenzung, die die Klasse selbst kennt
//      (`ECHOES`/`SHARED_ECHOES`, Z. 413/414/420/421 und die Rollenworte).
//   2. sonst die Ergaenzung der Verteilerregel (Abweichung Nr. 149).
//   3. sonst: laesst die Regel den Cursor stehen? Dann kein Zeichen
//      (Z. 1120 der G64, Nr. 214.8.2).
//   4. sonst das Leerzeichen aus Z. 440.
Ref<LocationDialogueStep> ServiceKeywordFallback::echo_step(
    String location_id, String npc_id, String keyword, String preset_echo, String default_echo) {
    String echo = preset_echo;
    if (echo.is_empty()) {
        echo = echo_for(location_id, npc_id, keyword);
    }
    if (echo.is_empty() && keeps_cursor_for(location_id, npc_id, keyword)) {
        return LocationDialogueStep::cursor_keeping_append();
    }
    if (echo.is_empty()) {
        echo = default_echo;
    }
    return LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, echo);
}

// Die Seitenumbrueche derselben Regel (`GOSUB960`).
TypedArray<Int> ServiceKeywordFallback::page_breaks_for(String location_id, String npc_id, String keyword) {
    TypedArray<Int> breaks;
    Ref<KeywordCatalog> catalog = _shared_catalog();
    if (catalog == nullptr) {
        return breaks;
    }
    String normalized = KeywordCatalog::normalize_keyword(keyword);
    if (normalized.is_empty()) {
        return breaks;
    }
    Dictionary rule = catalog->get_rule(location_id, npc_id, normalized);
    if (rule.is_empty() || has_gate(rule)) {
        return breaks;
    }
    for (Variant entry : each<Variant>(rule.get("messages_page_break_after"_s, Array()))) {
        breaks.append(to_int(entry));
    }
    return breaks;
}

static const ClassBinder<ServiceKeywordFallback> binder_ServiceKeywordFallback(
    "ServiceKeywordFallback", "res://scripts/quests/service_keyword_fallback.gd", [](ClassInfo&) {

    });

}  // namespace ddd
