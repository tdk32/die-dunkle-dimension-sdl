// Uebersetzt aus tests/test_player_down_graphic.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Abweichung Nr. 285 — Kachel 26, die liegende Spielfigur.
//
// `twna` schreibt sie an drei Stellen, und sie ist an allen dreien der
// **Inhalt der Spielerzelle**, nicht ein Geländemarker:
//
//   194 PRINT"GETROFFEN!{9D}";:…:IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530
//   198 PRINT"BETÄUBT!{13}":POKEP,26:SYS4361:POKE49279,FNR(6)+1:…:GOTO217
//   260 IFHP<1THENHP=0:POKE892,26:SYS4361:GOTO530
//
// Die Gegenstücke stehen daneben: `27` ist die **stehende** Figur.
//
//    69 P=832+11*Y+X:Q=PEEK(P):POKEP,27:SYS4361:…      Kampfbeginn
//    72 IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO153
//    73 PRINT"{05}@{C7}{9D}";:Z=0:POKEP,27:SYS4361      Zugkopf
//
// **Die Reihenfolge von Z. 72/73 ist der Kern.** Kachel 26 ist KEINE
// Ableitung aus „betäubt": Z. 69 setzt 27 bedingungslos, Z. 72 springt bei
// Betäubung weg, BEVOR Z. 73 sie neu setzt. Wer betäubt in einen Kampf geht,
// steht also — 26 entsteht nur dort, wo die Betäubung EINSCHLÄGT.
//
// Der zweite, unabhängige Beleg steht in der Bahnschleife des Gegners:
//
//   180 HQ=PEEK(H):POKEH,Z:SYS4361:IFHQ=27ORHQ=26GOTO183
//
// Ein Geschoss trifft den Spieler auf 27 **und** auf 26 — 26 ist die Figur,
// kein Bodenbelag.
//
// **Der Befund vom 2026-09-08 war in zwei Punkten falsch notiert** und ist
// hier berichtigt:
//
// * „Kachel 26 steht in keinem der beiden Atlanten." Für den Kampf stimmt das
//   nicht: sie steht als `player_down` in
//   `assets/combat/actors/combat_actors.json` (Grafik-ID 26, Zeichen 157-160,
//   Farbe 1), und `CombatActorCatalog.get_player_actor(is_down)` wählt sie
//   bereits aus. **Nur rief niemand die Methode mit `true`.**
// * Der Bau gehört nicht in `COMBAT_TILE_IDS`/`MARKER_TILE_IDS`. 26 liegt
//   neben 27-31, den Spielerfiguren — also in
//   `tools/extract_world_actor_tiles.py::ACTOR_TILE_IDS`.
//
// Die Farbe: die Tabelle in `ddd.code.prg` gibt 26 die **Farbe 1** (weiss),
// dieselbe wie 27. Erst `Z. 530 POKE51226,15` färbt sie für den
// Todesbildschirm hellgrau um. Betäubt liegt die Figur also weiss.
class TestPlayerDownGraphic : public McpTestSuite {
    DDD_CLASS(TestPlayerDownGraphic, McpTestSuite)
public:
    static constexpr Int PLAYER_STANDING_GRAPHIC_ID = 27;
    static constexpr Int PLAYER_DOWN_GRAPHIC_ID = 26;

    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<WorldEncounterData> _encounter();
    Ref<CombatState> _combat(Int seed_value, Ref<CharacterData> character);
    void test_the_atlas_carries_both_player_graphics();
    void test_the_stun_lays_the_figure_down();
    void test_the_stun_spell_lays_the_figure_down_too();
    void test_the_turn_head_does_not_raise_a_stunned_figure();
    void test_the_turn_head_raises_the_figure_again();
    void test_entering_a_combat_while_stunned_shows_the_standing_figure();
    void test_the_lethal_hit_lays_the_figure_down();
    void test_the_world_actor_atlas_carries_the_fallen_player();
    void test_the_existing_actor_columns_did_not_move();
    void test_the_down_graphic_is_actually_requested();
};

