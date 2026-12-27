#include "game/gambling/gambling_conversation.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/gambling/gambling_card.h"
#include "game/gambling/gambling_card_game_service.h"
#include "game/gambling/gambling_conversation_state.h"
#include "game/loot/gold_service.h"

namespace ddd {

GamblingConversation::GamblingConversation() {
    state = make<GamblingConversationState>();
    service = make<GamblingCardGameService>();
}

const TypedArray<String>& GamblingConversation::SPEAKER_HEADER() {
    static const TypedArray<String> value = array_of<String>({"DER CROUPIER"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_INTRO() {
    static const TypedArray<String> value = array_of<String>({"WIR SPIELEN DAS"_s, "SPIEL 'TEUFEL'."_s, "KENNST DU DIE"_s, "REGELN?"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_RULES_INTRO() {
    static const TypedArray<String> value = array_of<String>({"DIE REGELN SIND"_s, "EIGENTLICH GANZ"_s, "EINFACH:"_s});
    return value;
}

const TypedArray<TypedArray<String>>& GamblingConversation::MSG_RULES_PAGES() {
    static const TypedArray<TypedArray<String>> value = array_of<TypedArray<String>>(
        {array_of<String>(
             {"WIR SPIELEN MIT"_s, "KARTEN, DIE EI-"_s, "NEN WERT ZWI-"_s, "SCHEN EINEM UND"_s, "SIEBEN PUNKTEN"_s, "HABEN KÖNNEN."_s}),
         array_of<String>(
             {"MAN BEKOMMT AM"_s, "ANFANG ZWEI KAR-"_s, "TEN UND KANN"_s, "NACH WUNSCH NOCH"_s, "BIS ZU VIER DA-"_s, "ZUBEKOMMEN."_s}),
         array_of<String>(
             {"ZIEL DES SPIELES"_s, "IST ES, DREIZEHN"_s, "PUNKTE (EINEN"_s, "SATAN) ZU ERREI-"_s, "CHEN, ODER SO"_s, "NAHE WIE MÖGLICH"_s,
              "AN DIE DREIZEHN"_s, "HERANZUKOMMEN."_s}),
         array_of<String>(
             {"KOMMT MAN SCHON"_s, "MIT DEN ERSTEN"_s, "BEIDEN KARTEN"_s, "AUF DREIZEHN,"_s, "HAT MAN EINEN"_s, "'TEUFEL' UND"_s,
              "GEWINNT SOFORT."_s}),
         array_of<String>(
             {"KOMMT MAN ABER"_s, "ÜBER DREIZEHN"_s, "PUNKTE, HEISST"_s, "ES DANN 'PFUI,"_s, "TEUFEL', UND DAS"_s, "SPIEL IST VER-"_s,
              "LOREN."_s}),
         array_of<String>(
             {"DER SPIELER LEGT"_s, "VOR, DANN KOMME"_s, "ICH. BEI EINEM"_s, "GLEICHSTAND GE-"_s, "WINNE ICH. DAFÜR"_s, "HAST DU JA DEN"_s,
              "'TEUFEL'."_s})});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_RULES_QUESTION() {
    static const TypedArray<String> value = array_of<String>({"HAST DU ALLES"_s, "VERSTANDEN?"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_PLAY_OFFER() {
    static const TypedArray<String> value = array_of<String>({"WILLST DU EIN"_s, "SPIELCHEN"_s, "WAGEN?"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_BET_TOO_SMALL() {
    static const TypedArray<String> value = array_of<String>({"DER MINDESTEIN-"_s, "SATZ SIND FÜNF"_s, "GOLDSTÜCKE."_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_LOST_GOLD() {
    static const TypedArray<String> value = array_of<String>({"DEINE %d GOLD-"_s, "STÜCKE SIND WEG!"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_WON_GOLD() {
    static const TypedArray<String> value = array_of<String>({"DU ERHÄLST %d"_s, "GOLDSTÜCKE."_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_FAREWELL() {
    static const TypedArray<String> value = array_of<String>({"PECH IM SPIEL,"_s, "GLÜCK IN DER"_s, "LIEBE"_s});
    return value;
}

const TypedArray<String>& GamblingConversation::MSG_TURNS_AWAY() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

bool GamblingConversation::is_active() {
    return state->mode != GamblingConversationState::Mode::CLOSED;
}

// Z. 4010-4011.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::start() {
    state->mode = GamblingConversationState::Mode::RULES_KNOWN;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, KEYWORD_ECHO));
    steps.append_array(_speech_steps(MSG_INTRO()));
    steps.append(_ask());
    return steps;
}

// Alle J/N-Antworten des Spiels laufen hier zusammen; welche Frage gerade
// offen ist, sagt `state.mode`.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::handle_yes_no(bool is_yes) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->mode == GamblingConversationState::Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
    switch (state->mode) {
        case GamblingConversationState::Mode::RULES_KNOWN: {
            // Z. 4011: "J" ueberspringt die Erklaerung.
            steps.append_array(!is_yes ? _rules_steps(true) : _play_offer_steps());
            break;
        }
        case GamblingConversationState::Mode::RULES_UNDERSTOOD: {
            // Z. 4033: "N" wiederholt ab Seite 1, ohne den Kopf aus Z. 4012.
            steps.append_array(is_yes ? _play_offer_steps() : _rules_steps(false));
            break;
        }
        case GamblingConversationState::Mode::PLAY_OFFER: {
            // Z. 4110: "N" fuehrt direkt in den Abschied.
            steps.append_array(is_yes ? _bet_prompt_steps() : _farewell_steps());
            break;
        }
        case GamblingConversationState::Mode::HIT_OFFER: {
            // Z. 4220.
            steps.append_array(is_yes ? _player_draws_steps() : _dealer_turn_steps());
            break;
        }
        case GamblingConversationState::Mode::AGAIN_OFFER: {
            // Z. 4430 springt auf 4120, NICHT auf 4100 -- wer schon gespielt
            // hat, wird nicht noch einmal gefragt, ob er spielen will.
            steps.append_array(is_yes ? _bet_prompt_steps() : _farewell_steps());
            break;
        }
    }
    return steps;
}

// Z. 4122-4128: genau zwei Ziffern, keine Ruecktaste.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::handle_digit(String digit) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->mode != GamblingConversationState::Mode::BET_INPUT) {
        return steps;
    }
    if (digit.length() != 1 || digit < "0"_s || digit > "9"_s) {
        return steps;
    }
    state->bet_digits += digit;
    if (state->bet_digits.length() < GamblingCardGameService::BET_DIGIT_COUNT) {
        // Erst eine Ziffer: die zweite Platzhalter-Null steht noch.
        steps.append(_bet_input_line());
        return steps;
    }
    state->bet = to_int(state->bet_digits);
    // Erst zeichnen, dann leeren: Z. 4128 druckt die zweite Ziffer, bevor
    // irgendetwas anderes passiert. Andersherum stuende am Ende wieder der
    // Platzhalter "00" statt des getippten Einsatzes.
    steps.append(_bet_input_line());
    state->bet_digits = ""_s;
    if (GamblingCardGameService::bet_is_too_small(state->bet)) {
        // Z. 4128 -> 1012 -> 4100.
        steps.append(LocationDialogueStep::blank());
        for (String line : MSG_BET_TOO_SMALL()) {
            steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
        }
        steps.append_array(_play_offer_steps(0));
        return steps;
    }
    if (GamblingCardGameService::bet_is_unaffordable(state->bet, _gold())) {
        // Z. 4129 -> 4100.
        steps.append(LocationDialogueStep::line(MSG_BET_UNAFFORDABLE, LocationDialogueStep::Role::SPEECH));
        // EINE Leerzeile (Nr. 385, gemessen): Z. 4129 endet auf `SYS5681`.
        steps.append_array(_play_offer_steps(1));
        return steps;
    }
    steps.append_array(_begin_round_steps());
    return steps;
}

// ---------------------------------------------------------------- Ablauf

// Z. 4012-4033. `with_intro` unterscheidet den ersten Durchgang (Z. 4012)
// von der Wiederholung, die Z. 4033 auf 4013 schickt.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_rules_steps(bool with_intro) {
    state->mode = GamblingConversationState::Mode::RULES_UNDERSTOOD;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    if (with_intro) {
        for (String line : MSG_RULES_INTRO()) {
            steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
        }
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    }
    for (TypedArray<String> page : MSG_RULES_PAGES()) {
        for (String line : page) {
            steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
        }
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    }
    for (String line : MSG_RULES_QUESTION()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
    }
    steps.append(_ask());
    return steps;
}

// Z. 4100 `SYS5681:PRINT"WILLST DU EIN{13}"...` -- das `SYS5681` ist nur der
// Zeilenwechsel. Leerzeilen bringt der Weg dorthin mit: `GOSUB999` hinter
// einer J/N-Antwort zwei (Nr. 205.1), das `SYS5681` am Ende von Z. 4129 eine
// (Nr. 385), Z. 1013 keine (Nr. 476).
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_play_offer_steps(Int leading_blanks) {
    state->mode = GamblingConversationState::Mode::PLAY_OFFER;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int _index = 0, index_end = leading_blanks; _index < index_end; ++_index) {
        steps.append(LocationDialogueStep::blank());
    }
    for (String line : MSG_PLAY_OFFER()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
    }
    steps.append(_ask());
    return steps;
}

// Z. 4120.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_bet_prompt_steps() {
    state->mode = GamblingConversationState::Mode::BET_INPUT;
    state->bet_digits = ""_s;
    state->bet = 0;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::line(MSG_BET_PROMPT, LocationDialogueStep::Role::SPEECH));
    // Abweichung Nr. 205.2: das `SYS5681` zwischen den beiden PRINTs der
    // Z. 4120. Ohne es schreibt `_bet_input_line()` in dieselbe Logzeile wie
    // "WIEVIEL WILLST" -- die Eingabezeile liegt fest auf
    // `STATUS_LINE_INDEX` -- und die erste Zeile war nie zu sehen. Der
    // Zeilenvorschub schiebt sie eine Zeile hoch und macht die Statuszeile
    // frei.
    steps.append(LocationDialogueStep::blank());
    steps.append(_bet_input_line());
    return steps;
}

// Die Eingabezeile in ihrem aktuellen Stand: getippte Ziffern, dahinter der
// Rest des blauen Platzhalters.
Ref<LocationDialogueStep> GamblingConversation::_bet_input_line() {
    String typed = state->bet_digits;
    String remaining = BET_PLACEHOLDER.substr(typed.length());
    Ref<LocationDialogueStep> step =
        _status_line_step(COLUMN_LINE_START, MSG_BET_INPUT + typed + remaining, LocationDialogueStep::Role::SPEECH, true);
    // Z. 4120 druckt die zwei Nullen BLAU und die getippten Ziffern in
    // Weiss darueber (Abweichung Nr. 253). Der Tischbefehl traegt die
    // beiden Zahlen mit, damit der Controller die Zeile faerben kann.
    Dictionary command = state->table_commands[state->table_commands.size() - 1];
    command.set("digit_field_start"_s, COLUMN_LINE_START + MSG_BET_INPUT.length());
    command.set("digit_placeholder"_s, remaining.length());
    return step;
}

// Z. 4130-4160: Einsatz abbuchen, Tisch leeren, mischen, zwei Karten geben.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_begin_round_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Z. 4130 `GOSUB9004`: der Einsatz ist weg, bevor die erste Karte faellt.
    GoldService::remove_gold(_character(), state->bet);
    state->reset_round();
    // Z. 4130 `FORI=0TO9:SYS5681:NEXT` -- zehn Leerzeilen raeumen das
    // Gespraech aus dem Spielbereich.
    for (Int _index = 0; _index < 10; ++_index) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append(_table_step(dict({{"kind"_s, "reset"_s}})));
    steps.append(_status_line_step(COLUMN_LINE_START, MSG_SHUFFLING, LocationDialogueStep::Role::SPEECH, true));
    // Z. 4140.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_SHUFFLE));
    steps.append(LocationDialogueStep::wait_for_sound_loop());
    // Z. 4150: "DU:" in Zeile 22, "GEBE...  " ueber das "MISCHE..." hinweg.
    steps.append(_player_line_step(COLUMN_PLAYER_LABEL, MSG_PLAYER_LABEL, LocationDialogueStep::Role::HEADER, true));
    steps.append(_status_line_step(COLUMN_DEALING, MSG_DEALING, LocationDialogueStep::Role::SPEECH, false));
    // Z. 4160.
    for (Int _index = 0; _index < GamblingCardGameService::INITIAL_CARD_COUNT; ++_index) {
        steps.append_array(_deal_steps(Side::PLAYER));
    }
    steps.append_array(_after_player_cards_steps());
    return steps;
}

// Z. 4220 "J": eine weitere Karte, danach dieselbe Pruefung wie nach dem
// Startblatt.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_player_draws_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps = _deal_steps(Side::PLAYER);
    steps.append_array(_after_player_cards_steps());
    return steps;
}

// Z. 4170-4200.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_after_player_cards_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    switch (GamblingCardGameService::player_status(state->player_cards)) {
        case GamblingCardGameService::PlayerStatus::BUST: {
            steps.append_array(_resolve_steps(GamblingCardGameService::Outcome::LOST));
            break;
        }
        case GamblingCardGameService::PlayerStatus::TEUFEL: {
            steps.append_array(_resolve_steps(GamblingCardGameService::Outcome::WON));
            break;
        }
        case GamblingCardGameService::PlayerStatus::STAND: {
            steps.append_array(_dealer_turn_steps());
            break;
        }
        case GamblingCardGameService::PlayerStatus::CHOICE: {
            state->mode = GamblingConversationState::Mode::HIT_OFFER;
            steps.append(_status_line_step(COLUMN_LINE_START, MSG_HIT_OFFER, LocationDialogueStep::Role::SPEECH, true));
            steps.append(_ask());
            break;
        }
    }
    return steps;
}

// Z. 4300-4330: der Croupier gibt sich zwei Karten und zieht nach, bis er
// den Spieler ueberholt hat oder bei sechs Karten ist.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_dealer_turn_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    state->player_target = state->player_score();
    steps.append(_status_line_step(COLUMN_LINE_START, MSG_DEALER_LABEL, LocationDialogueStep::Role::HEADER, true));
    for (Int _index = 0; _index < GamblingCardGameService::INITIAL_CARD_COUNT; ++_index) {
        steps.append_array(_deal_steps(Side::DEALER));
    }
    while (GamblingCardGameService::dealer_draws_again(state->dealer_cards, state->player_target)) {
        steps.append_array(_deal_steps(Side::DEALER));
    }
    // Z. 4310/4330 `SYS5681`: das Bild rueckt eine Zeile hoch, "ICH: .."
    // bleibt also stehen (Abweichung Nr. 385). Die Ausgaenge ohne
    // Croupierzug (Z. 4170/4180) ueberschreiben dagegen die Statuszeile.
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_resolve_steps(GamblingCardGameService::dealer_outcome(state->dealer_cards, state->player_target)));
    return steps;
}

// Z. 4400-4520.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_resolve_steps(Int outcome) {
    state->outcome = outcome;
    bool won = outcome == GamblingCardGameService::Outcome::WON;
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Z. 4400/4500: dieselbe Zeile, nur in anderer Farbe.
    steps.append(_status_line_step(
        COLUMN_LINE_START, MSG_RESULT_LABEL, won ? LocationDialogueStep::Role::SPEECH : LocationDialogueStep::Role::ALERT, true));
    // Ab hier scrollt das Fenster wieder -- der Tisch wandert mit nach oben.
    steps.append(
        LocationDialogueStep::line(won ? MSG_WON : MSG_LOST, won ? LocationDialogueStep::Role::SPEECH : LocationDialogueStep::Role::ALERT));
    // Z. 4405/4505: ein Tastendruck, bevor es weitergeht -- aber **kein**
    // `GOSUB960`. Die Zeile pokt nur Zelle 2023 (Zeile 24, Spalte 39, also
    // das letzte Zeichen der untersten Meldungszeile) und loescht sie
    // danach wieder; eine eingerueckte Cursorzeile entsteht dabei nicht.
    Ref<LocationDialogueStep> wait_step = LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT);
    wait_step->wait_in_corner = true;
    steps.append(wait_step);
    if (won) {
        // Z. 4500 verdoppelt den Einsatz VOR der Meldung: wer 20 setzt,
        // liest "DU ERHÄLST 40" und hat netto 20 gewonnen.
        state->last_payout = state->bet + state->bet;
        steps.append(LocationDialogueStep::blank());
        steps.append_array(_amount_lines(MSG_WON_GOLD(), state->last_payout, LocationDialogueStep::Role::SPEECH));
        // Abweichung Nr. 541: gebucht wird erst hinter Tastendruck und
        // Meldung. Beim Aufbau der Schritte gebucht, stand der Gewinn schon
        // in der Goldanzeige, waehrend der Croupier noch gab.
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_PAYOUT));
    } else {
        steps.append(LocationDialogueStep::blank());
        // Abweichung Nr. 197: Z. 4410 setzt keine eigene Farbe, das `{96}`
        // aus Z. 4400 gilt fort -- die beiden Verlustzeilen sind hellrot.
        // Erst Z. 4420 schaltet zurueck auf `{99}`.
        steps.append_array(_amount_lines(MSG_LOST_GOLD(), state->bet, LocationDialogueStep::Role::ALERT));
    }
    // Z. 4420.
    state->mode = GamblingConversationState::Mode::AGAIN_OFFER;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::line(MSG_PLAY_AGAIN, LocationDialogueStep::Role::SPEECH));
    steps.append(_ask());
    return steps;
}

// Z. 4520, vom Controller beim Schritt EFFECT_PAYOUT gerufen.
void GamblingConversation::pay_out() {
    GoldService::add_gold(_character(), state->last_payout);
}

// Eine Karte: Rueckseite (Z. 5000-5020), Klang, 0,315 s verdeckt, dann
// aufdecken (Z. 5040-5060) und den Punktestand nachziehen (Z. 5070/5080).
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_deal_steps(Int side) {
    Ref<GamblingCard> card = service->draw_card();
    TypedArray<Ref<GamblingCard>> cards = side == Side::PLAYER ? state->player_cards : state->dealer_cards;
    cards.append(card);
    Int index = cards.size() - 1;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(_table_step(dict({{"kind"_s, "card"_s}, {"side"_s, side}, {"index"_s, index}, {"face_up"_s, false}})));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_CARD_DEALT));
    steps.append(LocationDialogueStep::delay(FACE_DOWN_SECONDS));
    card->face_up = true;
    steps.append(_table_step(dict({{"kind"_s, "card"_s}, {"side"_s, side}, {"index"_s, index}, {"face_up"_s, true}})));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_CARD_REVEALED));
    steps.append_array(_score_steps(side));
    return steps;
}

