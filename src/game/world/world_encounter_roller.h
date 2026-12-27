// Uebersetzt aus scripts/world/world_encounter_roller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class WorldEncounterData;
class WorldEnemyData;

// Reine Logikklasse (kein Node, kein UI, kein Szenenwechsel) zur Ermittlung,
// ob nach einem Bewegungszug eine Zufallsbegegnung ausgeloest wird. Siehe
// docs/turn_and_encounter_system_analysis.md Abschnitt 2 fuer die
// Quellenbelege je Regel.
//
// Injectable RNG fuer deterministische Tests: wird kein RandomNumberGenerator
// uebergeben, wird intern einer erzeugt (nicht-deterministisch fuer echtes
// Spiel). Tests uebergeben einen mit fixem seed vorbelegten RNG.
class WorldEncounterRoller : public RefCounted {
    DDD_CLASS(WorldEncounterRoller, RefCounted)
public:
    Ref<RandomNumberGenerator> rng;
    // Diagnostischer Hinweis zum letzten roll()-Aufruf (z. B. bei unbekannter
    // Terrain-ID oder leerer Kandidatenliste). Leer, wenn alles regulaer verlief.
    // Dient dem sicheren Melden ungueltiger Tabellenzustaende, ohne eine
    // Exception auszuloesen.
    String last_warning;

    void _init(Ref<RandomNumberGenerator> p_rng = nullptr);
    virtual Ref<WorldEncounterData> roll(Vector2i world_position, Int terrain_id, Ref<CharacterData> character, Int travel_mode);
    TypedArray<Ref<WorldEnemyData>> _special_candidates_for(Int terrain_id, Int player_level, Int travel_mode);
    Ref<WorldEncounterData> _build_special_encounter(
        Ref<WorldEnemyData> enemy, Vector2i world_position, Int terrain_id, Int player_level, Int travel_mode);
    Int _roll_group_size(Int player_level, Int minimum_size, Int maximum_size);
    Ref<WorldEncounterData> build_water_encounter(Vector2i world_position, Int terrain_id, Ref<CharacterData> character, Int travel_mode);
};

}  // namespace ddd
