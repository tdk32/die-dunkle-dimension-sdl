#include "game/magic/non_combat_spell_conversation.h"

#include "game/character/character_data.h"
#include "game/magic/non_combat_spell_controller.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/magic/wunderheilung_effect_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

NonCombatSpellConversation::NonCombatSpellConversation() {
    state = make<NonCombatSpellConversationState>();
    controller = make<NonCombatSpellController>();
    rng = make<RandomNumberGenerator>();
}

const TypedArray<String>& NonCombatSpellConversation::BANNBRECHER_BODY_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DER EINZIGE"_s, "ZAUBER, DER HIER"_s, "AUSGELÖST WERDEN"_s, "KANN, IST DER"_s, "BANNBRECHER."_s});
    return value;
}

const TypedArray<String>& NonCombatSpellConversation::BANNBRECHER_QUESTION_LINES() {
    static const TypedArray<String> value = array_of<String>({"MÖCHTEST DU"_s, "DAS?"_s});
    return value;
}

const TypedArray<String>& NonCombatSpellConversation::BANNBRECHER_PROMPT_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"ZAUBERSPRUCH"_s, ""_s, "DER EINZIGE"_s, "ZAUBER, DER HIER"_s, "AUSGELÖST WERDEN"_s, "KANN, IST DER"_s, "BANNBRECHER."_s, ""_s,
         "MÖCHTEST DU"_s, "DAS?"_s});
    return value;
}

// **Eine** Zeichenroutine fuer beide Aufrufer (Schaedelfeste und die zwei
// Magierorden). Vorher hatte jeder Ort seine eigene, und die zwei sind
// auseinandergelaufen: die Schaedelfeste hatte seit Nr. 280 das Dreieck, der
// Tempel nicht. Zwei Umsetzungen derselben Originalzeile driften auseinander
// -- deshalb steht sie hier nur einmal.
void NonCombatSpellConversation::render_bannbrecher_prompt(Ref<IngameScreen> screen) {
    if (screen == nullptr) {
        return;
    }
    // Z. 3000: auf die Cursorzeile, ohne Farbbyte.
    screen->append_movement_result(BANNBRECHER_HEAD_LINE);
    screen->push_blank_line();
    screen->append_new_lines(BANNBRECHER_BODY_LINES(), IngameScreen::CYAN_MESSAGE_COLOR());
    // Z. 3004: die zweite Leerzeile, dann die Frage in Gelb.
    screen->push_blank_line();
    screen->append_new_lines(BANNBRECHER_QUESTION_LINES(), IngameScreen::PROMPT_COLOR());
    // `GOSUB970` -- ein Leerzeichen hinter "DAS?", dahinter der weisse Cursor.
    screen->begin_inline_input();
}

// Alles hinter der Taste (Z. 3004-3020, Abweichung Nr. 369), wieder fuer alle
// drei Orte an einer Stelle:
//
//   971  PRINTU$"{99}{13}":GOTO999   Taste hinter "DAS?", ab hier hellgruen
//   999  SYS5681:SYS5681             eine Leerzeile
//   100  ...SYS5681                  der Zugkopf auf neuer Zeile
//
// Bei N druckt Z. 3004 nichts weiter und springt nach Z. 100 -- die frische
// Zeile aus Z. 999 bleibt dann ebenfalls leer.
//
// Den Zugkopf setzt der Ort selbst: in der Schaedelfeste kann ihm der
// Erzdaemon oder ein Ueberfall zuvorkommen (Nr. 467).
void NonCombatSpellConversation::render_bannbrecher_answer(Ref<IngameScreen> screen) {
    if (screen == nullptr) {
        return;
    }
    bool declined = state->last_result == nullptr;
    screen->append_movement_result(declined ? "N"_s : "J"_s);
    screen->push_blank_line();
    if (declined) {
        screen->push_blank_line();
    } else {
        // Z. 3006/3008 tragen `{96}`, Z. 3010 hat kein eigenes Farbbyte.
        Color color = IngameScreen::BLOCKED_MESSAGE_COLOR();
        if (state->last_result->blocked_reason == "insufficient_ingredients"_s) {
            color = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
        }
        screen->append_new_lines(state->last_messages, color);
    }
}