// Z. 5070/5080: der Punktestand in Spalte 28 der jeweiligen Zeile, mit
// seinen drei moeglichen Zusaetzen.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_score_steps(Int side) {
    bool is_player = side == Side::PLAYER;
    TypedArray<Ref<GamblingCard>> cards = is_player ? state->player_cards : state->dealer_cards;
    Int score = GamblingCardGameService::total(cards);
    Int line_index = is_player ? GamblingConversationState::PLAYER_LINE_INDEX : GamblingConversationState::STATUS_LINE_INDEX;
    String base = is_player ? state->player_line : state->status_line;
    String text =
        GamblingConversationState::write_at(base, GamblingConversationState::SCORE_COLUMN, GamblingConversationState::basic_number(score));
    // Z. 5070: ", SATAN!" nur bei genau 13, "TEUFEL!" zusaetzlich nur aus
    // zwei Karten -- die zweite Bedingung haengt IM Original an der ersten.
    if (score == GamblingCardGameService::TARGET_SCORE) {
        text = GamblingConversationState::write_at(text, GamblingConversationState::SCORE_COLUMN + 3, MSG_SATAN);
        if (cards.size() == GamblingCardGameService::INITIAL_CARD_COUNT) {
            text = GamblingConversationState::write_at(text, GamblingConversationState::SCORE_COLUMN + 5, MSG_TEUFEL);
        }
    }
    Int role = LocationDialogueStep::Role::HEADER;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(_line_step(line_index, text, role, is_player));
    // Z. 5080: erst warten, dann die Zeile ueberschreiben.
    if (score > GamblingCardGameService::TARGET_SCORE) {
        steps.append(LocationDialogueStep::delay(BUST_PAUSE_SECONDS));
        steps.append(_line_step(line_index, GamblingConversationState::write_at(text, COLUMN_LINE_START, MSG_BUST), role, is_player));
    }
    return steps;
}

