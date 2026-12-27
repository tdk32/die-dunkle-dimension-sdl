// Uebersetzt aus scripts/world/world_turn_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt eines WorldTurnProcessor.process_turn()-Aufrufs.
// Enthaelt nur Diagnosedaten (was in diesem Zug passiert ist); keine
// Anzeigelogik, kein Signal-Handling.
class WorldTurnResult : public RefCounted {
    DDD_CLASS(WorldTurnResult, RefCounted)
public:
    struct DeathCause {
        static constexpr Int NONE = 0;
        static constexpr Int POISON = 1;
        static constexpr Int STARVATION = 2;
        static constexpr Int MONSTER = 3;
        static constexpr Int BURNED = 4;
    };
    // Die vier Textzeilen, die ein Zug im Meldungsfenster hinterlassen kann
    // (siehe docs/world_turn_messages_analysis.md Abschnitt 1.1). Die Farben
    // stehen NICHT hier -- diese Klasse kennt keine Anzeige; sie stehen in
    // WorldMapView._turn_message_color() neben der Originalzeile.
    //
    // `SWAMP_GAS` ist absichtlich eine eigene Konstante und kein Alias auf
    // `IngameScreen.SWAMP_GAS_MESSAGE_TEXT`: eine reine Ergebnisklasse soll
    // nicht von einer UI-Klasse abhaengen. Gegen ein Auseinanderlaufen sichert
    // `test_world_turn_messages::test_the_swamp_gas_text_has_only_one_wording`.
    inline static const String POISON_DAMAGE_MESSAGE = "DAS GIFT WIRKT!"_s;
    inline static const String HUNGER_DAMAGE_MESSAGE = "DU HUNGERST!"_s;
    inline static const String SWAMP_GAS_MESSAGE = "SUMPFGAS!"_s;
    inline static const String POISON_ACQUIRED_MESSAGE = "VERGIFTET!"_s;

    bool poison_damage_applied = false;
    bool hunger_damage_applied = false;
    bool astral_regenerated = false;
    bool food_consumed = false;
    TypedArray<String> expired_effect_names;
    bool is_dead = false;
    Int death_cause = DeathCause::NONE;
    // Sumpfgas-Wurf hat angeschlagen (ddd.twna.prg Z. 265 "SYS5681:
    // PRINT"SUMPFGAS!""), unabhaengig davon, ob der anschliessende Wurf den
    // Giftfaktor am Ende tatsaechlich erhoeht -- die Meldung erscheint im
    // Original bereits VOR dieser Pruefung.
    //
    // KORREKTUR 2026-08-10: der zweite Wurf hiess hier "Gasmasken-
    // Immunitaetswurf" und war "nicht modelliert". `GE` ist keine Gasmaske,
    // sondern die Geschicklichkeit (`PEEK(49225)`, Z. 467) -- die Probe steht
    // jetzt in SwampGasService und ihr Ergebnis in swamp_gas_poisoned, siehe
    // docs/combat_swamp_gas_analysis.md Abschnitt 4.2.
    bool swamp_gas_triggered = false;
    // Die Geschicklichkeitsprobe aus Z. 265 ist misslungen, der Giftfaktor
    // wurde tatsaechlich erhoeht (Z. 266). Immer eine Teilmenge von
    // swamp_gas_triggered.
    bool swamp_gas_poisoned = false;
    // Klaenge dieses Zuges, in Ausloesereihenfolge (Stufe A4 des Audiokapitels,
    // siehe docs/sound_effect_event_mapping_implementation.md). Ereignisnamen,
    // keine Zeilennummern -- `twna_l592` kann ohne den Originaltreiber niemand
    // lesen.
    //
    // Eine LISTE, weil ein Zug mehrere Klaenge tragen kann: Gift (Z. 259) und
    // Hunger (Z. 263) sind im Original zwei getrennte Unterroutinen desselben
    // Schleifendurchlaufs und schliessen sich nicht aus.
    //
    // Sie stehen hier und nicht als Ableitung aus den Flags im Aufrufer, weil
    // der Klang im Original auf DERSELBEN BASIC-Zeile steht wie der Schaden --
    // wer ihn spaeter aus `poison_damage_applied` rekonstruiert, hat zwei
    // Wahrheiten, die auseinanderlaufen koennen.
    TypedArray<String> sound_event_ids;

    TypedArray<String> messages();
    static String death_cause_to_string(Int cause);
};

}  // namespace ddd