// Laeuft gerade die dreistellige Mengenabfrage `-WIEVIEL?` (Z. 4204)?
bool NonCombatSpellConversation::is_awaiting_heal_amount() {
    return state->mode == NonCombatSpellConversationState::Mode::AWAITING_HEAL_AMOUNT;
}

// Ist die zuletzt ausgegebene Zeile die Mengenabfrage? Das gilt waehrend
// der Eingabe UND fuer den Aufruf, der sie mit der dritten Ziffer schliesst
// -- die fertige Zeile `-WIEVIEL? 025` traegt im Original dieselben Farben
// (gelb, dann weiss), nur ohne blauen Rest. Die Controller faerben danach
// (Abweichung Nr. 305); `is_awaiting_heal_amount()` ist dafuer schon
// `false`.
bool NonCombatSpellConversation::shows_heal_amount_line() {
    if (state->last_messages.is_empty()) {
        return false;
    }
    return state->last_messages[state->last_messages.size() - 1].begins_with(HEAL_AMOUNT_LABEL);
}

// Wie viele Stellen der blauen Schablone gerade noch UNueberschrieben
// sind (Abweichung Nr. 253). `0`, solange keine Mengenabfrage laeuft.
Int NonCombatSpellConversation::heal_amount_placeholder_length() {
    if (!is_awaiting_heal_amount()) {
        return 0;
    }
    return maxi(HEAL_AMOUNT_DIGITS - state->input_buffer.length(), 0);
}

TypedArray<String> NonCombatSpellConversation::start(
    Ref<CharacterData> character, String usage_context, String special_location_id, Ref<CityMapData> map_data,
    Ref<DungeonRuntimeState> dungeon_state, bool in_dungeon_combat) {
    _character = character;
    _map_data = map_data;
    _dungeon_state = dungeon_state;
    _in_dungeon_combat = in_dungeon_combat;
    _player_position = Vector2i(-1, -1);
    state = make<NonCombatSpellConversationState>();
    state->mode = NonCombatSpellConversationState::Mode::AWAITING_SPELL;
    state->usage_context = usage_context;
    state->special_location_id = special_location_id;
    is_active = true;
    // Z. 291 (`twna`) bzw. Z. 4000 (`twnm`/`twnp`), wortgleich:
    // `PRINT"ZAUBERSPRUCH":SYS5681:PRINT"{9E}-WELCHER? "`. Der Leerraum am
    // Ende gehoert zur Originalzeile -- der gedrueckte Buchstabe landet
    // unmittelbar dahinter (Z. 295 `PRINTU$;`). Er ist ausserdem der
    // Schluessel in IngameScreen._LINE_COLOR_OVERRIDES: ohne ihn bleibt die
    // Zeile weiss statt gelb.
    state->last_messages = array_of<String>({"ZAUBERSPRUCH"_s, SPELL_SELECTION_PROMPT});
    return state->last_messages;
}

// `player_position` wird nur von der Schaedelfeste gebraucht: dort ist die
// Kartenmutation spielerrelativ (twnq Z. 3020 `H=5934+35*Y+X`), waehrend
// Tempel und Turm feste Adressbereiche umschreiben.
TypedArray<String> NonCombatSpellConversation::start_bannbrecher_special(
    Ref<CharacterData> character, String location_id, Ref<CityMapData> map_data, Ref<MapMutationService> mutation_service,
    Vector2i player_position) {
    _character = character;
    _map_data = map_data;
    _dungeon_state = nullptr;
    _in_dungeon_combat = false;
    _player_position = player_position;
    controller->map_mutation_service = mutation_service;
    state = make<NonCombatSpellConversationState>();
    state->mode = NonCombatSpellConversationState::Mode::BANNBRECHER_CONFIRMATION;
    state->usage_context = SpellCastingService::CONTEXT_MAGIC_ORDER;
    state->special_location_id = location_id;
    state->selected_spell_id = 5;
    is_active = true;
    state->last_messages = BANNBRECHER_PROMPT_LINES().duplicate();
    return state->last_messages;
}