// Z. 896-898 -- **ohne Sprecherkopfzeile** (Abweichung Nr. 145).
//
// Beide Absagen springen auf **888**, nicht auf 880:
//
//     4110 GOSUB970:IFU$="N"GOTO888
//     4420 SYS5681:SYS5681:PRINT"{99}NOCH EINMAL?";:GOSUB970:IFU$="N"GOTO888
//      880 GOSUB800:IFH=1THENPRINT"ICH MUSS WEITER{13}"…
//      896 IFH=8THENPRINT"PECH IM SPIEL,{13}"…
//
// Z. 880 traegt das `GOSUB800` -- die gelbe Kopfzeile "DER CROUPIER"/"SAGT:"
// samt oeffnendem Anfuehrungszeichen. Wer auf 888 springt, ueberspringt es:
// der Abschied haengt sich an die Rede an, die Z. 4010 geoeffnet hat, und
// erst Z. 897 schliesst sie mit `.%`.
//
// Der Port setzte Kopfzeile und oeffnendes Zitat trotzdem -- der Croupier
// stellte sich mitten im laufenden Gespraech noch einmal vor.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_farewell_steps() {
    state->mode = GamblingConversationState::Mode::CLOSED;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (Int index = 0, index_end = MSG_FAREWELL().size(); index < index_end; ++index) {
        String text = MSG_FAREWELL()[index];
        if (index == MSG_FAREWELL().size() - 1) {
            text = LocationDialogueStep::closing_speech(text);
        }
        steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
    }
    steps.append(LocationDialogueStep::blank());
    for (String line : MSG_TURNS_AWAY()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    // Abweichung Nr. 205.3: Z. 898 endet auf `PRINT"AB.{13}":SYS5681:GOTO100`
    // -- hinter "AB." steht noch eine Leerzeile. Im Zollgespraech
    // (`CityGateConversation._narration_steps()`) war sie gebaut, hier nicht.
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// ------------------------------------------------------------- Bausteine

// Z. 800/814/819 plus die Rede selbst.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_speech_steps(Array lines) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append(LocationDialogueStep::line("SAGT:"_s, LocationDialogueStep::Role::HEADER));
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String text = to_string(lines[index]);
        if (index == 0) {
            text = LocationDialogueStep::opening_speech(text);
        }
        steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
    }
    return steps;
}

