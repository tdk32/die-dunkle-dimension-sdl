// Uebersetzt aus tests/test_skull_keep_combat_pictures.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/locations/skull_keep_combat_beat.h"
#include "game/locations/skull_keep_combat_playback.h"
#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_guardian.h"

namespace ddd {

// Nr. 508: Hieb, Parade, Treffer und Schritte des Waechterkampfs
// (`twnq` Z. 580-664, 1000-1236) erscheinen als Bilder nacheinander.
class TestSkullKeepCombatPictures : public McpTestSuite {
    DDD_CLASS(TestSkullKeepCombatPictures, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int attack, Int defense);
    Array _rng_for(Callable wanted);
    Array _pictures(TypedArray<Ref<SkullKeepCombatBeat>> beats);
    void test_a_guardian_hit_shows_strike_and_impact_on_the_player();
    void test_a_dying_golem_crumbles_on_its_field();
    void test_guardians_walk_one_after_the_other();
    void test_a_key_during_the_steps_ends_the_waiting();
};

String TestSkullKeepCombatPictures::suite_name() {
    return "skull_keep_combat_pictures"_s;
}

Ref<CharacterData> TestSkullKeepCombatPictures::_character(Int attack, Int defense) {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = attack;
    character->defense = defense;
    character->vitality = 500;
    character->vitality_max = 500;
    return character;
}

// Sucht einen Wuerfelsaat, bei der `wanted` eintritt.
Array TestSkullKeepCombatPictures::_rng_for(Callable wanted) {
    for (Int seed_value = 0; seed_value < 500; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Variant result = wanted.call(rng);
        if (result != nullptr) {
            return result.to<Array>();
        }
    }
    return Array();
}

Array TestSkullKeepCombatPictures::_pictures(TypedArray<Ref<SkullKeepCombatBeat>> beats) {
    Array shown;
    for (Ref<SkullKeepCombatBeat> beat : beats) {
        if (beat->tile != SkullKeepCombatBeat::TILE_NONE) {
            shown.append(array({beat->tile, beat->color_index, beat->offset}));
        }
    }
    return shown;
}

// Z. 1200 `POKE51287,7:POKE892,87`, Z. 1220 `POKE51222,10:POKE892,22`: beide
// Zeichen auf dem Feld der Figur, danach steht der Schaden im Statusfeld.
void TestSkullKeepCombatPictures::test_a_guardian_hit_shows_strike_and_impact_on_the_player() {
    TypedArray<Ref<SkullKeepGuardian>> group =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::RIGHT)});
    Array turn = _rng_for(lambda(this, [=, this](Ref<RandomNumberGenerator> rng) mutable -> Variant {
        Dictionary one = SkullKeepCombatService::resolve_guardian_turn(
            group, _character(10, 0), rng, lambda(this, [=, this](Vector2i _o) mutable -> bool { return true; }));
        return to_int(one["damage"_s]) > 0 ? Variant(array({one})) : Variant(Variant());
    }));
    TypedArray<Ref<SkullKeepCombatBeat>> beats = turn[0]["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>();
    assert_eq(
        _pictures(beats),
        array(
            {array({SkullKeepCombatBeat::TILE_STRIKE, 7, Vector2i::ZERO}), array({SkullKeepCombatBeat::TILE_IMPACT, 10, Vector2i::ZERO}),
             array({SkullKeepCombatBeat::TILE_IMPACT, 10, Vector2i::ZERO})}));
    assert_eq(beats.back()->vitality, 500 - to_int(turn[0]["damage"_s]));
    assert_eq(beats[0]->visible_offsets, array_of<Vector2i>({Vector2i::RIGHT}), "der Golem steht daneben"_s);
}

