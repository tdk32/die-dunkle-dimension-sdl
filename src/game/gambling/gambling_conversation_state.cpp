#include "game/gambling/gambling_conversation_state.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/gambling/gambling_card_game_service.h"

namespace ddd {

GamblingConversationState::GamblingConversationState() {
    outcome = GamblingCardGameService::Outcome::PENDING;
    player_line_role = LocationDialogueStep::Role::HEADER;
    status_line_role = LocationDialogueStep::Role::SPEECH;
}

// Die naechste Tischanweisung, oder ein leeres Dictionary.
Dictionary GamblingConversationState::take_table_command() {
    if (table_commands.is_empty()) {
        return Dictionary();
    }
    return table_commands.pop_front();
}

// Setzt den Tisch fuer eine neue Runde zurueck (Z. 4130/4160).
void GamblingConversationState::reset_round() {
    player_cards.clear();
    dealer_cards.clear();
    player_target = 0;
    outcome = GamblingCardGameService::Outcome::PENDING;
    last_payout = 0;
    player_line = ""_s;
    status_line = ""_s;
}

Int GamblingConversationState::player_score() {
    return GamblingCardGameService::total(player_cards);
}

Int GamblingConversationState::dealer_score() {
    return GamblingCardGameService::total(dealer_cards);
}

// Schreibt `text` ab Spalte `column` in `line`, ohne den Rest zu loeschen --
// die Entsprechung eines `PRINT` mit vorangestelltem `SPC()` auf dem
// C64-Bildschirm. Kuerzere Zeilen werden bis zur Schreibstelle mit
// Leerzeichen aufgefuellt, das Ergebnis auf LINE_WIDTH beschnitten.
String GamblingConversationState::write_at(String line, Int column, String text) {
    PackedStringArray cells;
    for (Int index = 0; index < LINE_WIDTH; ++index) {
        cells.append(index < line.length() ? line[index] : " "_s);
    }
    for (Int offset = 0, offset_end = text.length(); offset < offset_end; ++offset) {
        Int target = column + offset;
        if (target < 0 || target >= LINE_WIDTH) {
            continue;
        }
        cells.set(target, text[offset]);
    }
    return ""_s.join(cells);
}

// Wie BASIC eine positive Zahl druckt: ein Leerzeichen fuer das Vorzeichen
// davor, eines dahinter (Z. 5070 `PRINT"{9E}"P;`).
String GamblingConversationState::basic_number(Int value) {
    return " %d "_s % value;
}

static const ClassBinder<GamblingConversationState> binder_GamblingConversationState(
    "GamblingConversationState", "res://scripts/gambling/gambling_conversation_state.gd", [](ClassInfo& c) {
        c.field("mode", &GamblingConversationState::mode);
        c.field("outcome", &GamblingConversationState::outcome);
    });

}  // namespace ddd
