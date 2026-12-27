#include "game/fire_castle/fire_castle_dialogue_data.h"

namespace ddd {

// Die beiden Zeilen der Sprecherkopfzeile (Z. 800/801/802/810/819):
// "DER WÄCHTER" und "SAGT:". Zwei Zeilen, weil "DER FEUERTEUFEL" das
// 16 Zeichen breite Fenster sonst sprengen wuerde.
PackedStringArray FireCastleDialogueData::speaker_header_lines(String role) {
    PackedStringArray lines;
    lines.append(speaker_prefix + to_string(speaker_names.get(role, ""_s)));
    lines.append(speaker_suffix);
    return lines;
}

// Erstes passendes Thema in Original-Reihenfolge (die IF-Kette Z. 401-421
// prueft der Reihe nach; `requires` bildet die zusaetzlichen Bedingungen ab).
Ref<FireCastleDialogueData::Topic> FireCastleDialogueData::find_topic(String keyword, String role, Dictionary conditions) {
    for (Ref<FireCastleDialogueData::Topic> topic : topics) {
        if (topic->keyword != keyword || !topic->matches_role(role)) {
            continue;
        }
        if (topic->requires_ != ""_s && !truthy(conditions.get(topic->requires_, false))) {
            continue;
        }
        return topic;
    }
    return nullptr;
}

Ref<FireCastleDialogueData::Topic> FireCastleDialogueData::get_topic_by_id(String topic_id) {
    for (Ref<FireCastleDialogueData::Topic> topic : topics) {
        if (topic->id == topic_id) {
            return topic;
        }
    }
    return nullptr;
}

Ref<FireCastleDialogueData::Scene> FireCastleDialogueData::get_scene(String scene_id) {
    return fulgar_scenes.get(scene_id, Variant()).to<FireCastleDialogueData::Scene>();
}

// Original-Schimpfwortfilter (Z. 415): N$="FICK" ODER "PISS" ODER
// MID$(N$,2)="OTZ" ODER "ARSC" ODER "PORN".
bool FireCastleDialogueData::is_insult(String keyword) {
    if (insult_keywords.has(keyword)) {
        return true;
    }
    if (insult_suffix_match != ""_s && keyword.length() == 4) {
        return keyword.substr(1, 3) == insult_suffix_match;
    }
    return false;
}

static const ClassBinder<FireCastleDialogueData> binder_FireCastleDialogueData(
    "FireCastleDialogueData", "res://scripts/fire_castle/fire_castle_dialogue_data.gd", [](ClassInfo& c) {
        c.field("speaker_prefix", &FireCastleDialogueData::speaker_prefix);
        c.field("speaker_suffix", &FireCastleDialogueData::speaker_suffix);
        c.field("speaker_names", &FireCastleDialogueData::speaker_names);
        c.field("self_intro_chance", &FireCastleDialogueData::self_intro_chance);
        c.field("self_intro_keyword", &FireCastleDialogueData::self_intro_keyword);
        c.field("abort_chance", &FireCastleDialogueData::abort_chance);
        c.field("abort_echo", &FireCastleDialogueData::abort_echo);
        c.field("farewell_keyword", &FireCastleDialogueData::farewell_keyword);
        c.field("farewell_lines", &FireCastleDialogueData::farewell_lines);
        c.field("default_echo", &FireCastleDialogueData::default_echo);
        c.field("default_pages", &FireCastleDialogueData::default_pages);
        c.field("insult_echo", &FireCastleDialogueData::insult_echo);
        c.field("insult_keywords", &FireCastleDialogueData::insult_keywords);
        c.field("insult_suffix_match", &FireCastleDialogueData::insult_suffix_match);
        c.field("insult_pages", &FireCastleDialogueData::insult_pages);
        c.field("topics", &FireCastleDialogueData::topics);
    });

bool FireCastleDialogueData::Topic::matches_role(String role) {
    return roles.has(role);
}

static const ClassBinder<FireCastleDialogueData::Topic> binder_FireCastleDialogueData_Topic(
    "FireCastleDialogueData::Topic", "", [](ClassInfo& c) {
        c.field("id", &FireCastleDialogueData::Topic::id);
        c.field("keyword", &FireCastleDialogueData::Topic::keyword);
        c.field("echo", &FireCastleDialogueData::Topic::echo);
        c.field("roles", &FireCastleDialogueData::Topic::roles);
        c.field("requires", &FireCastleDialogueData::Topic::requires_);
        c.field("pages", &FireCastleDialogueData::Topic::pages);
        c.field("yes_pages", &FireCastleDialogueData::Topic::yes_pages);
        c.field("no_pages", &FireCastleDialogueData::Topic::no_pages);
        c.field("ends_conversation", &FireCastleDialogueData::Topic::ends_conversation);
    });

static const ClassBinder<FireCastleDialogueData::Scene> binder_FireCastleDialogueData_Scene(
    "FireCastleDialogueData::Scene", "", [](ClassInfo& c) {
        c.field("id", &FireCastleDialogueData::Scene::id);
        c.field("header", &FireCastleDialogueData::Scene::header);
        c.field("narrator", &FireCastleDialogueData::Scene::narrator);
        c.field("pages", &FireCastleDialogueData::Scene::pages);
        c.field("page_break_blank_lines", &FireCastleDialogueData::Scene::page_break_blank_lines);
        c.field("effects", &FireCastleDialogueData::Scene::effects);
        c.field("ends_conversation", &FireCastleDialogueData::Scene::ends_conversation);
    });

}  // namespace ddd