// Z. 662 `POKEH,98`: der Golem zerfaellt auf seinem Feld, erst danach ist es
// leer.
void TestSkullKeepCombatPictures::test_a_dying_golem_crumbles_on_its_field() {
    TypedArray<Ref<SkullKeepGuardian>> group;
    Array found = _rng_for(lambda(this, [=, this](Ref<RandomNumberGenerator> rng) mutable -> Variant {
        group.assign(array({SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::UP)}));
        group[0]->hit_points = 1;
        Dictionary one = SkullKeepCombatService::resolve_attack(group[0], _character(18, 0), rng, group);
        return one["outcome"_s] == "hit"_s ? Variant(array({one})) : Variant(Variant());
    }));
    TypedArray<Ref<SkullKeepCombatBeat>> beats = found[0]["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>();
    Array pictures = _pictures(beats);
    assert_eq(pictures[0], array({SkullKeepCombatBeat::TILE_IMPACT, 10, Vector2i::UP}));
    assert_eq(pictures[1], array({SkullKeepCombatBeat::TILE_CRUMBLE, SkullKeepCombatBeat::COLOR_KEEP, Vector2i::UP}));
    assert_eq(beats[-2]->visible_offsets.size(), 1, "GETOETET! steht noch neben dem Golem"_s);
    assert_eq(beats.back()->visible_offsets.size(), 0);
}

// Z. 1120-1122: jeder Waechter geht einzeln, mit eigenem Bild und Klang.
void TestSkullKeepCombatPictures::test_guardians_walk_one_after_the_other() {
    TypedArray<Ref<SkullKeepGuardian>> group = array_of<Ref<SkullKeepGuardian>>(
        {SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i(3, 0)),
         SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i(-4, 0))});
    Dictionary turn = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = group;
        const Ref<CharacterData> part2 = _character(10, 0);
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return SkullKeepCombatService::resolve_guardian_turn(
            part1, part2, part3, lambda(this, [=, this](Vector2i _o) mutable -> bool { return true; }));
    }();
    TypedArray<Ref<SkullKeepCombatBeat>> beats = turn["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>();
    assert_eq(beats.size(), 2);
    assert_eq(beats[0]->visible_offsets, array_of<Vector2i>({Vector2i(2, 0), Vector2i(-4, 0)}));
    assert_eq(beats[1]->visible_offsets, array_of<Vector2i>({Vector2i(2, 0), Vector2i(-3, 0)}));
}

// Z. 1000 leert den Puffer nur VOR dem Waechterzug: eine Taste waehrend der
// Schritte gilt sofort danach, und sie wartet nicht auf die restlichen.
void TestSkullKeepCombatPictures::test_a_key_during_the_steps_ends_the_waiting() {
    Ref<SkullKeepCombatPlayback> playback = make<SkullKeepCombatPlayback>();
    TypedArray<Ref<SkullKeepCombatBeat>> beats;
    for (Int i = 0; i < 3; ++i) {
        Ref<SkullKeepCombatBeat> beat = SkullKeepCombatBeat::pause(TypedArray<Ref<SkullKeepGuardian>>(), 5.0);
        beat->is_step = true;
        beats.append(beat);
    }
    Array shown = array({0});
    Ref<InputEventKey> key = make<InputEventKey>();
    key->keycode = KEY_A;
    key->pressed = true;
    playback->play(beats, lambda(this, [=, this](Ref<SkullKeepCombatBeat> _beat) mutable -> void {
                       shown.set(0, shown[0] + 1);
                       playback->hold_key(key);
                   }));
    assert_eq(shown[0], 1);
    assert_true(!playback->is_running);
    assert_eq(playback->take_held_key(), key);
    assert_true(playback->take_held_key() == nullptr, "nur einmal"_s);
    playback->free();
}

static const ClassBinder<TestSkullKeepCombatPictures> binder_TestSkullKeepCombatPictures(
    "TestSkullKeepCombatPictures", "res://tests/test_skull_keep_combat_pictures.gd", [](ClassInfo& c) {
        c.test(
            "test_a_guardian_hit_shows_strike_and_impact_on_the_player",
            &TestSkullKeepCombatPictures::test_a_guardian_hit_shows_strike_and_impact_on_the_player);
        c.test("test_a_dying_golem_crumbles_on_its_field", &TestSkullKeepCombatPictures::test_a_dying_golem_crumbles_on_its_field);
        c.test("test_guardians_walk_one_after_the_other", &TestSkullKeepCombatPictures::test_guardians_walk_one_after_the_other);
        c.test("test_a_key_during_the_steps_ends_the_waiting", &TestSkullKeepCombatPictures::test_a_key_during_the_steps_ends_the_waiting);
    });

}  // namespace ddd