String TestPlayerDownGraphic::suite_name() {
    return "player_down_graphic"_s;
}

Ref<CharacterData> TestPlayerDownGraphic::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->attack = 20;
    character->defense = 0;
    character->strength = 10;
    character->intelligence = 0;
    character->dexterity = 0;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestPlayerDownGraphic::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("player_down"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestPlayerDownGraphic::_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_encounter(), rng);
    combat->character = character;
    return combat;
}

// Die Grafik selbst — ohne sie ist alles Weitere gegenstandslos.
void TestPlayerDownGraphic::test_the_atlas_carries_both_player_graphics() {
    Dictionary standing = CombatActorCatalog::get_player_actor(false);
    Dictionary down = CombatActorCatalog::get_player_actor(true);
    assert_eq(to_int(standing.get("original_graphic_id"_s, -1)), PLAYER_STANDING_GRAPHIC_ID, "Z. 69/73 `POKEP,27`: die stehende Figur"_s);
    assert_eq(to_int(down.get("original_graphic_id"_s, -1)), PLAYER_DOWN_GRAPHIC_ID, "Z. 194/198/260 `POKE...,26`: die liegende Figur"_s);
    assert_eq(
        to_int(down.get("foreground_color_index"_s, -1)), 1, "die Farbtabelle gibt Kachel 26 die Farbe 1; die 15 setzt erst Z. 530"_s);
    assert_eq(
        to_int(down.get("character_indices"_s, Dictionary()).to<Dictionary>().get("top_left"_s, -1)), 157,
        "ddd.code.prg $C900+26 = 157 (Zeichen 157-160)"_s);
}

// **Der eigentliche Befund**: schlägt die Betäubung ein, liegt die Figur.
void TestPlayerDownGraphic::test_the_stun_lays_the_figure_down() {
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character();
        Ref<CombatState> combat = _combat(seed_value, character);
        Ref<CombatActorState> enemy = combat->enemy_actors[0];
        // Z. 196 `J=PEEK(51200+Z):IFJ<>13ANDJ<>4GOTO217` -- nur die Gegner
        // mit Zusatzeffekt kommen ueberhaupt bis Z. 198.
        enemy->metadata.set("special_ability_id"_s, CombatState::ENEMY_HIT_SIDE_EFFECT_ABILITY_IDS()[0]);
        CombatStatusEffectService::apply_player_stun(character, 0);
        combat->_apply_enemy_hit_side_effect(enemy, CombatState::ENEMY_HIT_STUN_MARKER_COLOR);
        if (!character->stunned) {
            continue;
        }
        seen += 1;
        assert_eq(
            combat->player_actor->graphic_id, PLAYER_DOWN_GRAPHIC_ID,
            "Z. 198 setzt in DERSELBEN Zeile Zaehler und Kachel: POKEP,26 ... POKE49279,FNR(6)+1"_s);
        if (seen >= 5) {
            break;
        }
    }
    assert_true(seen > 0, "in 400 Wuerfen keine Betaeubung ausgeloest"_s);
}

// Z. 222 endet auf `GOTO198` — der Betäubungszauber ist dieselbe Zeile.
void TestPlayerDownGraphic::test_the_stun_spell_lays_the_figure_down_too() {
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character();
        Ref<CombatState> combat = _combat(seed_value, character);
        Ref<CombatActorState> enemy = combat->enemy_actors[0];
        enemy->magic_ai_type = "stun_caster"_s;
        CombatStatusEffectService::apply_player_stun(character, 0);
        combat->_try_enemy_spell_cast(enemy);
        if (!character->stunned) {
            continue;
        }
        seen += 1;
        assert_eq(
            combat->player_actor->graphic_id, PLAYER_DOWN_GRAPHIC_ID,
            "Z. 222 endet auf GOTO198 -- derselbe Zeilenrumpf, dieselbe Kachel"_s);
        if (seen >= 3) {
            break;
        }
    }
    assert_true(seen > 0, "in 400 Wuerfen kein Betaeubungszauber getroffen"_s);
}