// Zeitablauf der Buchstabenabfrage (`twna` Z. 292, Abweichung Nr. 100):
//
//     291 PRINT"ZAUBERSPRUCH":SYS5681:PRINT"-WELCHER? ";:Z=0
//     292 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO292
//     293 IFU$=>"A"ANDU$<="P"GOTO295
//     294 PRINT"KEINER":RETURN
//
// `Z=Z+1` steht in DERSELBEN Zeile wie das Sprungziel -- der Zaehler laeuft
// also wirklich hoch, anders als bei der Richtungsabfrage der Staedte
// (Z. 252 springt auf sich selbst). Nach 600 Durchlaeufen faellt die
// Abfrage in Z. 294 und antwortet "KEINER".
//
// **Nur** die Buchstabenabfrage. Die Mengenabfrage der WUNDERHEILUNG
// (Z. 315-318) und die Ja/Nein-Abfrage des Bannbrechers (Z. 3004 ->
// `GOSUB970`, `GETU$:...:GOTO971`) haben keinen Zaehler und warten
// unbegrenzt -- deshalb gibt diese Methode dort eine leere Liste zurueck.
TypedArray<String> NonCombatSpellConversation::timeout() {
    if (!is_active) {
        return TypedArray<String>();
    }
    if (state->mode != NonCombatSpellConversationState::Mode::AWAITING_SPELL) {
        return TypedArray<String>();
    }
    state->pending_echo = ""_s;
    return _close(array_of<String>({"KEINER"_s}));
}

TypedArray<String> NonCombatSpellConversation::handle_keycode(Int keycode) {
    if (!is_active) {
        return TypedArray<String>();
    }
    switch (state->mode) {
        case NonCombatSpellConversationState::Mode::AWAITING_SPELL: {
            return _handle_spell_key(keycode);
        }
        case NonCombatSpellConversationState::Mode::AWAITING_HEAL_AMOUNT: {
            return _handle_heal_amount_key(keycode);
        }
        case NonCombatSpellConversationState::Mode::BANNBRECHER_CONFIRMATION: {
            return _handle_bannbrecher_confirmation(keycode);
        }
    }
    return TypedArray<String>();
}

