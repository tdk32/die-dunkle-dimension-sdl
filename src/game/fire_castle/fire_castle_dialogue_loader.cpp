#include "game/fire_castle/fire_castle_dialogue_loader.h"

namespace ddd {

Ref<FireCastleDialogueData> FireCastleDialogueLoader::load_from_file(String path) {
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
    if (json->parse(text) != OK) {
        last_error = "JSON-Fehler in %s, Zeile %d: %s"_s % array({path, json->get_error_line(), json->get_error_message()});
        return nullptr;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_error = "Unbekanntes Dialogschema in %s."_s % path;
        return nullptr;
    }
    return _build(root.to<Dictionary>(), path);
}

Ref<FireCastleDialogueData> FireCastleDialogueLoader::_build(Dictionary root, String path) {
    Ref<FireCastleDialogueData> data = make<FireCastleDialogueData>();
    data->speaker_prefix = to_string(root.get("speaker_prefix"_s, ""_s));
    data->speaker_suffix = to_string(root.get("speaker_suffix"_s, ""_s));
    data->speaker_names = root.get("speaker_names"_s, Dictionary()).to<Dictionary>();
    data->self_intro_chance = to_float(root.get("self_intro_chance"_s, 0.0));
    data->self_intro_keyword = to_string(root.get("self_intro_keyword"_s, ""_s));
    data->abort_chance = to_float(root.get("abort_chance"_s, 0.0));
    data->abort_echo = to_string(root.get("abort_echo"_s, ""_s));
    data->farewell_keyword = to_string(root.get("farewell_keyword"_s, ""_s));
    data->farewell_lines = _to_string_array(root.get("farewell_lines"_s, Array()));
    data->default_echo = to_string(root.get("default_echo"_s, ""_s));
    data->default_pages = _to_pages(root.get("default_pages"_s, Array()));
    data->insult_echo = to_string(root.get("insult_echo"_s, ""_s));
    data->insult_keywords = _to_string_array(root.get("insult_keywords"_s, Array()));
    data->insult_suffix_match = to_string(root.get("insult_suffix_match"_s, ""_s));
    data->insult_pages = _to_pages(root.get("insult_pages"_s, Array()));
    Variant raw_topics = root.get("topics"_s, Array());
    if (!is<Array>(raw_topics)) {
        last_error = "topics fehlt oder ist keine Liste in %s."_s % path;
        return nullptr;
    }
    for (Variant entry : each<Variant>(raw_topics)) {
        if (is<Dictionary>(entry)) {
            data->topics.append(_build_topic(entry.to<Dictionary>()));
        }
    }
    // `same_pages_as` teilt den Text eines anderen Themas, ohne ihn in der
    // Datei zu verdoppeln (Original: mehrere IF-Zweige springen auf dieselbe
    // Zeile, z.B. FULG auf FEUE und BERU des Waechters auf Z. 820).
    for (Int index = 0, index_end = data->topics.size(); index < index_end; ++index) {
        Dictionary raw = raw_topics.to<Array>()[index].to<Dictionary>();
        String shared = to_string(raw.get("same_pages_as"_s, ""_s));
        if (shared.is_empty()) {
            continue;
        }
        Ref<FireCastleDialogueData::Topic> source_topic = data->get_topic_by_id(shared);
        if (source_topic == nullptr) {
            last_error = "same_pages_as verweist auf unbekanntes Thema '%s' in %s."_s % array({shared, path});
            return nullptr;
        }
        data->topics[index]->pages = source_topic->pages;
        data->topics[index]->has_yes_no = source_topic->has_yes_no;
        data->topics[index]->yes_pages = source_topic->yes_pages;
        data->topics[index]->no_pages = source_topic->no_pages;
    }
    Variant fulgar = root.get("fulgar"_s, Dictionary());
    if (is<Dictionary>(fulgar)) {
        data->fulgar_name_placeholder = to_string(fulgar.to<Dictionary>().get("name_placeholder"_s, ""_s));
        data->fulgar_greeting_pages = _to_pages(fulgar.to<Dictionary>().get("greeting_pages"_s, Array()));
        data->fulgar_entry = fulgar.to<Dictionary>().get("entry"_s, Dictionary()).to<Dictionary>();
        Dictionary raw_scenes = fulgar.to<Dictionary>().get("scenes"_s, Dictionary()).to<Dictionary>();
        for (Variant scene_id : raw_scenes.keys()) {
            Variant raw_scene = raw_scenes[scene_id];
            if (is<Dictionary>(raw_scene)) {
                data->fulgar_scenes.set(to_string(scene_id), _build_scene(to_string(scene_id), raw_scene.to<Dictionary>()));
            }
        }
    }
    return data;
}

Ref<FireCastleDialogueData::Topic> FireCastleDialogueLoader::_build_topic(Dictionary entry) {
    Ref<FireCastleDialogueData::Topic> topic = make<FireCastleDialogueData::Topic>();
    topic->id = to_string(entry.get("id"_s, ""_s));
    topic->keyword = to_string(entry.get("keyword"_s, ""_s));
    topic->echo = to_string(entry.get("echo"_s, ""_s));
    topic->roles = _to_string_array(entry.get("roles"_s, Array()));
    topic->requires_ = to_string(entry.get("requires"_s, ""_s));
    topic->pages = _to_pages(entry.get("pages"_s, Array()));
    topic->ends_conversation = truthy(entry.get("ends_conversation"_s, false));
    Variant ask = entry.get("ask"_s, Variant());
    if (is<Dictionary>(ask)) {
        topic->has_yes_no = true;
        topic->yes_pages = _to_pages(ask.to<Dictionary>().get("yes_pages"_s, Array()));
        topic->no_pages = _to_pages(ask.to<Dictionary>().get("no_pages"_s, Array()));
    }
    return topic;
}

Ref<FireCastleDialogueData::Scene> FireCastleDialogueLoader::_build_scene(String scene_id, Dictionary entry) {
    Ref<FireCastleDialogueData::Scene> scene = make<FireCastleDialogueData::Scene>();
    scene->id = scene_id;
    scene->header = truthy(entry.get("header"_s, false));
    scene->narrator = to_string(entry.get("role"_s, ""_s)) == "narrator"_s;
    scene->pages = _to_pages(entry.get("pages"_s, Array()));
    scene->page_break_blank_lines = _to_int_map(entry.get("page_break_blank_lines"_s, Dictionary()));
    scene->effects = _to_string_array(entry.get("effects"_s, Array()));
    scene->next_scene = to_string(entry.get("next"_s, ""_s));
    scene->ends_conversation = truthy(entry.get("end"_s, false));
    Variant ask = entry.get("ask"_s, Variant());
    if (is<Dictionary>(ask)) {
        scene->has_yes_no = true;
        scene->yes_scene = to_string(ask.to<Dictionary>().get("yes"_s, ""_s));
        scene->no_scene = to_string(ask.to<Dictionary>().get("no"_s, ""_s));
    }
    return scene;
}

TypedArray<PackedStringArray> FireCastleDialogueLoader::_to_pages(Variant value) {
    TypedArray<PackedStringArray> pages;
    if (!is<Array>(value)) {
        return pages;
    }
    for (Variant page : each<Variant>(value)) {
        pages.append(_to_string_array(page));
    }
    return pages;
}

// `{"0": 1}` -> `{0: 1}`. JSON kennt nur Zeichenkettenschluessel; die
// Seitengrenzen sind Indizes (Abweichung Nr. 270).
Dictionary FireCastleDialogueLoader::_to_int_map(Variant value) {
    Dictionary out;
    if (is<Dictionary>(value)) {
        for (Variant key : value.to<Dictionary>().keys()) {
            out.set(to_int(key), to_int(value.to<Dictionary>()[key]));
        }
    }
    return out;
}

PackedStringArray FireCastleDialogueLoader::_to_string_array(Variant value) {
    PackedStringArray lines;
    if (!is<Array>(value)) {
        return lines;
    }
    for (Variant line : each<Variant>(value)) {
        lines.append(to_string(line));
    }
    return lines;
}

static const ClassBinder<FireCastleDialogueLoader> binder_FireCastleDialogueLoader(
    "FireCastleDialogueLoader", "res://scripts/fire_castle/fire_castle_dialogue_loader.gd", [](ClassInfo& c) {
        c.method(
            "load_from_file", &FireCastleDialogueLoader::load_from_file, [] { return array({FireCastleDialogueLoader::DEFAULT_PATH}); });
    });

}  // namespace ddd
