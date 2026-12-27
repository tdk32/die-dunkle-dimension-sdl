#include "game/magic/ingredient_catalog.h"

namespace ddd {

const TypedArray<String>& IngredientCatalog::NAMES() {
    static const TypedArray<String> value = array_of<String>(
        {"SCHWEFEL"_s, "KNOBLAUCH"_s, "GINSENG"_s, "BLUTFLECHTE"_s, "ZIRBELKRAUT"_s, "TOTENBLUME"_s, "G. D. NACHT"_s, "ALRAUNE"_s});
    return value;
}

const Dictionary& IngredientCatalog::SPELL_INGREDIENTS() {
    static const Dictionary value = dict(
        {{1, array_of<Int>({
                 SCHWEFEL, ZIRBELKRAUT  // MAG. LICHT     $11
             })},
         {2, array_of<Int>({
                 GINSENG, BLUTFLECHTE  // GIFT NEUTRAL.  $0C
             })},
         {3, array_of<Int>({
                 SCHWEFEL, GINSENG, BLUTFLECHTE  // SCHUTZSCHILD   $0D
             })},
         {4, array_of<Int>({
                 KNOBLAUCH, GINSENG, BLUTFLECHTE  // WUNDERHEILUNG  $0E
             })},
         {5, array_of<Int>({
                 BLUTFLECHTE, TOTENBLUME, ALRAUNE  // BANNBRECHER    $A8
             })},
         {6, array_of<Int>({
                 SCHWEFEL, BLUTFLECHTE, ZIRBELKRAUT  // LICHTSCHILD    $19
             })},
         {7, array_of<Int>({
                 KNOBLAUCH, BLUTFLECHTE, TOTENBLUME  // GEWANDTHEIT    $2A
             })},
         {8, array_of<Int>({
                 KNOBLAUCH, TOTENBLUME, ALRAUNE  // TOTENBANN      $A2
             })},
         {9, array_of<Int>({
                 SCHWEFEL, GINSENG  // DONNERKEIL     $05
             })},
         {10, array_of<Int>({
                  SCHWEFEL, ZIRBELKRAUT, GIFT_DER_NACHT  // GIFT U. GALLE  $51
              })},
         {11, array_of<Int>({
                  SCHWEFEL, BLUTFLECHTE  // FEUERBALL      $09
              })},
         {12, array_of<Int>({
                  SCHWEFEL, KNOBLAUCH, BLUTFLECHTE  // FLAMMENSPUR    $0B
              })},
         {13, array_of<Int>({
                  GINSENG, BLUTFLECHTE, TOTENBLUME  // FURCHTFLUCH    $2C
              })},
         {14, array_of<Int>({
                  BLUTFLECHTE, ZIRBELKRAUT, TOTENBLUME  // ZEIT GEFRIER.  $38
              })},
         {15, array_of<Int>({
                  SCHWEFEL, TOTENBLUME, ALRAUNE  // TODESBLITZ     $A1
              })},
         {16, array_of<Int>({
                  SCHWEFEL, GIFT_DER_NACHT, ALRAUNE  // MAG. BOMBE     $C1
              })}});
    return value;
}

String IngredientCatalog::get_ingredient_name(Int ingredient_id) {
    if (ingredient_id < 0 || ingredient_id >= NAMES().size()) {
        return ""_s;
    }
    return NAMES()[ingredient_id];
}

TypedArray<Int> IngredientCatalog::get_spell_ingredient_ids(Int spell_id) {
    TypedArray<Int> result;
    for (Variant ingredient_id : each<Variant>(SPELL_INGREDIENTS().get(spell_id, Array()))) {
        result.append(to_int(ingredient_id));
    }
    return result;
}

static const ClassBinder<IngredientCatalog> binder_IngredientCatalog(
    "IngredientCatalog", "res://scripts/magic/ingredient_catalog.gd", [](ClassInfo& c) {
        c.constant("SCHWEFEL", [] { return Variant(IngredientCatalog::SCHWEFEL); });
        c.constant("KNOBLAUCH", [] { return Variant(IngredientCatalog::KNOBLAUCH); });
        c.constant("GINSENG", [] { return Variant(IngredientCatalog::GINSENG); });
        c.constant("BLUTFLECHTE", [] { return Variant(IngredientCatalog::BLUTFLECHTE); });
        c.constant("ZIRBELKRAUT", [] { return Variant(IngredientCatalog::ZIRBELKRAUT); });
        c.constant("TOTENBLUME", [] { return Variant(IngredientCatalog::TOTENBLUME); });
        c.constant("ALRAUNE", [] { return Variant(IngredientCatalog::ALRAUNE); });
    });

}  // namespace ddd
