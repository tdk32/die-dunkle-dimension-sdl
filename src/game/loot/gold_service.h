// Uebersetzt aus scripts/loot/gold_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GoldResult;

// Goldwurf und -gutschrift (siehe docs/combat_loot_analysis.md Abschnitt
// 3/4, Aufgabenstufe 2). Laedt data/loot/gold_tables.json bei jedem
// Aufruf frisch (kein static-Caching, siehe EquipmentCatalog). CharacterData
// bleibt einzige Quelle des Spielergolds (siehe CharacterData.gold) -- diese
// Klasse liest/schreibt es nur ueber add_gold(), keine parallele Kopie.
class GoldService : public RefCounted {
    DDD_CLASS(GoldService, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/loot/gold_tables.json"_s;

    static Dictionary _load_config(String path);
    static Int get_gold_cap(String path = DATA_FILE_PATH);
    static Int roll_gold(Dictionary gold_rule, Int level, Int group_size, Ref<RandomNumberGenerator> rng, String path = DATA_FILE_PATH);
    static Ref<GoldResult> add_gold(Ref<CharacterData> character, Int amount, String path = DATA_FILE_PATH);
    static Ref<GoldResult> remove_gold(Ref<CharacterData> character, Int amount);
    static bool can_afford(Ref<CharacterData> character, Int amount);
};

}  // namespace ddd
