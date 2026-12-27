// Uebersetzt aus scripts/magic/ingredient_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngredientCatalog : public RefCounted {
    DDD_CLASS(IngredientCatalog, RefCounted)
public:
    static constexpr Int SCHWEFEL = 0;
    static constexpr Int KNOBLAUCH = 1;
    static constexpr Int GINSENG = 2;
    static constexpr Int BLUTFLECHTE = 3;
    static constexpr Int ZIRBELKRAUT = 4;
    static constexpr Int TOTENBLUME = 5;
    static constexpr Int GIFT_DER_NACHT = 6;
    static constexpr Int ALRAUNE = 7;
    static constexpr Int INGREDIENT_COUNT = 8;
    static const TypedArray<String>& NAMES();
    // Zutaten-Bitmaskentabelle des Originals, ausgelesen aus ddd.code.prg
    // (Ladeadresse $C540, also PEEK(50495+J) fuer J=1..16 -- die Leseformel
    // steht in twna Z. 297 und twnm/twnp Z. 4044):
    //
    //   Referenzauflage: 09 0C 14 0E B0 19 32 A2 05 49 11 13 34 38 A1 C1
    //   G64:             11 0C 0D 0E A8 19 2A A2 05 51 09 0B 2C 38 A1 C1
    //
    // Bit I gesetzt heisst "Zutat mit Index I wird verbraucht"
    // (twnm Z. 4044-4047: `IF(2^IANDZ)` ueber PEEK(49336+I)).
    //
    // **SEIT 2026-08-23 gilt die G64** (Projektregel in AGENTS.md). Sie
    // vertauscht BLUTFLECHTE (Bit 3) und ZIRBELKRAUT (Bit 4) -- in zehn der
    // sechzehn Masken sichtbar, in den uebrigen sechs wirkungslos, weil dort
    // entweder beide Zutaten stehen oder keine. Die Texte der Magierorden
    // ziehen mit (twnk/twnl Z. 2113/2313: "BLUTFLECHTE erforderlich").
    //
    // **Eine Maske aendert dabei mehr als die zwei Bits:** SCHUTZSCHILD steht
    // in der Referenzauflage auf $14 (Ginseng + Zirbelkraut) und in der G64 auf
    // $0D -- Schwefel, Ginseng, Blutflechte, also eine Zutat MEHR. Ein reiner
    // Bittausch ergaebe $0C. Die Vergleichstabelle in
    // docs/original_edition_comparison.md 8.4 nennt nur "BLUTFLECHTE <->
    // ZIRBELKRAUT getauscht"; nachgerechnet ist es das nicht ganz.
    //
    // Gegenprobe der Adressarithmetik: die drei BANNBRECHER-Sonderdialoge
    // pruefen in twnk/twnl/twnq Z. 3010 fest PEEK(49340)/PEEK(49341)/
    // PEEK(49343) = Indizes 4/5/7. Zur Referenzmaske $B0 (Bits 4,5,7) passt das
    // genau -- zur G64-Maske $A8 (Bits 3,5,7) nicht mehr: die G64 hat die drei
    // Pruefzeilen beim Tausch uebersehen. Nach Auftraggeberentscheidung vom
    // 2026-08-23 zieht der Port sie mit (Index 3 statt 4); sonst verlangte der
    // Zauber eine Zutat, die er gar nicht verbraucht. Belege:
    // docs/non_combat_spell_world_effects_analysis.md Abschnitt 5.
    static const Dictionary& SPELL_INGREDIENTS();

    static String get_ingredient_name(Int ingredient_id);
    static TypedArray<Int> get_spell_ingredient_ids(Int spell_id);
};

}  // namespace ddd
