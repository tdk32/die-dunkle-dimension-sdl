// Uebersetzt aus scripts/fire_castle/lava_hazard_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LavaHazardResult;

// Lava in Burg Fulgar (ddd.twno.prg Z. 102, 6200-6240, 6300-6324).
//
// Reine Regel-/Textlogik ohne Godot-Knoten: der Controller uebergibt den
// Kachelwert unter dem Spieler, den Feuerring-Zustand, die Vitalitaet und
// die zuletzt gedrueckte Richtung und bekommt ein LavaHazardResult zurueck.
//
// Zwei Eigenheiten des Originals, die hier bewusst 1:1 abgebildet sind:
//
// 1. **Man kann an dieser Lava nicht sterben.** Faellt die Vitalitaet auf 0,
//    zeigt Z. 6300 zuerst den vollen Todesbildschirm -- und Z. 6320 setzt
//    danach `POKE49230,30`. Der regulaere Todesablauf (DeathService) wird
//    hier also NICHT ausgeloest.
// 2. **Zurueckgeschoben wird nur, wenn die letzte Taste eine Richtung war**
//    (Z. 6230-6236 pruefen `U$` gegen die vier Richtungszeichen). Wer auf
//    Lava die Leertaste drueckt, nimmt Schaden und bleibt stehen.
class LavaHazardService : public RefCounted {
    DDD_CLASS(LavaHazardService, RefCounted)
public:
    // Z. 102: nur Kachelwert 10 loest aus.
    static constexpr Int LAVA_TILE_VALUE = 10;
    // Z. 6210: `HP=HP-30`.
    static constexpr Int DAMAGE_PER_CYCLE = 30;
    // Z. 6320: `POKE49230,30`.
    static constexpr Int RESCUE_VITALITY = 30;
    // Farbrollen der Originaltexte; der Controller bildet sie auf die
    // IngameScreen-Farben ab (Steuerbytes {96}=hellrot, {9E}=gelb).
    inline static const String LINE_ROLE_BURN = "burn"_s;
    inline static const String LINE_ROLE_DEATH = "death"_s;
    // Nr. 341: Ober- und Unterkante des Todesrahmens, weiss (`{05}`).
    inline static const String LINE_ROLE_DEATH_FRAME = "death_frame"_s;
    inline static const String LINE_ROLE_TWIST = "twist"_s;
    inline static const String LINE_ROLE_RESCUE = "rescue"_s;
    // Abweichung Nr. 330: eine Leerzeile -- zwei `SYS5681` ohne `PRINT`
    // dazwischen.
    inline static const String LINE_ROLE_BLANK = "blank"_s;
    // Z. 6200, hellrot.
    static const TypedArray<String>& BURN_LINES();
    // Abweichung Nr. 341: der Todesrahmen aus Z. 6300-6302, drei Zeilen zu je
    // 16 Zeichen -- die volle Fensterbreite, jede nach einem eigenen `SYS5681`,
    // ohne Leerzeile dazwischen:
    //
    //   Z. 6300 `{05}{B0}{C0}x14{AE}`        weiss
    //   Z. 6302 `# {9E}DU BIST TOT! {05}#`   Rahmen weiss, Text gelb
    //   Z. 6302 `{05}{AD}{C0}x14{BD}`        weiss
    //
    // Bildschirmcode 112/64/110/109/125/35 sind im Feuerburg-Zeichensatz
    // `ddd.chro.prg` verzierte Ecken, doppelte Waagerechte und doppelte
    // Senkrechte -- byteidentisch mit `ddd.chra.prg`, aus dem der
    // Ingame-Bitmapfont stammt; dort auf die Kastenzeichen ╔ ═ ╗ ╚ ╝ ║
    // gemappt (tools/extract_ingame_font.py). Bis Nr. 341 stand die Zeile
    // ungerahmt.
    inline static const String DEATH_FRAME_TOP = "╔══════════════╗"_s;
    static const TypedArray<String>& DEATH_LINES();
    inline static const String DEATH_FRAME_BOTTOM = "╚══════════════╝"_s;
    // Z. 6302: `{9E}` schaltet hinter `# ` auf Gelb, `{05}` vor dem
    // schliessenden `#` zurueck auf Weiss.
    static constexpr Int DEATH_TEXT_INSET_START = 2;
    static constexpr Int DEATH_TEXT_INSET_END = 14;
    // Z. 6310-6312, gelb.
    static const TypedArray<String>& TWIST_LINES();
    // Z. 6322, hellrot.
    static const TypedArray<String>& RESCUE_LINES();

    Ref<LavaHazardResult> evaluate(Int tile_value, bool has_fire_ring, Int vitality_before, Vector2i position, Vector2i last_direction);
    void _append_blank(Ref<LavaHazardResult> result);
    void _append_death_frame(Ref<LavaHazardResult> result);
    void _append_lines(Ref<LavaHazardResult> result, Array lines, String role);
};

}  // namespace ddd
