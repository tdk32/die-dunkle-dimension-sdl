#include "game/locations/cerfax_dialogue_data.h"

namespace ddd {

// Neues Astralmaximum fuer eine Stufe (Original: `J=SU*25-26`).
Int CerfaxDialogueData::magic_receptivity_for_level(Int level) {
    return level * magic_receptivity_per_level - magic_receptivity_offset;
}

void CerfaxDialogueData::add_topic(Ref<CerfaxDialogueData::Topic> topic) {
    _topics.set(topic->keyword, topic);
}

Ref<CerfaxDialogueData::Topic> CerfaxDialogueData::get_topic(String keyword) {
    return _topics.get(keyword, Variant()).to<CerfaxDialogueData::Topic>();
}

bool CerfaxDialogueData::has_topic(String keyword) {
    return _topics.has(keyword);
}

Int CerfaxDialogueData::topic_count() {
    return _topics.size();
}

// Original-Schimpfwortfilter (ddd.twnb.prg Zeile 415):
// N$="FICK" ODER N$="PISS" ODER MID$(N$,2)="OTZ" ODER N$="ARSC" ODER N$="PORN".
bool CerfaxDialogueData::is_insult(String keyword) {
    if (insult_keywords.has(keyword)) {
        return true;
    }
    if (insult_suffix_match != ""_s && keyword.length() == 4) {
        return keyword.substr(1, 3) == insult_suffix_match;
    }
    return false;
}

static const ClassBinder<CerfaxDialogueData> binder_CerfaxDialogueData(
    "CerfaxDialogueData", "res://scripts/locations/cerfax_dialogue_data.gd", [](ClassInfo& c) {
        c.field("greeting_lines", &CerfaxDialogueData::greeting_lines);
        c.field("default_echo", &CerfaxDialogueData::default_echo);
        c.field("default_pages", &CerfaxDialogueData::default_pages);
        c.field("quick_answer_keyword", &CerfaxDialogueData::quick_answer_keyword);
        c.field("quick_answer_chance", &CerfaxDialogueData::quick_answer_chance);
        c.field("insult_echo", &CerfaxDialogueData::insult_echo);
        c.field("insult_pages", &CerfaxDialogueData::insult_pages);
        c.field("insult_keywords", &CerfaxDialogueData::insult_keywords);
        c.field("insult_suffix_match", &CerfaxDialogueData::insult_suffix_match);
        c.field("no_answer_message", &CerfaxDialogueData::no_answer_message);
        c.field("abort_chance", &CerfaxDialogueData::abort_chance);
        c.field("abort_echo", &CerfaxDialogueData::abort_echo);
    });

String CerfaxDialogueData::Topic::joined_text() {
    TypedArray<String> parts;
    for (PackedStringArray page : pages) {
        parts.append(" "_s.join(page));
    }
    return " "_s.join(PackedStringArray(parts));
}

static const ClassBinder<CerfaxDialogueData::Topic> binder_CerfaxDialogueData_Topic("CerfaxDialogueData::Topic", "", [](ClassInfo& c) {
    c.field("keyword", &CerfaxDialogueData::Topic::keyword);
    c.field("echo", &CerfaxDialogueData::Topic::echo);
    c.field("pages", &CerfaxDialogueData::Topic::pages);
    c.field("yes_pages", &CerfaxDialogueData::Topic::yes_pages);
    c.field("no_pages", &CerfaxDialogueData::Topic::no_pages);
    c.field("triggers_heal", &CerfaxDialogueData::Topic::triggers_heal);
    c.field("no_triggers_heal", &CerfaxDialogueData::Topic::no_triggers_heal);
    c.field("ends_conversation", &CerfaxDialogueData::Topic::ends_conversation);
});

}  // namespace ddd
