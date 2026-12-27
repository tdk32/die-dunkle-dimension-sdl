#include "game/map/world_search_service.h"

#include "game/character/character_data.h"
#include "game/loot/gold_result.h"
#include "game/loot/gold_service.h"
#include "game/magic/ingredient_catalog.h"
#include "game/map/world_search_result.h"
#include "game/quests/game_flag_state.h"

namespace ddd {

const Dictionary& WorldSearchService::FIND_TREASURE_UYRP() {
    static const Dictionary value = dict(
        {// Z. 426 `IFX=48ANDY=138` -- Raster 45.

         {"position"_s, Vector2i(45, 138)},
         {"flag_id"_s, "original_49353_treasure_uyrp_found"_s},
         {"type"_s, "gold"_s},
         {"gold_amount"_s, 1000},  // Die Leerzeile: Z. 431 springt nach Z. 257 `SYS5681` (Nr. 450).

         {"messages"_s, array_of<String>({"DEN SCHATZ VON"_s, "UYRP. ES SIND"_s, "1000 GOLDSTÜCKE!"_s, ""_s})}});
    return value;
}

const Dictionary& WorldSearchService::FIND_SICARIA_DRACONEM() {
    static const Dictionary value = dict(
        {// Z. 427 `IFX=48ANDY=106` -- Raster 45.

         {"position"_s, Vector2i(45, 106)},
         {"flag_id"_s, "original_49265_sicaria_draconem_found"_s},
         {"type"_s, "flavor"_s},
         {"messages"_s, array_of<String>({"DIE MAGISCHE"_s, "ZAUBERSCHWINGE"_s, "SICARIA DRACONEM"_s})}});
    return value;
}

const Dictionary& WorldSearchService::FIND_MAGISCHE_AXT() {
    static const Dictionary value = dict(
        {// Z. 428 `IFX=17ANDY=63` -- Raster 14.

         {"position"_s, Vector2i(14, 63)},
         {"flag_id"_s, "original_49263_magische_axt_found"_s},
         {"type"_s, "flavor"_s},
         {"messages"_s, array_of<String>({"DIE BERÜHMTE"_s, "MAGISCHE AXT."_s})}});
    return value;
}

const Dictionary& WorldSearchService::FIND_ALRAUNE() {
    static const Dictionary value = dict(
        {// Z. 429 `IFX=76ANDY=121` -- Raster 73.

         {"position"_s, Vector2i(73, 121)},
         {"flag_id"_s, ""_s},
         {"type"_s, "ingredient"_s},
         {"ingredient_id"_s, IngredientCatalog::ALRAUNE}});
    return value;
}

const TypedArray<Dictionary>& WorldSearchService::FINDS() {
    static const TypedArray<Dictionary> value =
        array_of<Dictionary>({FIND_TREASURE_UYRP(), FIND_SICARIA_DRACONEM(), FIND_MAGISCHE_AXT(), FIND_ALRAUNE()});
    return value;
}

// Fuehrt SUCHEN an `position` aus. `rng` wird nur fuer den Alraune-Fund
// gebraucht (Original FNR(12)); darf fuer die anderen drei Faelle null
// sein. Mutiert `character` (Gold/Zutaten) und `flag_state` (Fund-Flags)
// direkt -- reine Zustandslogik, keine Anzeige.
Ref<WorldSearchResult> WorldSearchService::search(
    Ref<CharacterData> character, Ref<GameFlagState> flag_state, Vector2i position, Ref<RandomNumberGenerator> rng) {
    Ref<WorldSearchResult> result = make<WorldSearchResult>();
    if (character == nullptr) {
        result->messages = array_of<String>({"NICHTS."_s});
        return result;
    }
    for (Dictionary find : FINDS()) {
        if (find["position"_s].to<Vector2i>() != position) {
            continue;
        }
        String flag_id = to_string(find["flag_id"_s]);
        if (!flag_id.is_empty() && flag_state != nullptr && flag_state->has_flag(flag_id)) {
            continue;
        }
        result->found_something = true;
        const String subject = to_string(find["type"_s]);
        if (subject == "gold"_s) {
            Ref<GoldResult> gold_result = GoldService::add_gold(character, to_int(find["gold_amount"_s]));
            result->gold_added = gold_result->gold_added;
            result->messages = _to_string_array(find["messages"_s].to<Array>());
        } else if (subject == "flavor"_s) {
            result->messages = _to_string_array(find["messages"_s].to<Array>());
        } else if (subject == "ingredient"_s) {
            Int ingredient_id = to_int(find["ingredient_id"_s]);
            Int amount = ALRAUNE_MIN_AMOUNT;
            if (rng != nullptr) {
                amount = rng->randi_range(ALRAUNE_MIN_AMOUNT, ALRAUNE_MAX_AMOUNT);
            }
            character->add_ingredient(ingredient_id, amount);
            // Z. 437 `PRINT"DU HAST JETZT"J;` -- das Semikolon haelt die
            // Zahl in DERSELBEN Zeile, erst das folgende `SYS5681`
            // beginnt "STÜCK." neu. Bis zum 2026-08-22 stand die Zahl
            // im Port am Anfang der zweiten Zeile (Abweichung Nr. 166);
            // das Leerzeichen davor ist der Vorzeichenplatz, den BASIC
            // jeder positiven Zahl voranstellt.
            result->messages = array_of<String>(
                {"DIE SELTENE"_s, "ALRAUNE-WURZEL."_s, "DU HAST JETZT %d"_s % character->get_ingredient_quantity(ingredient_id),
                 "STÜCK."_s});
        }
        if (!flag_id.is_empty() && flag_state != nullptr) {
            flag_state->set_flag(flag_id, true);
        }
        break;
    }
    if (!result->found_something) {
        result->messages = array_of<String>({"NICHTS."_s});
    }
    return result;
}

// Dictionary-Werte aus den FINDS-Konstanten sind untypisierte `Array`
// (GDScript typisiert Array-Literale innerhalb von Dictionary-Werten nicht
// automatisch) -- WorldSearchResult.messages ist jedoch strikt
// `Array[String]`, eine direkte Zuweisung wuerde zur Laufzeit fehlschlagen.
TypedArray<String> WorldSearchService::_to_string_array(Array source) {
    TypedArray<String> result;
    for (Variant entry : source) {
        result.append(to_string(entry));
    }
    return result;
}

static const ClassBinder<WorldSearchService> binder_WorldSearchService(
    "WorldSearchService", "res://scripts/map/world_search_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
