#include "game/locations/cerfax_dialogue_loader.h"

#include "game/locations/cerfax_dialogue_data.h"

namespace ddd {

Ref<CerfaxDialogueData> CerfaxDialogueLoader::load_from_file(String path) {
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return nullptr;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Datei konnte nicht geoeffnet werden: %s (Fehler %d)"_s % array({path, FileAccess::get_open_error()});
        return nullptr;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    Int parse_result = json->parse(text);
    if (parse_result != OK) {
        last_error = "JSON-Fehler in %s, Zeile %d: %s"_s % array({path, json->get_error_line(), json->get_error_message()});
        return nullptr;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Unbekanntes Dialogschema in %s: erwartet Objekt, erhalten %s"_s % array({path, type_string(typeof_(root))});
        return nullptr;
    }
    Ref<CerfaxDialogueData> data = make<CerfaxDialogueData>();
    data->greeting_lines = _parse_lines(root.to<Dictionary>().get("greeting_lines"_s, Array()));
    data->default_echo = to_string(root.to<Dictionary>().get("default_echo"_s, ""_s));
    data->default_pages = _parse_pages(root.to<Dictionary>().get("default_pages"_s, Array()));
    data->quick_answer_keyword = to_string(root.to<Dictionary>().get("quick_answer_keyword"_s, ""_s));
    data->quick_answer_chance = to_float(root.to<Dictionary>().get("quick_answer_chance"_s, 0.0));
    data->insult_echo = to_string(root.to<Dictionary>().get("insult_echo"_s, ""_s));
    data->insult_pages = _parse_pages(root.to<Dictionary>().get("insult_pages"_s, Array()));
    data->insult_suffix_match = to_string(root.to<Dictionary>().get("insult_suffix_match"_s, ""_s));
    data->no_answer_message = to_string(root.to<Dictionary>().get("no_answer_message"_s, ""_s));
    data->abort_chance = to_float(root.to<Dictionary>().get("abort_chance"_s, 0.0));
    data->abort_echo = to_string(root.to<Dictionary>().get("abort_echo"_s, ""_s));
    Variant magic = root.to<Dictionary>().get("magic_receptivity"_s, Dictionary());
    if (is<Dictionary>(magic)) {
        data->magic_receptivity_per_level = to_int(magic.to<Dictionary>().get("per_level"_s, 0));
        data->magic_receptivity_offset = to_int(magic.to<Dictionary>().get("offset"_s, 0));
        data->magic_receptivity_pages = _parse_pages(magic.to<Dictionary>().get("pages"_s, Array()));
    }
    Variant cat = root.to<Dictionary>().get("cat"_s, Dictionary());
    if (is<Dictionary>(cat)) {
        data->cat_greeting_lines = _parse_lines(cat.to<Dictionary>().get("greeting_lines"_s, Array()));
        data->cat_speaker_header = to_string(cat.to<Dictionary>().get("speaker_header"_s, ""_s));
        data->cat_sounds = _parse_lines(cat.to<Dictionary>().get("sounds"_s, Array()));
    }
    TypedArray<String> insult_keywords;
    Variant raw_insults = root.to<Dictionary>().get("insult_keywords"_s, Array());
    if (is<Array>(raw_insults)) {
        for (Variant value : each<Variant>(raw_insults)) {
            insult_keywords.append(to_string(value));
        }
    }
    data->insult_keywords = insult_keywords;
    Variant raw_topics = root.to<Dictionary>().get("topics"_s, Dictionary());
    if (is<Dictionary>(raw_topics)) {
        for (Variant keyword : raw_topics.to<Dictionary>().keys()) {
            Variant raw_topic = raw_topics.to<Dictionary>()[keyword];
            if (!is<Dictionary>(raw_topic)) {
                continue;
            }
            Ref<CerfaxDialogueData::Topic> topic = make<CerfaxDialogueData::Topic>();
            topic->keyword = to_string(keyword);
            topic->echo = to_string(raw_topic.to<Dictionary>().get("echo"_s, ""_s));
            topic->pages = _parse_pages(raw_topic.to<Dictionary>().get("pages"_s, Array()));
            topic->has_yes_no = truthy(raw_topic.to<Dictionary>().get("yes_no"_s, false));
            topic->yes_pages = _parse_pages(raw_topic.to<Dictionary>().get("yes_pages"_s, Array()));
            topic->no_pages = _parse_pages(raw_topic.to<Dictionary>().get("no_pages"_s, Array()));
            topic->triggers_heal = truthy(raw_topic.to<Dictionary>().get("triggers_heal"_s, false));
            topic->no_triggers_heal = truthy(raw_topic.to<Dictionary>().get("no_triggers_heal"_s, false));
            topic->ends_conversation = truthy(raw_topic.to<Dictionary>().get("ends_conversation"_s, false));
            data->add_topic(topic);
        }
    }
    return data;
}

// Eine Liste von Seiten (Liste von Zeilenlisten), siehe
// CerfaxDialogueData-Klassendoku. Nicht-Listen werden still uebersprungen --
// das JSON ist projektinterne, generierte Referenzdatenhaltung, keine
// Nutzereingabe.
TypedArray<PackedStringArray> CerfaxDialogueLoader::_parse_pages(Variant raw) {
    TypedArray<PackedStringArray> pages;
    if (!is<Array>(raw)) {
        return pages;
    }
    for (Variant raw_page : each<Variant>(raw)) {
        if (is<Array>(raw_page)) {
            pages.append(_parse_lines(raw_page));
        }
    }
    return pages;
}

PackedStringArray CerfaxDialogueLoader::_parse_lines(Variant raw) {
    PackedStringArray lines;
    if (!is<Array>(raw)) {
        return lines;
    }
    for (Variant value : each<Variant>(raw)) {
        lines.append(to_string(value));
    }
    return lines;
}

static const ClassBinder<CerfaxDialogueLoader> binder_CerfaxDialogueLoader(
    "CerfaxDialogueLoader", "res://scripts/locations/cerfax_dialogue_loader.gd",
    [](ClassInfo& c) { c.method("load_from_file", &CerfaxDialogueLoader::load_from_file); });

}  // namespace ddd
