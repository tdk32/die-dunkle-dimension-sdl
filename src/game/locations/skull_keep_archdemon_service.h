// Uebersetzt aus scripts/locations/skull_keep_archdemon_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Logik des Erzdaemon-Ereignisses der Schaedelfeste
// (ddd.twnq.prg Z. 290-322, siehe docs/skull_keep_analysis.md Abschnitt 11).
// Keine UI, keine Szenenkenntnis -- der Controller ruft nur auf und stellt
// die zurueckgegebenen Zeilen dar.
//
// Es ist ausdruecklich KEIN Kampf: keine Gegnerliste, keine Runden, keine
// Flucht, keine Erfahrungspunkte. Der Spieler nimmt Schaden, danach laeuft
// die Bewegungsschleife weiter (Z. 320: `IFHPGOTO105`).
//
// Alle Zufallswuerfe laufen ueber einen injizierbaren
// RandomNumberGenerator, damit die Originalformeln testbar sind.
// `FNR(X)` des Originals ist `INT(X*RND(TI))+1`, also 1..X.
class SkullKeepArchdemonService : public RefCounted {
    DDD_CLASS(SkullKeepArchdemonService, RefCounted)
public:
    // Z. 101: `IFY<9ANDQ0=10GOTO300` -- kein Zufallswurf, jedes Betreten zaehlt.
    static constexpr Int TRIGGER_TILE = 10;
    // `Y < 9`, also die Zeilen 0..8.
    static constexpr Int TRIGGER_MAX_Y = 9;
    // Z. 300, Farbe `{99}` -- im Port die Rolle SPEECH.
    static const TypedArray<String>& HEADER_LINES();
    // Z. 290-295: `ONFNR(5)GOTO291,292,293,294,295`, gleichverteilt.
    static const TypedArray<String>& SHOUTS();
    // Z. 318: `HP=HP-21+FNR(7)-RS+(RS=6)`.
    static constexpr Int BASE_DAMAGE = 21;
    static constexpr Int DAMAGE_ROLL_SPREAD = 7;
    // `RS=6` ist "MAG. RUESTUNG" (49247), derselbe Index wie
    // DungeonDoorService.MAGIC_ARMOR_ID.
    static constexpr Int MAGIC_ARMOR_INDEX = 6;
    // Z. 322 -> 13000, Z. 13025: `IFK=3THENPRINT"DER DÄMON"`, Z. 13026:
    // `" HAT" / "DICH GETÖTET."`.
    inline static const String DEATH_SOURCE_NAME = "DER DÄMON"_s;
    // Die zwei Klaenge des Ereignisses (data/audio/sound_effect_events.json).
    //
    // Z. 308 begleitet den Anflug der beiden Sprites (fallende Rampe 33->0),
    // Z. 317 den Einschlag, unmittelbar vor der Schadenszeile 318. Beide spielt
    // `SkullKeepArchdemonPicture` an ihrer Stelle der Bilderfolge (Nr. 507).
    inline static const String SOUND_ATTACKS = "skull_keep_archdemon_attacks"_s;
    inline static const String SOUND_HITS = "skull_keep_archdemon_hits"_s;

    static bool should_trigger(Int tile, Vector2i position);
    static String pick_shout(Ref<RandomNumberGenerator> rng);
    static Int compute_damage(Int armor_index, Ref<RandomNumberGenerator> rng);
    static TypedArray<String> build_lines(String shout);
};

}  // namespace ddd
