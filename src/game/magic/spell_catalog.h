// Uebersetzt aus scripts/magic/spell_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SpellData;

// Einzige Quelle der Zaubertabelle (Waffen-/Ruestungs-Pendant siehe
// EquipmentCatalog), siehe docs/combat_magic_analysis.md. Laedt
// data/spells/combat_spells.json bei jedem Aufruf frisch (kein
// static-Caching, siehe world_tile_types.gd fuer den dokumentierten
// Grund). Keine Werte hart im Code kodiert, veraendert keine
// CharacterData, keine UI, keine Wirkung.
class SpellCatalog : public RefCounted {
    DDD_CLASS(SpellCatalog, RefCounted)
public:
    inline static const String SPELLS_PATH = "res://data/spells/combat_spells.json"_s;
    // Analyse Abschnitt 12: reservierter ID-Bereich fuer den einzigen
    // Gegnerzauber. Ihn wirken die vier Gegner mit special_ability_id in
    // {6,7,8,13} (Z. 163), identisch behandelt: DAEMON (Index 6),
    // BALROG (Index 8), EINHORN (Index 12), ZAUBERER (Index 36).
    // Etikett korrigiert 2026-08-15 (Nr. 64): hier stand
    // "DAEMON/FEUERECHSE/BALROG/ZAUBERER" -- das las die ability-IDs 6/7/8 als
    // Tabellenindizes. Die FEUERECHSE (Index 7) hat ability 4.
    static constexpr Int ENEMY_STUN_SPELL_ID = 100;
    // Analyse Abschnitt 9: special_ability_id-Werte, die den Gegner-
    // Betaeubungszauber ausloesen.
    static const TypedArray<Int>& ENEMY_SPELL_SPECIAL_ABILITY_IDS();

    static Dictionary _load_json(String path);
    static TypedArray<Ref<SpellData>> get_all_spells(String path = SPELLS_PATH);
    static Ref<SpellData> get_spell(Int id, String path = SPELLS_PATH);
    static TypedArray<Ref<SpellData>> get_player_combat_spells(Ref<CharacterData> character);
    static Ref<SpellData> get_enemy_spell(Int special_ability_id);
    static bool is_combat_spell(Int id);
    static TypedArray<String> validate_spell_data(String path = SPELLS_PATH);
};

}  // namespace ddd
