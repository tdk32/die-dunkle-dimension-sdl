// Uebersetzt aus scripts/magic/non_combat_spell_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CityMapData;
class DungeonRuntimeState;
class IngameScreen;
class MapMutationService;
class NonCombatSpellController;
class NonCombatSpellConversationState;
class SpellCastQuote;
class SpellCastRequest;
class SpellCastResult;

class NonCombatSpellConversation : public RefCounted {
    DDD_CLASS(NonCombatSpellConversation, RefCounted)
public:
    // Z. 3000-3004, wortgleich in `twnk` (Tempel), `twnl` (Turm) und `twnq`
    // (Schaedelfeste) -- genau die drei Orte, die diesen Weg bedienen:
    //
    //   3000 PRINT"ZAUBERSPRUCH{13}":SYS5681:SYS5681:PRINT"{9F}DER EINZIGE{13}
    //   3001 SYS5681:PRINT"ZAUBER, DER HIER{13}":SYS5681:PRINT"AUSGELÖST WERDEN{13}
    //   3002 SYS5681:PRINT"KANN, IST DER{13}":SYS5681:PRINT"BANNBRECHER.{13}
    //   3004 SYS5681:SYS5681:PRINT"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"DAS?";:GOSUB970
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 132): hier standen zwei lange
    // Saetze mit einem kaputten `?` mitten im Wort -- "AUSGEL?ST" und
    // "M?CHTEST". Das Fragezeichen war ein echtes 0x3F im Quelltext, kein
    // Anzeigefehler, und stand an einer Stelle, die der Spieler sieht.
    // Abweichung Nr. 284: der Block hat DREI Abschnitte, und die Grenzen stehen
    // in den Steuerbytes -- alle drei Treiber (`twnq`, `twnk`, `twnl`) sind hier
    // zeichengleich:
    //
    //   Z. 3000  PRINT"ZAUBERSPRUCH{13}"      ohne SYS5681 davor -> CURSORZEILE,
    //                                          ohne Farbbyte -> weiss
    //            SYS5681:SYS5681               -> eine LEERZEILE
    //            PRINT"{9F}DER EINZIGE{13}"    {9F} = CYAN, gilt bis Z. 3002
    //   Z. 3004  SYS5681:SYS5681               -> eine LEERZEILE
    //            PRINT"{9E}MÖCHTEST DU{13}"    {9E} = GELB
    //            PRINT"DAS?";:GOSUB970         kein {13} -> INLINE-Cursor
    //
    // Bis zum 2026-09-08 rannen alle acht Zeilen weiss und ohne Leerzeilen
    // durch, und der Cursor stand auf einer eigenen Zeile.
    inline static const String BANNBRECHER_HEAD_LINE = "ZAUBERSPRUCH"_s;
    static const TypedArray<String>& BANNBRECHER_BODY_LINES();
    static const TypedArray<String>& BANNBRECHER_QUESTION_LINES();
    // Der ganze Block als flache Liste, mit den zwei Leerzeilen an ihrer Stelle.
    // `state.last_messages` fuehrt ihn weiter; gezeichnet wird ueber
    // `render_bannbrecher_prompt()`, das die Farben und den Inline-Cursor kennt.
    static const TypedArray<String>& BANNBRECHER_PROMPT_LINES();
    // Die Eingabeaufforderung des Original-Zaubermenues, mit dem Leerraum am
    // Ende (siehe start()).
    inline static const String SPELL_SELECTION_PROMPT = "-WELCHER? "_s;
    // Z. 4202/4204 `PRINT"{9E}-WIEVIEL? ";:PRINT"{1F}000{9D}{9D}{9D}";` --
    // drei Ziffern mit vorbelegten Nullen, ueber die getippt wird.
    inline static const String HEAL_AMOUNT_PROMPT = "-WIEVIEL? %s"_s;
    // Die Aufforderung ohne die Ziffern -- ihre Laenge ist der Beginn des
    // Ziffernfeldes (siehe heal_amount_placeholder_length()).
    inline static const String HEAL_AMOUNT_LABEL = "-WIEVIEL? "_s;
    static constexpr Int HEAL_AMOUNT_DIGITS = 3;

    Ref<NonCombatSpellConversationState> state;
    Ref<NonCombatSpellController> controller;
    bool is_active = false;
    Ref<RandomNumberGenerator> rng;
    Ref<CharacterData> _character;
    Ref<CityMapData> _map_data;
    Ref<DungeonRuntimeState> _dungeon_state;
    bool _in_dungeon_combat = false;
    Vector2i _player_position = Vector2i(-1, -1);

    NonCombatSpellConversation();
    static void render_bannbrecher_prompt(Ref<IngameScreen> screen);
    void render_bannbrecher_answer(Ref<IngameScreen> screen);
    bool is_awaiting_heal_amount();
    bool shows_heal_amount_line();
    Int heal_amount_placeholder_length();
    TypedArray<String> start(
        Ref<CharacterData> character, String usage_context, String special_location_id = ""_s, Ref<CityMapData> map_data = nullptr,
        Ref<DungeonRuntimeState> dungeon_state = nullptr, bool in_dungeon_combat = false);
    TypedArray<String> start_bannbrecher_special(
        Ref<CharacterData> character, String location_id, Ref<CityMapData> map_data, Ref<MapMutationService> mutation_service = nullptr,
        Vector2i player_position = Vector2i(-1, -1));
    TypedArray<String> timeout();
    TypedArray<String> handle_keycode(Int keycode);
    TypedArray<String> _handle_spell_key(Int keycode);
    TypedArray<String> _handle_heal_amount_key(Int keycode);
    TypedArray<String> _handle_bannbrecher_confirmation(Int keycode);
    TypedArray<String> _cast_selected(Int spell_id, Int variable_amount);
    Ref<SpellCastResult> _cast(Int spell_id, Int variable_amount);
    TypedArray<String> _finish_cast_result_from_quote(Ref<SpellCastQuote> quote);
    Ref<SpellCastRequest> _build_request(Int spell_id);
    TypedArray<String> _close(TypedArray<String> messages);
    String _format_three_digits(String value);
    TypedArray<String> _with_spell_name(Int spell_id, TypedArray<String> messages, bool blank_line = false);
    Int _spell_id_from_keycode(Int keycode);
};

}  // namespace ddd
