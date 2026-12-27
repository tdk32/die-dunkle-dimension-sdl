#include "game/death/death_state.h"

#include "game/death/death_cause_data.h"

namespace ddd {

DeathState::DeathState() {
    cause = DeathCauseData::Cause::NONE;
}

bool DeathState::is_alive() {
    return status == Status::ALIVE;
}

bool DeathState::is_dead() {
    return status == Status::DEAD;
}

String DeathState::status_name() {
    return status == Status::DEAD ? "DEAD"_s : "ALIVE"_s;
}

static const ClassBinder<DeathState> binder_DeathState("DeathState", "res://scripts/death/death_state.gd", [](ClassInfo& c) {
    c.field("status", &DeathState::status);
    c.field("source_id", &DeathState::source_id);
    c.field("vitality_before", &DeathState::vitality_before);
    c.field("vitality_after", &DeathState::vitality_after);
    c.method("is_dead", &DeathState::is_dead);
});

}  // namespace ddd
