#include "game/world/travel_state.h"

#include "game/map/world_tile_types.h"

namespace ddd {

const Dictionary& TravelState::VEHICLE_NAMES() {
    static const Dictionary value = dict({{Mode::HORSE, "PFERD"_s}, {Mode::MOUNT, "EINHORN"_s}, {Mode::FLYING_MOUNT, "FEUERECHSE"_s}});
    return value;
}

bool TravelState::is_on_foot() {
    return mode == Mode::ON_FOOT;
}

bool TravelState::is_aboard_ship() {
    return mode == Mode::SHIP;
}

// Ob der Spieler das Fahrzeug ueberhaupt besitzt -- entweder liegt es
// irgendwo, oder er sitzt gerade darauf.
bool TravelState::owns_vehicle(Int slot) {
    return vehicle_positions.has(slot) || mode == slot;
}

// `ddd.twne.prg` Z. 1180: das gekaufte Schiff wird an seinen Ankerplatz
// gelegt, der Spieler steht weiter in der Stadt.
void TravelState::acquire_vehicle(Int slot, Vector2i position) {
    if (slot < FIRST_VEHICLE_SLOT || slot > LAST_VEHICLE_SLOT) {
        return;
    }
    vehicle_positions.set(slot, position);
}

// Z. 390: `FORJ=5TO2STEP-1` -- die Slots werden von oben nach unten
// geprueft, bei zwei Fahrzeugen auf demselben Feld gewinnt der hoehere.
// Liefert den Slot oder 0.
Int TravelState::vehicle_slot_at(Vector2i position) {
    for (Int slot = LAST_VEHICLE_SLOT, slot_end = FIRST_VEHICLE_SLOT - 1; slot > slot_end; --slot) {
        if (vehicle_positions.get(slot, STOWED) == position) {
            return slot;
        }
    }
    return 0;
}

// Die Felder aller abgestellten Fahrzeuge.
TypedArray<Vector2i> TravelState::parked_cells() {
    TypedArray<Vector2i> cells;
    for (Vector2i position : each<Vector2i>(vehicle_positions.values())) {
        if (position != STOWED) {
            cells.append(position);
        }
    }
    return cells;
}

// Z. 419-423: aufsteigen. Der Slot wird auf 255/255 gelegt.
bool TravelState::board(Int slot) {
    if (slot < FIRST_VEHICLE_SLOT || slot > LAST_VEHICLE_SLOT) {
        return false;
    }
    if (!vehicle_positions.has(slot)) {
        return false;
    }
    mode = slot;
    vehicle_positions.set(slot, STOWED);
    // Z. 420 beginnt die BESTEIGE-Zeile mit `POKE49346,.` -- wer aufsteigt,
    // sitzt im Schritt, nie im Galopp.
    gallop_active = false;
    return true;
}

// Z. 417-418: absteigen. Das Fahrzeug bleibt auf der Position liegen, auf
// der der Spieler gerade steht.
bool TravelState::disembark(Vector2i position) {
    if (is_on_foot()) {
        return false;
    }
    vehicle_positions.set(mode, position);
    mode = Mode::ON_FOOT;
    return true;
}

// Der Name fuer die BESTEIGE-Meldung; leer fuer Fuss und Schiff.
String TravelState::vehicle_name(Int slot) {
    return to_string(VEHICLE_NAMES().get(slot, ""_s));
}

// Das Original kennt fuenf Fortbewegungsarten, der Port vier
// (`WorldTileTypes.TravelMode`): Pferd (2) und Reittier (3) fallen dort
// beide auf MOUNTED, weil die Original-Kollisionsroutine sie ohnehin nicht
// unterscheidet (siehe docs/ship_system_analysis.md Abschnitt 2.1).
Int TravelState::to_world_travel_mode(Int travel_mode) {
    switch (travel_mode) {
        case Mode::HORSE:
        case Mode::MOUNT: {
            return WorldTileTypes::TravelMode::MOUNTED;
        }
        case Mode::SHIP: {
            return WorldTileTypes::TravelMode::SHIP;
        }
        case Mode::FLYING_MOUNT: {
            return WorldTileTypes::TravelMode::FLIGHT;
        }
    }
    return WorldTileTypes::TravelMode::FOOT;
}

// Rueckrichtung der Abbildung oben. MOUNTED ist mehrdeutig und wird zu
// HORSE aufgeloest. Das ist NICHT gleichwertig: das Einhorn galoppiert drei
// statt zwei Felder (`twna` Z. 4 `WH=PEEK(49157)`) und liegt in einem eigenen
// Fahrzeugplatz -- siehe die Schreibsperre in GameStateData.travel_mode.
Int TravelState::from_world_travel_mode(Int world_travel_mode) {
    switch (world_travel_mode) {
        case WorldTileTypes::TravelMode::MOUNTED: {
            return Mode::HORSE;
        }
        case WorldTileTypes::TravelMode::SHIP: {
            return Mode::SHIP;
        }
        case WorldTileTypes::TravelMode::FLIGHT: {
            return Mode::FLYING_MOUNT;
        }
    }
    return Mode::ON_FOOT;
}

Dictionary TravelState::to_dictionary() {
    Dictionary stored;
    for (Variant slot : vehicle_positions.keys()) {
        Vector2i value = vehicle_positions[slot].to<Vector2i>();
        stored.set(str(slot), dict({{"x"_s, value.x}, {"y"_s, value.y}}));
    }
    return dict({{"mode"_s, mode}, {"vehicle_positions"_s, stored}, {"gallop_active"_s, gallop_active}});
}

Ref<TravelState> TravelState::from_dictionary(Dictionary data) {
    Ref<TravelState> state = make<TravelState>();
    Int stored_mode = to_int(data.get("mode"_s, Mode::ON_FOOT));
    if (stored_mode >= Mode::ON_FOOT && stored_mode <= Mode::FLYING_MOUNT) {
        state->mode = stored_mode;
    }
    state->gallop_active = truthy(data.get("gallop_active"_s, false));
    Dictionary stored = data.get("vehicle_positions"_s, Dictionary()).to<Dictionary>();
    for (Variant key : stored.keys()) {
        Int slot = to_int(str(key));
        if (slot < FIRST_VEHICLE_SLOT || slot > LAST_VEHICLE_SLOT) {
            continue;
        }
        Dictionary entry = stored[key].to<Dictionary>();
        state->vehicle_positions.set(slot, Vector2i(to_int(entry.get("x"_s, 0)), to_int(entry.get("y"_s, 0))));
    }
    return state;
}

static const ClassBinder<TravelState> binder_TravelState("TravelState", "res://scripts/world/travel_state.gd", [](ClassInfo& c) {
    c.field("mode", &TravelState::mode);
    c.field("gallop_active", &TravelState::gallop_active);
    c.field("vehicle_positions", &TravelState::vehicle_positions);
    c.method("acquire_vehicle", &TravelState::acquire_vehicle);
});

}  // namespace ddd