// Z. 4410/4510: der Betrag steht nur in der ERSTEN der beiden Zeilen
// ("DEINE 20 GOLD-" / "STÜCKE SIND WEG!"). Ein `%` auf die zweite wirft zur
// Laufzeit "not all arguments converted" -- deshalb wird nur formatiert, wo
// auch ein Platzhalter steht.
//
// `role` haengt am Ausgang (Abweichung Nr. 197): eine PETSCII-Farbe gilt bis
// zur naechsten, und Z. 4410 setzt keine. Der Verlustpfad erbt damit das
// `{96}` aus Z. 4400, der Gewinnpfad das `{99}` aus Z. 4500. Frueher stand
// hier fest `Role.SPEECH` -- auf dem Verlustpfad die falsche Farbe.
TypedArray<Ref<LocationDialogueStep>> GamblingConversation::_amount_lines(Array lines, Int amount, Int role) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Variant line : lines) {
        String text = to_string(line);
        if (text.contains("%d"_s)) {
            text = text % amount;
        }
        steps.append(LocationDialogueStep::line(text, role));
    }
    return steps;
}

Ref<LocationDialogueStep> GamblingConversation::_ask() {
    return LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO);
}

// Schreibt in die Punktestandszeile des Spielers (Bildschirmzeile 22).
Ref<LocationDialogueStep> GamblingConversation::_player_line_step(Int column, String text, Int role, bool fresh) {
    String base = fresh ? ""_s : state->player_line;
    return _line_step(GamblingConversationState::PLAYER_LINE_INDEX, GamblingConversationState::write_at(base, column, text), role, true);
}

