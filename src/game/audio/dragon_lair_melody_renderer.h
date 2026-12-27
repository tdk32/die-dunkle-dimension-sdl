// Uebersetzt aus scripts/audio/dragon_lair_melody_renderer.gd
#pragma once

#include "engine/engine.h"
#include "game/audio/death_screen_music_renderer.h"

namespace ddd {

// Synthetisiert die beiden Melodien des Drachenhorts (Abweichung Nr. 402):
// den Eintritt (`twnn` Z. 5310-5319, 10 Noten) und den Sieg (Z. 6002-6018,
// 17 Noten). Beide laufen ueber Z. 5240: zwei Saegezahnstimmen ohne
// Tremolo, das Gate bleibt stehen, bis das `SYS6041` der naechsten Note die
// Register loescht.
//
// Noten, Frequenzen und die gemessenen Dauern stehen in
// `data/audio/dragon_lair_melodies.json`
// (tools/extract_dragon_lair_melodies.py).
class DragonLairMelodyRenderer : public DeathScreenMusicRenderer {
    DDD_CLASS(DragonLairMelodyRenderer, DeathScreenMusicRenderer)
public:
    inline static const String MELODIES_PATH = "res://data/audio/dragon_lair_melodies.json"_s;
    inline static const String ARRIVAL = "arrival"_s;
    inline static const String VICTORY = "victory"_s;
    // Die letzte Note klingt weiter (Z. 6020 bzw. der Wartepunkt schreiben
    // keine Register): so lange braucht der Abfall mit Decay 11 bis zur Stille.
    static constexpr double TAIL_SECONDS = 2.4;

    bool load_melodies();
    Array get_notes(String melody_id);
    double melody_seconds(String melody_id);
    Ref<AudioStreamWAV> render_melody(String melody_id);
};

}  // namespace ddd
