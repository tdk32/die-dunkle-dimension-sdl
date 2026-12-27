// Uebersetzt aus scripts/merchant/merchant_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein originalgetreuer Haendler-NPC (siehe docs/merchant_system_analysis.md
// Abschnitt 2/4/10, data/merchants/merchants.json). Reine Datenklasse, von
// MerchantCatalog aus JSON befuellt -- kein Goldabzug, keine
// Inventaraenderung, keine UI.
class MerchantData : public RefCounted {
    DDD_CLASS(MerchantData, RefCounted)
public:
    String id;
    String display_name;
    String npc_role;
    String location_id;
    Vector2i world_position = Vector2i::ZERO;
    String shop_type;
    bool buy_enabled = false;
    bool sell_enabled = false;
    // Original kennt keinen begrenzten Haendlerbestand (siehe Analyse
    // Abschnitt 6) -- "unlimited" ist der einzige belegte Wert, das Feld
    // bleibt trotzdem gefuehrt, falls ein spaeterer Haendler mit belegtem
    // Bestandslimit hinzukommt.
    String stock_mode = "unlimited"_s;
    // Original-Preisformel-Parameter je Stadt (Analyse Abschnitt 5) --
    // unterschiedlicher Charisma-Einfluss je Haendlerort.
    Int charisma_divisor = 1;
    String npc_dialogue_keyword;
    String source_reference;
    String confidence;

    static Ref<MerchantData> from_dict(Dictionary entry);
};

}  // namespace ddd