// Schreibt in die unterste Zeile (Bildschirmzeile 23).
Ref<LocationDialogueStep> GamblingConversation::_status_line_step(Int column, String text, Int role, bool fresh) {
    String base = fresh ? ""_s : state->status_line;
    return _line_step(GamblingConversationState::STATUS_LINE_INDEX, GamblingConversationState::write_at(base, column, text), role, false);
}

// Der Zustand behaelt die volle Zeilenbreite -- die naechste Teilschreibung
// rechnet in Spalten und braucht sie. Auf den Bildschirm gehen die
// Leerzeichen am Zeilenende dagegen NICHT:
//
// `set_message_log_line()` ersetzt die Zeile vollstaendig, sie loeschen also
// nichts mehr. Sichtbar waeren sie ohnehin nicht -- aber sie zaehlen mit:
// "NOCH EINE?" auf 16 Zeichen aufgefuellt, dazu das Leerzeichen und der
// Cursor der J/N-Abfrage, ergibt 18 Zeichen. Das Meldungsfenster bricht
// zeichenbasiert um und schob dadurch eine Zeile nach, die es im Original
// nicht gibt -- der Croupier verlor so seine "ICH:"-Zeile.
Ref<LocationDialogueStep> GamblingConversation::_line_step(Int line_index, String text, Int role, bool is_player_line) {
    if (is_player_line) {
        state->player_line = text;
        state->player_line_role = role;
    } else {
        state->status_line = text;
        state->status_line_role = role;
    }
    return _table_step(dict({{"kind"_s, "line"_s}, {"index"_s, line_index}, {"text"_s, text.rstrip(" "_s)}, {"role"_s, role}}));
}

