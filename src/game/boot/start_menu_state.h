// Uebersetzt aus scripts/boot/start_menu_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class StartMenuState : public Resource {
    DDD_CLASS(StartMenuState, Resource)
public:
    struct Action {
        static constexpr Int NONE = 0;
        static constexpr Int NEW_GAME = 1;
        static constexpr Int LOAD_GAME = 2;
    };
    // Die Ziffernabfrage vor dem Laden, aus der G64-Auflage uebernommen
    // (Nutzerentscheidung 2026-08-19/20, siehe
    // docs/original_edition_comparison.md Abschnitt 3.1/31):
    //
    //   prep 130 …"LEG BITTE DIE SPEICHERDISKETTE EIN "
    //   prep 132 …"UND WÄHLE DIE SPEICHERNUMMER 0 - 9 "
    //   prep 134 GETU$:IFU$<"0"ORU$>"9"GOTO134
    //   prep 136 PRINTSPC(90)"{96}LADE SPIELSTAND "U$"{90}"
    //
    // Unsere Auflage kennt hier nur einen einzigen Spielstand und wartet in
    // Z. 134 auf RETURN. Die Diskettenzeile (Z. 130) entfaellt im Port aus
    // demselben Grund wie beim Speichern (WorldMapView._save_current_game(),
    // Entscheidung 2026-08-16): es gibt kein Laufwerk, der Spieler kann der
    // Anweisung nicht folgen. Mit ihr entfaellt das anknuepfende "UND".
    inline static const String LOAD_SLOT_PROMPT_MESSAGE = "WÄHLE DIE SPEICHERNUMMER 0 - 9"_s;

    Int selected_action = Action::NONE;
    bool action_in_progress = false;
    bool awaiting_load_slot = false;
    // Z. 130 loescht das Menue; danach stehen nur noch Titelleiste und Frage,
    // bis der Spielstand laeuft oder das Laden scheitert.
    bool load_slot_screen_visible = false;
    String message;

    bool begin_action(Int action);
    void finish_action(String result_message = ""_s);
    void begin_load_slot_prompt();
    void finish_load_slot_prompt(String result_message = ""_s);
    void reset();
};

}  // namespace ddd