// Z. 72 springt VOR Z. 73 weg: solange die Betäubung steht, bleibt sie
// liegen — der Zugkopf richtet sie nicht auf.
void TestPlayerDownGraphic::test_the_turn_head_does_not_raise_a_stunned_figure() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _combat(1, character);
    CombatStatusEffectService::apply_player_stun(character, 3);
    combat->player_actor->graphic_id = PLAYER_DOWN_GRAPHIC_ID;
    combat->phase = CombatState::Phase::PLAYER_TURN;
    combat->begin_player_turn();
    assert_eq(
        combat->player_actor->graphic_id, PLAYER_DOWN_GRAPHIC_ID, "Z. 72 IFPEEK(49279)THEN...GOTO153 -- Z. 73 wird gar nicht erreicht"_s);
}

// Und läuft sie ab, richtet genau dieser Zugkopf sie wieder auf.
void TestPlayerDownGraphic::test_the_turn_head_raises_the_figure_again() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _combat(1, character);
    CombatStatusEffectService::apply_player_stun(character, 0);
    combat->player_actor->graphic_id = PLAYER_DOWN_GRAPHIC_ID;
    combat->phase = CombatState::Phase::PLAYER_TURN;
    combat->begin_player_turn();
    assert_eq(
        combat->player_actor->graphic_id, PLAYER_STANDING_GRAPHIC_ID, "Z. 73 POKEP,27 -- der Zugkopf des NICHT betaeubten Spielers"_s);
}

// Die Feinheit, an der eine Ableitung aus `stunned` scheitern würde:
// Z. 69 setzt 27 bedingungslos, auch wenn die Betäubung noch steht.
void TestPlayerDownGraphic::test_entering_a_combat_while_stunned_shows_the_standing_figure() {
    Ref<CharacterData> character = _character();
    CombatStatusEffectService::apply_player_stun(character, 5);
    Ref<CombatState> combat = _combat(7, character);
    assert_true(character->stunned, "die Betaeubung soll noch stehen"_s);
    assert_eq(
        combat->player_actor->graphic_id, PLAYER_STANDING_GRAPHIC_ID,
        "Z. 69 POKEP,27 steht VOR Z. 72 und fragt nichts ab -- 26 ist keine Ableitung aus PEEK(49279)"_s);
}

// Z. 194: der tödliche Treffer legt die Figur, bevor Z. 530 übernimmt.
void TestPlayerDownGraphic::test_the_lethal_hit_lays_the_figure_down() {
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character();
        character->vitality = 1;
        Ref<CombatState> combat = _combat(seed_value, character);
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->_resolve_enemy_attack(combat->enemy_actors[0]);
        if (!combat->defeat) {
            continue;
        }
        seen += 1;
        assert_eq(combat->player_actor->graphic_id, PLAYER_DOWN_GRAPHIC_ID, "Z. 194 IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530"_s);
        if (seen >= 3) {
            break;
        }
    }
    assert_true(seen > 0, "in 400 Wuerfen kein toedlicher Treffer"_s);
}

// Z. 260 spielt auf der WELTKARTE, und dort fehlte die Grafik wirklich:
// der Akteuratlas führte nur 27-31.
void TestPlayerDownGraphic::test_the_world_actor_atlas_carries_the_fallen_player() {
    Dictionary data = MapTilesetBuilder::load_actor_tile_data();
    assert_true(!data.is_empty(), "world_actors_16x16.json nicht lesbar"_s);
    if (data.is_empty()) {
        return;
    }
    // JSON liefert Zahlen als float -- `[26.0].has(26)` ist falsch.
    TypedArray<Int> ids;
    for (Variant raw : each<Variant>(data.get("source_graphic_ids"_s, Array()))) {
        ids.append(to_int(raw));
    }
    assert_true(ids.has(PLAYER_DOWN_GRAPHIC_ID), "Z. 260 POKE892,26 braucht die Kachel auch auf der Weltkarte: %s"_s % str(ids));
    for (Int graphic_id : array_of<Int>({26, 27, 28, 29, 30, 31})) {
        assert_true(
            MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(graphic_id) >= 0, "Grafik-ID %d hat keine Atlasspalte"_s % graphic_id);
    }
}

