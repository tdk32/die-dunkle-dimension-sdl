// Uebersetzt aus scripts/world/turn_counter_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der EINE Zugzaehler des Spiels -- Gegenstueck zu den Originaladressen
// 49208-49210 (`$C038`-`$C03A`, 24 Bit, erhoeht von `SYS5440`).
//
// **Warum das ein eigenes, im GameState gehaltenes Objekt ist:** Das Original
// hat genau eine Adresse, und ALLE Treiber lesen sie. `ddd.twna.prg` Z. 7
// (Weltkarte) und `ddd.twnm.prg`/`ddd.twnp.prg` Z. 104 (3D-Dungeons) pruefen
// denselben `PEEK(49208)AND31` -- der Nahrungstakt laeuft also ueber
// Ortswechsel hinweg durch. Der Port hatte den Zaehler dagegen pro
// Szeneninstanz in `WorldTurnProcessor` liegen: jeder Wechsel in eine Stadt,
// einen Kampf oder einen Dungeon fing wieder bei 0 an, und weil 32 Zuege am
// Stueck auf der Weltkarte selten sind, wurde der Nahrungsverbrauch dadurch
// im Normalspiel fast nie ausgeloest (Nr. 69).
//
// Der Zaehler gehoert damit in dieselbe Kategorie wie
// [[WorldMonsterState]]: Zustand, der einen Szenenwechsel ueberleben muss
// und im Original Teil der gespeicherten 209 Bytes ist (`twna` Z. 462
// schreibt `$C000` + 209 Byte; 49208 liegt bei Offset 56 mitten darin).
//
// Bewusst eine Klasse und kein blankes `int` auf dem GameState: so koennen
// sich mehrere Prozessoren ein und dasselbe Objekt teilen, ohne dass einer
// von ihnen den GameState kennen muss -- die Prozessoren bleiben reine
// Logikklassen ohne Node-Bezug.
//
// **Wer erhoeht ihn?** `SYS5440` steht im Rundenkopf ALLER siebzehn
// Ortstreiber, nicht nur in `twna`/`twnm`/`twnp` (korrigiert 2026-08-17,
// Nr. 78). Angeschlossen sind deshalb: `WorldTurnProcessor` (Weltkarte),
// `DungeonTurnProcessor`, `CityTurnProcessor` (Staedte, Schloss,
// Magierorden, Feuerburg) sowie direkt `DruidCottageController`,
// `SkullKeepController` und `DragonLairController`. Wer einen neuen
// Ortscontroller baut, haengt ihn hier an -- sonst altert sein Ort nicht.
class TurnCounterState : public RefCounted {
    DDD_CLASS(TurnCounterState, RefCounted)
public:
    // Obergrenze des 24-Bit-Zaehlers im Original (`$C038`-`$C03A`). Wird in der
    // Praxis nie erreicht; steht hier, damit ein geladener oder manipulierter
    // Wert nicht unbemerkt ausserhalb des Originalwertebereichs liegt.
    static constexpr Int MAX_TURNS = 16777215;

    Int turns = 0;

    void set_turns(Int value);
    Int current_turn_number();
    void advance();
    void reset();
    Dictionary to_dictionary();
    static Ref<TurnCounterState> from_dictionary(Dictionary data);
};

}  // namespace ddd