TypedArray<String> NonCombatSpellConversation::_handle_spell_key(Int keycode) {
    state->pending_echo = ""_s;
    if (keycode == KEY_ESCAPE) {
        return _close(array_of<String>({"KEINER"_s}));
    }
    Int spell_id = _spell_id_from_keycode(keycode);
    if (spell_id <= 0) {
        return _close(array_of<String>({"KEINER"_s}));
    }
    // Z. 295/4040 `PRINTU$;` -- der Buchstabe erscheint hinter der
    // Eingabeaufforderung, nicht auf einer eigenen Zeile.
    state->pending_echo = String::chr(keycode);
    state->selected_spell_id = spell_id;
    // Original twna Z. 295 (Weltkarte, H=0 UND H=1): `IFJ=1ORJ=5GOTO302` --
    // der Zaubername wird noch ausgegeben, dann `WOZU JETZT?`, vor jeder
    // Bekanntheits-, Zutaten- und Astralpruefung. Im Ego-3D-Dungeon gilt das
    // nur fuer ID 5: twnm/twnp Z. 4041 sperrt 5, 8, 12, 13 und 16 -- MAG.
    // LICHT (ID 1) ist dort ausdruecklich NICHT gesperrt und laeuft in
    // Z. 4120-4128 durch. Die vier zusaetzlich gesperrten IDs sind im Port
    // `combat_only` und fallen schon in SpellCastingService._is_context_valid()
    // mit derselben Meldung heraus.
    //
    // Im DUNGEONKAMPF sperrt Z. 4121 `IFH=1GOTO4060` MAG. LICHT zwar auch,
    // aber erst hinter "DU KONZENTRIERST DICH..." und dem Zutatenverbrauch
    // (Nr. 384, am Original gemessen) -- das entscheidet SpellCastingService.
    bool is_dungeon_menu =
        one_of(state->usage_context, {SpellCastingService::CONTEXT_DUNGEON, SpellCastingService::CONTEXT_DUNGEON_COMBAT});
    if (spell_id == 5 || (spell_id == 1 && !is_dungeon_menu)) {
        // Der Zaubername steht auch hier VOR der Abweisung: in Z. 295 kommt
        // `PRINTZ$(J-1)` vor `IFJ=1ORJ=5GOTO302`. Und Z. 302 beginnt mit
        // einem zweiten `SYS5681` -- dazwischen steht eine Leerzeile
        // (Abweichung Nr. 304, am Original gemessen).
        return _close(_with_spell_name(spell_id, array_of<String>({"WOZU JETZT?"_s}), true));
    }
    if (spell_id == 4) {
        // KORRIGIERTE REIHENFOLGE (2026-08-11): Z. 4200-4202 (bzw. `twna`
        // Z. 312-314) zieht erst die 10 Astralpunkte ab und wuerfelt gegen die
        // Charisma -- die Frage `-WIEVIEL?` steht ERST hinter `GOSUB4110`
        // ("ES GELINGT!"). Vorher hat dieser Port zuerst gefragt und danach
        // gewuerfelt; ein misslungener Zauber liess den Spieler also eine Zahl
        // eintippen, die nie gebraucht wurde.
        Ref<SpellCastResult> cast = _cast(spell_id, -1);
        if (!cast->success) {
            return _close(cast->messages);
        }
        state->mode = NonCombatSpellConversationState::Mode::AWAITING_HEAL_AMOUNT;
        state->input_buffer = ""_s;
        TypedArray<String> lines = cast->messages.duplicate();
        lines.append(HEAL_AMOUNT_PROMPT % "000"_s);
        state->last_messages = lines;
        return state->last_messages;
    }
    return _cast_selected(spell_id, -1);
}

