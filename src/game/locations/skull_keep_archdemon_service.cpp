#include "game/locations/skull_keep_archdemon_service.h"

#include "game/dialogue/location_dialogue_step.h"

namespace ddd {

const TypedArray<String>& SkullKeepArchdemonService::HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER ERZDÄMON"_s, "RUFT WÜTEND:"_s});
    return value;
}

const TypedArray<String>& SkullKeepArchdemonService::SHOUTS() {
    static const TypedArray<String> value =
        array_of<String>({"STIRB, NARR"_s, "SEI DES TODES"_s, "VERSCHWINDE"_s, "ICH TÖTE DICH"_s, "BRENNE, WURM"_s});
    return value;
}

// Z. 101. `position` ist die Karten-, nicht die Bildschirmposition.
bool SkullKeepArchdemonService::should_trigger(Int tile, Vector2i position) {
    return tile == TRIGGER_TILE && position.y < TRIGGER_MAX_Y;
}

// Z. 290-295. Gibt den Ruf ohne Anfuehrungszeichen und ohne Ausrufezeichen
// zurueck -- Z. 301 setzt beides erst beim Drucken (`PRINT"%"U$"!%"`).
String SkullKeepArchdemonService::pick_shout(Ref<RandomNumberGenerator> rng) {
    return SHOUTS()[rng->randi_range(0, SHOUTS().size() - 1)];
}

// Z. 318: `HP=HP-21+FNR(7)-RS+(RS=6)`, umgestellt auf den Schadenswert.
//
// ACHTUNG, Original-Eigenheit: das Vorzeichen von `RS` ist hier umgekehrt
// zum Rest des Spiels -- der Waechterkampf derselben Datei senkt in Z. 1226
// mit demselben Ausdruck (`Z=Z-RS+(RS=6)`) den Schaden, hier erhoeht er ihn,
// weil er auf `HP` statt auf den Schaden angewandt wird. Ohne Ruestung
// 14-20, mit MAG. RUESTUNG 21-27. Das wird bewusst nicht "repariert"
// (Projektregel: die PRG-Quelle gewinnt), siehe Analyse Abschnitt 11.4.
Int SkullKeepArchdemonService::compute_damage(Int armor_index, Ref<RandomNumberGenerator> rng) {
    Int roll = rng->randi_range(1, DAMAGE_ROLL_SPREAD);
    Int damage = BASE_DAMAGE - roll + armor_index;
    if (armor_index == MAGIC_ARMOR_INDEX) {
        // `(RS=6)` ist in CBM-BASIC -1, der Term steht auf der HP-Seite.
        damage += 1;
    }
    return damage;
}

// Z. 300-301: die drei sichtbaren Zeilen des Ereignisses. Nach dem Schaden
// gibt das Original keinen weiteren Text aus (Z. 320 aktualisiert nur die
// Statuszeile ueber `GOSUB10000`).
TypedArray<String> SkullKeepArchdemonService::build_lines(String shout) {
    TypedArray<String> lines;
    lines.append_array(HEADER_LINES());
    // Z. 301: `PRINT"%"U$"!%"`. Das '%' ist das Anfuehrungszeichen des
    // Ortszeichensatzes (in ddd.chrq.prg ist 0x25 byte-identisch mit 0x22,
    // siehe LocationDialogueStep.QUOTE_GLYPH).
    lines.append("%s%s!%s"_s % array({LocationDialogueStep::QUOTE_GLYPH, shout, LocationDialogueStep::QUOTE_GLYPH}));
    return lines;
}

static const ClassBinder<SkullKeepArchdemonService> binder_SkullKeepArchdemonService(
    "SkullKeepArchdemonService", "res://scripts/locations/skull_keep_archdemon_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
