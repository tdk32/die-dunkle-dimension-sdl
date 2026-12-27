#include "game/fire_castle/lava_hazard_service.h"

#include "game/fire_castle/lava_hazard_result.h"

namespace ddd {

const TypedArray<String>& LavaHazardService::BURN_LINES() {
    static const TypedArray<String> value = array_of<String>({"HEISSE LAVA"_s, "VERBRENNT DICH!"_s});
    return value;
}

const TypedArray<String>& LavaHazardService::DEATH_LINES() {
    static const TypedArray<String> value = array_of<String>({"║ DU BIST TOT! ║"_s});
    return value;
}

const TypedArray<String>& LavaHazardService::TWIST_LINES() {
    static const TypedArray<String> value = array_of<String>({"ODER DOCH NICHT?"_s, "DU FÜHLST EINE"_s, "STARKE MAGIE..."_s});
    return value;
}

const TypedArray<String>& LavaHazardService::RESCUE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DIE MAGIE DES"_s, "FEUERDÄMONS"_s, "RETTET DICH."_s});
    return value;
}

Ref<LavaHazardResult> LavaHazardService::evaluate(
    Int tile_value, bool has_fire_ring, Int vitality_before, Vector2i position, Vector2i last_direction) {
    Ref<LavaHazardResult> result = make<LavaHazardResult>();
    result->vitality_before = vitality_before;
    result->vitality_after = vitality_before;
    result->position_before = position;
    result->position_after = position;
    // Z. 102: `IFQ=10ANDPEEK(49348)=.` -- mit Feuerring passiert gar nichts.
    if (tile_value != LAVA_TILE_VALUE || has_fire_ring) {
        return result;
    }
    result->triggered = true;
    result->damage = DAMAGE_PER_CYCLE;
    // Nr. 330: Z. 100 endet auf `SYS5681`, und Z. 6200 setzt vor
    // "HEISSE LAVA" ein zweites -- eine Leerzeile unter `▶NORDEN`. Z. 6210
    // beginnt wieder mit `SYS5681`, Z. 100 der naechsten Runde (oder Z. 6300
    // vor dem Todesrahmen) mit dem naechsten -- die Leerzeile dahinter.
    _append_blank(result);
    _append_lines(result, BURN_LINES(), LINE_ROLE_BURN);
    _append_blank(result);
    // Z. 6210: `HP=HP-30:IFHP<1THENHP=.`
    Int vitality = maxi(vitality_before - DAMAGE_PER_CYCLE, 0);
    if (vitality == 0) {
        result->rescued = true;
        vitality = RESCUE_VITALITY;
        _append_death_frame(result);
        // Z. 6306 `SYS5681:SYS5681` vor "ODER DOCH NICHT?", Z. 6310 dahinter,
        // Z. 6320 vor "DIE MAGIE DES". "RETTET DICH." folgt KEINE: Z. 6324
        // laeuft ueber Z. 6240/6100 nach Z. 100, und deren eines `SYS5681`
        // setzt nur den Cursor auf die naechste Zeile.
        _append_blank(result);
        _append_lines(result, TWIST_LINES().slice(0, 1), LINE_ROLE_TWIST);
        _append_blank(result);
        _append_lines(result, TWIST_LINES().slice(1), LINE_ROLE_TWIST);
        _append_blank(result);
        _append_lines(result, RESCUE_LINES(), LINE_ROLE_RESCUE);
    }
    result->vitality_after = vitality;
    // Z. 6230-6236: die zuletzt gedrueckte Richtung wird umgekehrt.
    if (last_direction != Vector2i::ZERO) {
        result->push_back_direction = -last_direction;
        result->position_after = position + result->push_back_direction;
    }
    return result;
}

void LavaHazardService::_append_blank(Ref<LavaHazardResult> result) {
    result->lines.append(dict({{"text"_s, ""_s}, {"role"_s, LINE_ROLE_BLANK}}));
}

// Nr. 341: Z. 6300-6302. Die Textzeile traegt ihr gelbes Mittelstueck als
// `inset_start`/`inset_end` mit.
void LavaHazardService::_append_death_frame(Ref<LavaHazardResult> result) {
    _append_lines(result, array({DEATH_FRAME_TOP}), LINE_ROLE_DEATH_FRAME);
    for (String line : DEATH_LINES()) {
        result->lines.append(dict(
            {{"text"_s, line},
             {"role"_s, LINE_ROLE_DEATH},
             {"inset_start"_s, DEATH_TEXT_INSET_START},
             {"inset_end"_s, DEATH_TEXT_INSET_END}}));
    }
    _append_lines(result, array({DEATH_FRAME_BOTTOM}), LINE_ROLE_DEATH_FRAME);
}

void LavaHazardService::_append_lines(Ref<LavaHazardResult> result, Array lines, String role) {
    for (Variant line : lines) {
        result->lines.append(dict({{"text"_s, to_string(line)}, {"role"_s, role}}));
    }
}

static const ClassBinder<LavaHazardService> binder_LavaHazardService(
    "LavaHazardService", "res://scripts/fire_castle/lava_hazard_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