TypedArray<String> NonCombatSpellConversation::_handle_heal_amount_key(Int keycode) {
    // Die Ziffernabfrage druckt ihre eigene Zeile neu (`-WIEVIEL? 007`), sie
    // haengt nichts an -- also kein Widerhall.
    state->pending_echo = ""_s;
    // **Kein Ausweg ueber ESC** (Abweichung Nr. 305). Z. 316/4206-4208 kennt
    // nur die Ruecktaste und die Ziffern; jede andere Taste faellt mit
    // `IFU$<"0"ORU$>"9"GOTO4206` wortlos in die Schleife zurueck, und einen
    // Zeitablauf hat die Schleife auch nicht (am Original 2026-09-15
    // gemessen: nach 12 s ohne Taste stand sie unveraendert). Der Port
    // schloss hier frueher mit `KEINER` -- eine Zeile, die das Original an
    // dieser Stelle nie druckt. Wer nicht heilen will, tippt `000`: die
    // 10 Astral sind ohnehin schon weg.
    // Z. 4206/316 `IFU$=CHR$(20)THENPRINTLEFT$("{9D}{9D}",I);:GOTO4204` -- die
    // Ruecktaste springt auf Z. 4204 zurueck (`PRINT"{1F}000...";:J=0:FORI=0TO2`)
    // und setzt damit die GANZE Zahl zurueck, nicht nur die letzte Ziffer. Die
    // Zeile stand nur im Kampfzweig nachgebaut, im Zaubermenue fehlte sie ganz.
    if (keycode == KEY_BACKSPACE) {
        if (state->input_buffer.is_empty()) {
            return TypedArray<String>();
        }
        state->input_buffer = ""_s;
        state->last_messages = array_of<String>({HEAL_AMOUNT_PROMPT % _format_three_digits(state->input_buffer)});
        return state->last_messages;
    }
    if (keycode < KEY_0 || keycode > KEY_9) {
        return TypedArray<String>();
    }
    state->input_buffer += String::chr(keycode);
    if (state->input_buffer.length() < 3) {
        state->last_messages = array_of<String>({HEAL_AMOUNT_PROMPT % _format_three_digits(state->input_buffer)});
        return state->last_messages;
    }
    state->variable_amount = to_int(state->input_buffer.substr(0, 3));
    // Z. 4218/4220: die Zahl wird auf Rest-Astral und fehlende Vitalitaet
    // gedeckelt und dann angewandt. Gewuerfelt wurde schon -- hier kommt
    // keine weitere Meldung mehr, das Original druckt hinter den drei Ziffern
    // nichts als den Klang (Z. 4214).
    Dictionary healing = WunderheilungEffectService::apply_variable_healing(_character, state->variable_amount);
    if (state->last_result != nullptr) {
        state->last_result->variable_amount = state->variable_amount;
        state->last_result->healing_results.append(healing);
        if (_character != nullptr) {
            state->last_result->astral_after = _character->astral_energy;
            state->last_result->astral_spent = maxi(state->last_result->astral_before - state->last_result->astral_after, 0);
        }
    }
    // Z. 318/4210 `PRINT"{05}"U$;` druckt auch die DRITTE Ziffer, bevor
    // irgendetwas anderes passiert. Der Port gab hier `[]` zurueck -- und
    // weil kein Controller danach neu zeichnet, blieb auf dem Schirm die
    // Zeile nach der ZWEITEN Ziffer stehen (`-WIEVIEL? 020` statt `025`).
    // Abweichung Nr. 305, am Original gemessen.
    TypedArray<String> closing = array_of<String>({HEAL_AMOUNT_PROMPT % state->input_buffer.substr(0, 3)});
    return _close(closing);
}

TypedArray<String> NonCombatSpellConversation::_handle_bannbrecher_confirmation(Int keycode) {
    state->pending_echo = ""_s;
    if (keycode == KEY_N || keycode == KEY_ESCAPE) {
        return _close(TypedArray<String>());
    }
    if (keycode != KEY_J) {
        return TypedArray<String>();
    }
    return _cast_selected(5, -1);
}

TypedArray<String> NonCombatSpellConversation::_cast_selected(Int spell_id, Int variable_amount) {
    return _close(_cast(spell_id, variable_amount)->messages);
}

// Der Zauberwurf selbst, ohne das Gespraech zu schliessen -- WUNDERHEILUNG
// braucht danach noch die Mengenabfrage.
Ref<SpellCastResult> NonCombatSpellConversation::_cast(Int spell_id, Int variable_amount) {
    Ref<SpellCastRequest> request = _build_request(spell_id);
    request->variable_amount = variable_amount;
    state->last_result = controller->cast_spell(request, _character, rng, _map_data, _dungeon_state);
    state->last_quote = controller->last_quote;
    state->action_consumed = state->last_result->success || state->last_result->failed;
    return state->last_result;
}

TypedArray<String> NonCombatSpellConversation::_finish_cast_result_from_quote(Ref<SpellCastQuote> quote) {
    Ref<SpellCastResult> result = make<SpellCastResult>();
    result->spell_id = state->selected_spell_id;
    result->blocked_reason = quote->blocked_reason;
    result->messages = quote->messages;
    state->last_result = result;
    return _close(quote->messages);
}

