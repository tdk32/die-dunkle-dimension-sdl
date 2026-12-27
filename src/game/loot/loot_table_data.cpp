#include "game/loot/loot_table_data.h"

#include "game/loot/loot_entry_data.h"

namespace ddd {

LootTableData::LootTableData() {
    gold_rule = dict({{"type"_s, "none"_s}, {"eligible"_s, false}});
}

Ref<LootTableData> LootTableData::from_dict(Dictionary data) {
    Ref<LootTableData> table = make<LootTableData>();
    table->id = to_string(data.get("id"_s, ""_s));
    table->enemy_id = to_int(data.get("enemy_id"_s, -1));
    table->category = to_int(data.get("category"_s, 1));
    table->encounter_type = to_string(data.get("encounter_type"_s, "random"_s));
    table->gold_rule = data.get("gold_rule"_s, dict({{"type"_s, "none"_s}, {"eligible"_s, false}})).to<Dictionary>();
    table->item_rolls = TypedArray<Ref<LootEntryData>>();
    for (Variant entry : each<Variant>(data.get("item_rolls"_s, Array()))) {
        table->item_rolls.append(LootEntryData::from_dict(entry.to<Dictionary>()));
    }
    table->maximum_drops = to_int(data.get("maximum_drops"_s, 0));
    table->allow_duplicates = truthy(data.get("allow_duplicates"_s, false));
    table->applies_on_victory_only = truthy(data.get("applies_on_victory_only"_s, true));
    table->source_reference = to_string(data.get("source_reference"_s, ""_s));
    table->confidence = to_string(data.get("confidence"_s, "unresolved"_s));
    return table;
}

// `Array.filter()` liefert in GDScript ein untypisiertes Array zurueck (auch
// bei typisierter Quelle) -- deshalb hier manuell in ein typisiertes Array
// umkopiert, statt das Filterergebnis direkt zurueckzugeben (sonst
// Laufzeitfehler bei der Rueckgabe an den typisierten Deklarationstyp).
TypedArray<Ref<LootEntryData>> LootTableData::guaranteed_items() {
    TypedArray<Ref<LootEntryData>> result;
    for (Ref<LootEntryData> entry : item_rolls) {
        if (entry->guaranteed) {
            result.append(entry);
        }
    }
    return result;
}

TypedArray<Ref<LootEntryData>> LootTableData::weighted_items() {
    TypedArray<Ref<LootEntryData>> result;
    for (Ref<LootEntryData> entry : item_rolls) {
        if (!entry->guaranteed) {
            result.append(entry);
        }
    }
    return result;
}

bool LootTableData::is_gold_eligible() {
    return truthy(gold_rule.get("eligible"_s, false));
}

static const ClassBinder<LootTableData> binder_LootTableData("LootTableData", "res://scripts/loot/loot_table_data.gd", [](ClassInfo& c) {
    c.field("id", &LootTableData::id);
    c.field("enemy_id", &LootTableData::enemy_id);
    c.field("category", &LootTableData::category);
    c.field("encounter_type", &LootTableData::encounter_type);
    c.field("gold_rule", &LootTableData::gold_rule);
    c.field("item_rolls", &LootTableData::item_rolls);
    c.field("maximum_drops", &LootTableData::maximum_drops);
    c.field("allow_duplicates", &LootTableData::allow_duplicates);
    c.field("applies_on_victory_only", &LootTableData::applies_on_victory_only);
    c.field("source_reference", &LootTableData::source_reference);
    c.field("confidence", &LootTableData::confidence);
});

}  // namespace ddd
