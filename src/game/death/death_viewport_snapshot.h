// Uebersetzt aus scripts/death/death_viewport_snapshot.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Abweichung Nr. 290 -- der Kartenausschnitt, den das Original beim Tod
// STEHEN LAESST.
//
// `twna` wechselt beim Tod den Bildschirm gar nicht. Z. 530 ist reine
// Textausgabe ins Meldungsfenster (Nr. 289), und davor steht genau ein
// Bildbefehl:
//
//   194 …IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530   Kampftod
//   260 IFHP<1THENHP=0:POKE892,26:SYS4361:GOTO530      Gift-/Hungertod
//   530 POKE51226,15:SYS4361:POKE49230,0:GOSUB466:…    Umfaerben + neu zeichnen
//   534 …POKE198,0:WAIT198,1:POKE2,17:GOTO402          erst hier weiter
//
// `POKE51226,15` ist `$C800 + 26` -- die gemeinsame Kachelfarbtabelle, nicht
// eine VIC-Adresse (siehe docs/death_and_game_over_original_analysis.md).
// Kachel 26 ist die liegende Spielfigur (Nr. 285). Der Todesbildschirm faerbt
// sie auf **15 (hellgrau)** um und zeichnet den Ausschnitt mit `SYS4361` neu:
// der Spieler sieht seine eigene Leiche grau auf dem Feld liegen, auf dem er
// gestorben ist, bis Z. 534 eine Taste bekommt. Erst Phase 2 (`twnr`) ersetzt
// den Ausschnitt durch den Totenkopf.
//
// Der Port kann den Ausschnitt nicht stehen lassen -- `DeathFlowController`
// baut die ganze Szene ab. Diese Klasse ist der Ersatz dafuer: sie zieht
// einen Zellabzug aller `TileMapLayer` des Kartenbereichs, BEVOR die Szene
// faellt, und `rebuild_into()` setzt ihn in der Todesszene wieder.
//
// Bewusst generisch ueber die Knoten statt ueber die Spiellogik: der Abzug
// kennt weder Weltkarte noch Kampffeld, sondern nur `tile_set` + belegte
// Zellen. Damit gilt derselbe Weg fuer beide Todesorte (Z. 194 im Kampf,
// Z. 260 auf der Karte) und es gibt keine zweite, abweichende Zeichenroutine
// -- die Fehlerklasse aus
// [[feedback_two_implementations_of_one_original_rule_drift_apart]].
class DeathViewportSnapshot : public RefCounted {
    DDD_CLASS(DeathViewportSnapshot, RefCounted)
public:
    // Der Kartenbereich innerhalb einer Spielszene (siehe ingame_screen.tscn).
    inline static const String CONTAINER_PATH = "IngameScreen/ContentRoot/GameViewportContainer"_s;
    // `POKE51226,15` -- Farbe 15 der Palette (hellgrau). Die Leichenkachel ist
    // in BEIDEN Atlanten rein weiss (`foreground_color_index: 1` in
    // world_actors_16x16.json und combat_actors.json), eine Modulation trifft
    // deshalb exakt den Registerwert und nicht bloss ungefaehr.
    static constexpr Int CORPSE_COLOR_INDEX = 15;
    // Name der Ebene, die rebuild_into() fuer die umgefaerbte Leiche anlegt.
    inline static const String CORPSE_LAYER_NAME = "DeathCorpseLayer"_s;

    // Je Ebene: `{name, tile_set, position, z_index, texture_filter, modulate,
    // cells}`; `cells` ist ein Array aus `{coords, source_id, atlas_coords,
    // alternative_tile}`.
    TypedArray<Dictionary> layers;
    // Nr. 502: die Hoehlen haben keine Kacheln, sondern gemalte Bilder (Ansicht,
    // Gegner). Je Bild: `{texture, position, scale, modulate}`. Dazu die Texte im
    // Rahmen, die das Original ebenfalls stehen laesst.
    TypedArray<Dictionary> pictures;
    String map_name;
    String compass;
    // Ebene und Zelle der Leiche (Kachel 26). Leer, wenn der Todespfad keine
    // legt -- Z. 285 (Lava) springt ohne `POKE…,26` direkt zu Z. 530, dort bleibt
    // der Ereignismarker liegen.
    String corpse_layer_name;
    Vector2i corpse_cell = Vector2i::ZERO;
    bool has_corpse = false;

    bool is_empty();
    Int cell_count();
    static Ref<DeathViewportSnapshot> capture_from_scene(Ref<Node> scene, Dictionary corpse = Dictionary());
    static Ref<DeathViewportSnapshot> capture_from_container(Ref<Node> container, Dictionary corpse = Dictionary());
    Int rebuild_into(Ref<Node> container);
    Ref<TextureRect> _build_picture(Dictionary picture);
    void _build_corpse_layer(Ref<Node> container, Dictionary layer_data, Dictionary cell);
};

}  // namespace ddd