// Und die bestehenden Spalten dürfen sich dabei NICHT verschoben haben —
// `ACTOR_TILE_IDS` ist anhängend gebaut.
void TestPlayerDownGraphic::test_the_existing_actor_columns_did_not_move() {
    for (Int atlas_x = 0; atlas_x < 5; ++atlas_x) {
        assert_eq(
            MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(27 + atlas_x), atlas_x,
            "Grafik %d lag vor Nr. 285 auf Spalte %d"_s % array({27 + atlas_x, atlas_x}));
    }
    assert_eq(
        MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(PLAYER_DOWN_GRAPHIC_ID), 5,
        "26 gehoert ANS ENDE der Liste, damit 27-31 stehen bleiben"_s);
}

// Das Prüfmaß auf die QUELLE: `get_player_actor(true)` war zwei Sitzungen
// lang ein toter Schalter. Genau das darf nicht zurückkommen.
void TestPlayerDownGraphic::test_the_down_graphic_is_actually_requested() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/combat/combat_state.gd"_s, FileAccess::READ);
    assert_true(file != nullptr, "combat_state.gd nicht lesbar"_s);
    if (file == nullptr) {
        return;
    }
    String source = file->get_as_text();
    file->close();
    assert_true(
        source.contains("get_player_actor(true)"_s),
        "CombatActorCatalog.get_player_actor(true) wird nirgends gerufen -- die Grafik lag im Atlas und blieb ungenutzt (Nr. 285)"_s);
}

static const ClassBinder<TestPlayerDownGraphic> binder_TestPlayerDownGraphic(
    "TestPlayerDownGraphic", "res://tests/test_player_down_graphic.gd", [](ClassInfo& c) {
        c.test("test_the_atlas_carries_both_player_graphics", &TestPlayerDownGraphic::test_the_atlas_carries_both_player_graphics);
        c.test("test_the_stun_lays_the_figure_down", &TestPlayerDownGraphic::test_the_stun_lays_the_figure_down);
        c.test("test_the_stun_spell_lays_the_figure_down_too", &TestPlayerDownGraphic::test_the_stun_spell_lays_the_figure_down_too);
        c.test(
            "test_the_turn_head_does_not_raise_a_stunned_figure",
            &TestPlayerDownGraphic::test_the_turn_head_does_not_raise_a_stunned_figure);
        c.test("test_the_turn_head_raises_the_figure_again", &TestPlayerDownGraphic::test_the_turn_head_raises_the_figure_again);
        c.test(
            "test_entering_a_combat_while_stunned_shows_the_standing_figure",
            &TestPlayerDownGraphic::test_entering_a_combat_while_stunned_shows_the_standing_figure);
        c.test("test_the_lethal_hit_lays_the_figure_down", &TestPlayerDownGraphic::test_the_lethal_hit_lays_the_figure_down);
        c.test(
            "test_the_world_actor_atlas_carries_the_fallen_player",
            &TestPlayerDownGraphic::test_the_world_actor_atlas_carries_the_fallen_player);
        c.test("test_the_existing_actor_columns_did_not_move", &TestPlayerDownGraphic::test_the_existing_actor_columns_did_not_move);
        c.test("test_the_down_graphic_is_actually_requested", &TestPlayerDownGraphic::test_the_down_graphic_is_actually_requested);
    });

}  // namespace ddd
