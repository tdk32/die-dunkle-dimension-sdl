#include "game/dungeon3d/dungeon_turn_result.h"

namespace ddd {

// Uebernimmt die Meldungen eines Dienstes SAMT ihrer Farben.
//
// Die Dienste zaehlen ihre Farbindizes ab 0 ihrer EIGENEN Liste. Wer sie
// ungeprueft uebernaehme, faerbte die falschen Zeilen, sobald in demselben
// Zug schon eine Meldung steht -- hier werden sie deshalb um den bereits
// vorhandenen Bestand verschoben.
//
// Heute faengt jeder betroffene Zug mit leerer Liste an; die Verschiebung
// ist trotzdem kein toter Code, sondern die Stelle, an der die Invariante
// "Index gehoert zu Text" ueberhaupt festgehalten wird.
void DungeonTurnResult::merge_messages(Array lines, Dictionary colors) {
    Int offset = messages.size();
    for (Variant index : colors.keys()) {
        message_color_indices.set(offset + to_int(index), to_int(colors[index]));
    }
    for (Variant line : lines) {
        messages.append(to_string(line));
    }
}

// Schreibhilfe fuer die drei Dienste, die Meldungen erzeugen
// (`DungeonDoorService`, `DungeonItemUseService`,
// `KrolocCryptCombatService`). Haengt `lines` an `messages` an und traegt
// fuer JEDE angehaengte Meldung `color_index` in `colors` ein.
//
// Eine gemeinsame Hilfe statt dreier Kopien: Index und Text muessen
// zusammenbleiben, und genau das geht schief, wenn drei Stellen dieselbe
// Buchfuehrung von Hand machen.
void DungeonTurnResult::append_coloured(TypedArray<String> messages_out, Dictionary colors, Array lines, Int color_index) {
    for (Variant line : lines) {
        if (color_index >= 0) {
            colors.set(messages_out.size(), color_index);
        }
        messages_out.append(to_string(line));
    }
}

Dictionary DungeonTurnResult::make_stage(Int before_message, Int sound_count, Int arch_state, bool trap_steps) {
    return dict(
        {{"before_message"_s, before_message}, {"sound_count"_s, sound_count}, {"arch_state"_s, arch_state}, {"trap_steps"_s, trap_steps}});
}

// Die Klaenge, die kein Abschnitt spielt -- sie folgen hinter dem Text.
TypedArray<String> DungeonTurnResult::unstaged_sound_event_ids() {
    Int staged = 0;
    for (Dictionary stage : stages) {
        staged += to_int(stage["sound_count"_s]);
    }
    return sound_event_ids.slice(staged);
}

bool DungeonTurnResult::has_staged_trap() {
    return stages.any(lambda(this, [=, this](Dictionary stage) mutable -> bool { return truthy(stage["trap_steps"_s]); }));
}

static const ClassBinder<DungeonTurnResult> binder_DungeonTurnResult(
    "DungeonTurnResult", "res://scripts/dungeon3d/dungeon_turn_result.gd", [](ClassInfo& c) {
        c.field("messages", &DungeonTurnResult::messages);
        c.constant("COLOR_YELLOW", [] { return Variant(DungeonTurnResult::COLOR_YELLOW); });
        c.constant("COLOR_LIGHT_RED", [] { return Variant(DungeonTurnResult::COLOR_LIGHT_RED); });
        c.constant("COLOR_LIGHT_BLUE", [] { return Variant(DungeonTurnResult::COLOR_LIGHT_BLUE); });
        c.field("moved", &DungeonTurnResult::moved);
        c.field("turned", &DungeonTurnResult::turned);
        c.field("blocked", &DungeonTurnResult::blocked);
        c.field("exited_to_overworld", &DungeonTurnResult::exited_to_overworld);
        c.field("is_dead", &DungeonTurnResult::is_dead);
        c.field("sound_event_ids", &DungeonTurnResult::sound_event_ids);
        c.field("sound_steps", &DungeonTurnResult::sound_steps);
        c.field("item_granted", &DungeonTurnResult::item_granted);
        c.field("crystal_shard_sequence", &DungeonTurnResult::crystal_shard_sequence);
        c.field("stages", &DungeonTurnResult::stages);
        c.method("has_staged_trap", &DungeonTurnResult::has_staged_trap);
    });

}  // namespace ddd