Ref<SpellCastRequest> NonCombatSpellConversation::_build_request(Int spell_id) {
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = spell_id;
    request->caster_id = "player"_s;
    request->usage_context = state->usage_context;
    request->special_location_id = state->special_location_id;
    request->in_dungeon_combat = _in_dungeon_combat;
    request->caster_position = _player_position;
    if (_character != nullptr) {
        request->astral_before = _character->astral_energy;
        request->known_spell_ids = _character->known_spell_ids.duplicate();
    }
    return request;
}

TypedArray<String> NonCombatSpellConversation::_close(TypedArray<String> messages) {
    state->last_messages = messages;
    is_active = false;
    state->mode = NonCombatSpellConversationState::Mode::CLOSED;
    return messages;
}

// Z. 4204 `PRINT"{1F}000{9D}{9D}{9D}";` setzt drei Nullen und schiebt den
// Cursor auf die ERSTE zurueck; Z. 4210 `PRINT"{05}"U$;` ueberschreibt sie
// dann von links nach rechts. Nach der ersten Ziffer steht dort also `700`,
// nicht `007` -- passend zu Z. 4210 `J=J+(ASC(U$)-48)*10^(2-I)`, wo die erste
// Ziffer die Hunderterstelle ist. Dieselbe Regel wie
// CombatFieldController._format_heal_amount(); dieser Zweig hat sie bis
// 2026-08-16 verkehrt herum aufgefuellt.
String NonCombatSpellConversation::_format_three_digits(String value) {
    Int suffix_length = maxi(3 - value.length(), 0);
    return value + "000"_s.substr(0, suffix_length);
}

// Der Zaubername vor einer Meldung -- dieselbe Regel wie in
// SpellCastQuote._with_spell_name(), nur fuer die Abweisungen, die dieses
// Gespraech selbst faellt und die deshalb gar nicht erst bei
// SpellCastingService ankommen.
//
// `blank_line` ist Abweichung Nr. 304: Z. 295 endet auf `SYS5681`, ein
// zweites am Anfang des Ausgangs laesst die Zeile leer stehen. Am Sonderort
// des Magierordens gibt es sie nicht (`twnk` kennt sie an keiner Stelle).
TypedArray<String> NonCombatSpellConversation::_with_spell_name(Int spell_id, TypedArray<String> messages, bool blank_line) {
    Ref<SpellData> spell = SpellCatalog::get_spell(spell_id);
    if (spell == nullptr) {
        return messages;
    }
    TypedArray<String> lines = array_of<String>({spell->display_name});
    if (blank_line && state->usage_context != SpellCastingService::CONTEXT_MAGIC_ORDER) {
        lines.append(""_s);
    }
    lines.append_array(messages);
    return lines;
}

Int NonCombatSpellConversation::_spell_id_from_keycode(Int keycode) {
    if (keycode >= KEY_A && keycode <= KEY_P) {
        return keycode - KEY_A + 1;
    }
    return -1;
}

static const ClassBinder<NonCombatSpellConversation> binder_NonCombatSpellConversation(
    "NonCombatSpellConversation", "res://scripts/magic/non_combat_spell_conversation.gd", [](ClassInfo& c) {
        c.field("state", &NonCombatSpellConversation::state);
        c.field("is_active", &NonCombatSpellConversation::is_active);
        c.field("rng", &NonCombatSpellConversation::rng);
        c.field("_map_data", &NonCombatSpellConversation::_map_data);
        c.method("is_awaiting_heal_amount", &NonCombatSpellConversation::is_awaiting_heal_amount);
        c.method("shows_heal_amount_line", &NonCombatSpellConversation::shows_heal_amount_line);
        c.method("heal_amount_placeholder_length", &NonCombatSpellConversation::heal_amount_placeholder_length);
        c.method("start", &NonCombatSpellConversation::start, [] { return array({""_s, nullptr, nullptr, false}); });
        c.method("timeout", &NonCombatSpellConversation::timeout);
        c.method("handle_keycode", &NonCombatSpellConversation::handle_keycode);
    });

}  // namespace ddd