// Haengt einen Tischbefehl an und liefert den Schritt, der ihn abruft.
Ref<LocationDialogueStep> GamblingConversation::_table_step(Dictionary command) {
    state->table_commands.append(command);
    return LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_TABLE);
}

Ref<CharacterData> GamblingConversation::_character() {
    if (character_override != nullptr) {
        return character_override;
    }
    Ref<GameStateData> game_state = _game_state();
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

Int GamblingConversation::_gold() {
    Ref<CharacterData> character = _character();
    return character != nullptr ? character->gold : 0;
}

Ref<GameStateData> GamblingConversation::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<GamblingConversation> binder_GamblingConversation(
    "GamblingConversation", "res://scripts/gambling/gambling_conversation.gd", [](ClassInfo& c) {
        c.constant("MSG_INTRO", [] { return Variant(GamblingConversation::MSG_INTRO()); });
        c.constant("MSG_RULES_INTRO", [] { return Variant(GamblingConversation::MSG_RULES_INTRO()); });
        c.constant("MSG_RULES_PAGES", [] { return Variant(GamblingConversation::MSG_RULES_PAGES()); });
        c.constant("MSG_RULES_QUESTION", [] { return Variant(GamblingConversation::MSG_RULES_QUESTION()); });
        c.constant("MSG_PLAY_OFFER", [] { return Variant(GamblingConversation::MSG_PLAY_OFFER()); });
        c.constant("MSG_BET_PROMPT", [] { return Variant(GamblingConversation::MSG_BET_PROMPT); });
        c.constant("MSG_BET_INPUT", [] { return Variant(GamblingConversation::MSG_BET_INPUT); });
        c.constant("MSG_BET_TOO_SMALL", [] { return Variant(GamblingConversation::MSG_BET_TOO_SMALL()); });
        c.constant("MSG_BET_UNAFFORDABLE", [] { return Variant(GamblingConversation::MSG_BET_UNAFFORDABLE); });
        c.constant("MSG_SHUFFLING", [] { return Variant(GamblingConversation::MSG_SHUFFLING); });
        c.constant("MSG_DEALING", [] { return Variant(GamblingConversation::MSG_DEALING); });
        c.constant("MSG_PLAYER_LABEL", [] { return Variant(GamblingConversation::MSG_PLAYER_LABEL); });
        c.constant("MSG_DEALER_LABEL", [] { return Variant(GamblingConversation::MSG_DEALER_LABEL); });
        c.constant("MSG_HIT_OFFER", [] { return Variant(GamblingConversation::MSG_HIT_OFFER); });
        c.constant("MSG_RESULT_LABEL", [] { return Variant(GamblingConversation::MSG_RESULT_LABEL); });
        c.constant("MSG_SATAN", [] { return Variant(GamblingConversation::MSG_SATAN); });
        c.constant("MSG_TEUFEL", [] { return Variant(GamblingConversation::MSG_TEUFEL); });
        c.constant("MSG_BUST", [] { return Variant(GamblingConversation::MSG_BUST); });
        c.constant("MSG_LOST", [] { return Variant(GamblingConversation::MSG_LOST); });
        c.constant("MSG_WON", [] { return Variant(GamblingConversation::MSG_WON); });
        c.constant("MSG_LOST_GOLD", [] { return Variant(GamblingConversation::MSG_LOST_GOLD()); });
        c.constant("MSG_WON_GOLD", [] { return Variant(GamblingConversation::MSG_WON_GOLD()); });
        c.constant("MSG_PLAY_AGAIN", [] { return Variant(GamblingConversation::MSG_PLAY_AGAIN); });
        c.constant("MSG_FAREWELL", [] { return Variant(GamblingConversation::MSG_FAREWELL()); });
        c.constant("MSG_TURNS_AWAY", [] { return Variant(GamblingConversation::MSG_TURNS_AWAY()); });
        c.field("state", &GamblingConversation::state);
        c.method("is_active", &GamblingConversation::is_active);
        c.method("start", &GamblingConversation::start);
    });

}  // namespace ddd
