#include "game/locations/skull_keep_combat_service.h"

#include "game/character/character_data.h"
#include "game/locations/skull_keep_combat_beat.h"
#include "game/locations/skull_keep_guardian.h"

namespace ddd {

const TypedArray<String>& SkullKeepCombatService::PHANTOM_ANNOUNCEMENT() {
    static const TypedArray<String> value = array_of<String>({"DU BIST VON"_s, "UNSICHTBAREN"_s, "PHANTOMEN"_s, "UMSTELLT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCombatService::GOLEM_ANNOUNCEMENT() {
    static const TypedArray<String> value =
        array_of<String>({"DIE MAGIE DES"_s, "ERZDÄMONS LÄSST"_s, "STEINERNE GOLEMS"_s, "AUS DEM BODEN"_s, "WACHSEN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCombatService::AMBUSH_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU WIRST"_s, "ANGEGRIFFEN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCombatService::WEAPON_TOO_WEAK_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"MIT DIESER WAFFE"_s, "KANNST DU HIER"_s, "KEINEN SCHADEN"_s, "ANRICHTEN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCombatService::MAGIC_ABSORBED_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER ERZDÄMON"_s, "ABSORBIERT ALLE"_s, "MAGIE!"_s});
    return value;
}

const TypedArray<Dictionary>& SkullKeepCombatService::CONDITION_LINES() {
    static const TypedArray<Dictionary> value = array_of<Dictionary>(
        {dict({{"threshold"_s, 24}, {"text"_s, "KAUM ANGEKRATZT"_s}}), dict({{"threshold"_s, 18}, {"text"_s, "LEICHT VERLETZT"_s}}),
         dict({{"threshold"_s, 12}, {"text"_s, "VERWUNDET"_s}}), dict({{"threshold"_s, 6}, {"text"_s, "SCHWER VERLETZT"_s}})});
    return value;
}

const TypedArray<String>& SkullKeepCombatService::DEATH_SOURCE_NAMES() {
    static const TypedArray<String> value = array_of<String>({"EIN PHANTOM"_s, "EIN GOLEM"_s});
    return value;
}

// `FNR(X)` = 1..X.
Int SkullKeepCombatService::_roll(Ref<RandomNumberGenerator> rng, Int sides) {
    return rng->randi_range(1, sides);
}

// Z. 102: ein Wurf je Zug, nur auf Gangkacheln.
bool SkullKeepCombatService::should_ambush(Int tile_id, Ref<RandomNumberGenerator> rng) {
    if (tile_id != CORRIDOR_TILE) {
        return false;
    }
    return _roll(rng, AMBUSH_DENOMINATOR) == AMBUSH_HIT_VALUE;
}

// Z. 410-424: Typ, Gruppengroesse und Startfelder auswuerfeln.
// `is_corridor` beantwortet fuer einen Versatz, ob dort eine Gangkachel
// liegt -- so bleibt der Service frei von Kartenkenntnis.
TypedArray<Ref<SkullKeepGuardian>> SkullKeepCombatService::spawn_group(Ref<RandomNumberGenerator> rng, Callable is_corridor) {
    TypedArray<Ref<SkullKeepGuardian>> guardians;
    // Z. 410: `MA=FNR(2)-1`.
    Int kind = _roll(rng, 2) - 1;
    // Z. 420: `MN=FNR(8)+2`.
    Int count = _roll(rng, GROUP_SIZE_SPREAD) + GROUP_SIZE_OFFSET;
    for (Int index = 0, index_end = count; index < index_end; ++index) {
        Vector2i offset = Vector2i::ZERO;
        bool found = false;
        for (Int attempt = 0; attempt < MAX_SPAWN_ATTEMPTS; ++attempt) {
            offset = [&] {
                const Int part1 = _roll(rng, SPAWN_SPREAD) + SPAWN_OFFSET;
                const Int part2 = _roll(rng, SPAWN_SPREAD) + SPAWN_OFFSET;
                return Vector2i(part1, part2);
            }();
            // Z. 422 prueft `PEEK(J)<>11` NACH `POKEJ,40` der Vorgaenger: ein
            // schon besetztes Feld wird neu gewuerfelt (Nr. 395).
            if (guardian_at(guardians, offset) == nullptr && is_corridor.is_valid() && truthy(is_corridor.call(offset))) {
                found = true;
                break;
            }
        }
        if (found) {
            guardians.append(SkullKeepGuardian::create(kind, offset));
        }
    }
    return guardians;
}

// Z. 412-416: die Ansage haengt am Typ, nicht am einzelnen Waechter.
Array SkullKeepCombatService::announcement_lines(Int kind) {
    return kind == SkullKeepGuardian::Kind::GOLEM ? GOLEM_ANNOUNCEMENT() : PHANTOM_ANNOUNCEMENT();
}

// Z. 600: ohne Waffe ab Index 18 richtet der Spieler hier nichts aus.
bool SkullKeepCombatService::can_attack(Ref<CharacterData> character) {
    return character != nullptr && character->equipped_weapon_id >= MINIMUM_WEAPON_INDEX;
}

// Z. 622-655: die vollstaendige Trefferkette gegen einen Waechter.
// Rueckgabe: {"outcome": String, "lines": Array[String], "damage": int,
//             "sound_event_ids": Array[String], "beats": Array[SkullKeepCombatBeat]}
// outcome ist "missed", "parried" oder "hit".
//
// `sound_event_ids` sind die Klaenge NACH dem Hieb, in der Reihenfolge des
// Originals. "VERFEHLT!" (Z. 623) hat keinen eigenen -- dort bleibt es beim
// Hieb aus Z. 580.
Dictionary SkullKeepCombatService::resolve_attack(
    Ref<SkullKeepGuardian> guardian, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng,
    TypedArray<Ref<SkullKeepGuardian>> group) {
    TypedArray<Ref<SkullKeepCombatBeat>> beats;
    Vector2i here = guardian->offset;
    // Z. 622: `K=FNR(20):IFK<3GOTO630` -- 1 und 2 treffen ohne weitere Probe.
    Int k = _roll(rng, 20);
    if (k >= 3) {
        // Z. 623: `IFAT<KTHEN ... VERFEHLT!`.
        if (character->attack < k) {
            beats.append(SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::MISS_PAUSE_SECONDS));
            beats.append(SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::MISS_PAUSE_SECONDS)->say(array_of<String>({MISSED_LINE})));
            return _attack_result("missed"_s, beats, 0);
        }
        // Z. 624: `IF10+4*MA>FNR(20)GOTO630` -- sonst Parade. Golems sind
        // damit LEICHTER zu treffen als Phantome.
        if (!(10 + 4 * guardian->kind > _roll(rng, 20))) {
            beats.append(SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::RESULT_PAUSE_SECONDS));
            // Z. 626/627: der Paradeklang steht VOR "PARIERT!".
            beats.append(
                SkullKeepCombatBeat::marker(
                    group, here, SkullKeepCombatBeat::TILE_IMPACT, SkullKeepCombatBeat::COLOR_PARRY, SOUND_MONSTER_PARRIES,
                    SkullKeepCombatBeat::MONSTER_PARRIES_SECONDS));
            beats.append(SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::MISS_PAUSE_SECONDS)->say(array_of<String>({PARRIED_LINE})));
            return _attack_result("parried"_s, beats, 0);
        }
    }
    // Z. 630/632: der Trefferklang steht vor der Meldung und faellt bei JEDEM
    // Treffer an, nicht nur bei den beiden Sondermeldungen.
    beats.append(SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::RESULT_PAUSE_SECONDS));
    Ref<SkullKeepCombatBeat> impact = SkullKeepCombatBeat::marker(
        group, here, SkullKeepCombatBeat::TILE_IMPACT, SkullKeepCombatBeat::COLOR_HIT, SOUND_PLAYER_HITS,
        SkullKeepCombatBeat::PLAYER_HITS_SECONDS);
    beats.append(impact);
    // Z. 632-633.
    if (k == 1) {
        impact->say(array_of<String>({LUCKY_HIT_LINE}));
    } else if (k == 2) {
        impact->say(array_of<String>({GOOD_HIT_LINE}));
    }
    // Z. 640: `J=FNR(7)+9:IFK>1THENJ=J-2-2*MA`.
    Int damage = _roll(rng, 7) + 9;
    if (k > 1) {
        damage -= 2 + 2 * guardian->kind;
    }
    damage = maxi(damage, 0);
    // Z. 644-655: der Waechter steht noch da, waehrend sein Zustand erscheint.
    Ref<SkullKeepCombatBeat> condition = SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::CONDITION_SECONDS);
    beats.append(condition);
    // Z. 642.
    guardian->hit_points = maxi(guardian->hit_points - damage, 0);
    condition->say(array_of<String>({"%s IST"_s % guardian->display_name(), condition_line(guardian)}));
    // Z. 660-662: nur der GOLEM zerfaellt hoerbar. Z. 660 `IFMA=.GOTO664`
    // schickt das PHANTOM stumm weiter -- und der Klang steht NACH
    // "GETOETET!" (Z. 646), nicht davor.
    if (!guardian->is_alive() && guardian->kind == SkullKeepGuardian::Kind::GOLEM) {
        beats.append(
            SkullKeepCombatBeat::marker(
                group, here, SkullKeepCombatBeat::TILE_CRUMBLE, SkullKeepCombatBeat::COLOR_KEEP, SOUND_GOLEM_CRUMBLES,
                SkullKeepCombatBeat::CRUMBLE_SECONDS));
    }
    return _attack_result("hit"_s, beats, damage);
}

Dictionary SkullKeepCombatService::_attack_result(String outcome, TypedArray<Ref<SkullKeepCombatBeat>> beats, Int damage) {
    return dict(
        {{"outcome"_s, outcome},
         {"damage"_s, damage},
         {"beats"_s, beats},
         {"lines"_s, SkullKeepCombatBeat::all_lines(beats)},
         {"sound_event_ids"_s, SkullKeepCombatBeat::all_sounds(beats)}});
}

// Z. 646-655.
String SkullKeepCombatService::condition_line(Ref<SkullKeepGuardian> guardian) {
    double normalized = guardian->normalized_hit_points();
    if (normalized == 0.0) {
        return KILLED_LINE;
    }
    for (Dictionary entry : CONDITION_LINES()) {
        if (normalized > to_int(entry["threshold"_s])) {
            return to_string(entry["text"_s]);
        }
    }
    return NEARLY_DEAD_LINE;
}

// Z. 530-564: der Spieler bleibt ortsfest, alle lebenden Waechter wandern
// entgegen der Laufrichtung. Genau daraus entsteht der im Loesungsheft
// beschriebene "mitscrollende Bildschirm" -- und weil dabei nie ein
// Kartenrand erreicht wird, gibt es keine Flucht.
void SkullKeepCombatService::shift_guardians(TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i direction) {
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        if (guardian->is_alive()) {
            guardian->offset -= direction;
        }
    }
}

// Der Waechter auf einem bestimmten Versatz, sofern er noch lebt.
Ref<SkullKeepGuardian> SkullKeepCombatService::guardian_at(TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i offset) {
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        if (guardian->is_alive() && guardian->offset == offset) {
            return guardian;
        }
    }
    return nullptr;
}

// Z. 13110: `L=8+MA*2` -- 8 Punkte je Phantom, 10 je Golem.
Int SkullKeepCombatService::experience_for(Int kind) {
    return 8 + 2 * kind;
}

// Z. 424 + 426-428: gezeichnet wird immer Kachel 40, aber die Golem-Grafik
// wird erst DANACH in den Zeichensatz kopiert -- Phantome behalten die
// Bodendarstellung und sind dadurch unsichtbar. Im Port heisst das: nur
// Golems bekommen eine eigene Kachel auf der Actor-Ebene.
bool SkullKeepCombatService::is_visible(Ref<SkullKeepGuardian> guardian) {
    return guardian->kind == SkullKeepGuardian::Kind::GOLEM;
}

// Der Gegenzug: jeder lebende Waechter zieht einmal (Z. 1000-1236).
//
// Das ist die zweite Haelfte des Kampfes -- ohne sie verfolgen die Waechter
// nicht, greifen nie an und der Spieler kann im Endgebiet nicht sterben.
// Ausgeloest wird sie von JEDER Spieleraktion: Z. 508/518/519/522/535/536/
// 571/607/612/623/627/650-655/664 enden alle auf `GOTO1000`, also auch
// "BLOCKIERT!", "WARTEN..." und der abgewiesene Zauber.
//
// `is_free` beantwortet fuer einen Versatz, ob dort ein freies Gangfeld
// liegt (Original: `PEEK(...)=11`, also weder Spieler noch ein anderer
// Waechter) -- so bleibt der Dienst frei von Kartenkenntnis.
//
// Rueckgabe: {"lines": Array[String], "sound_event_ids": Array[String],
//             "damage": int, "player_killed": bool, "killer_kind": int,
//             "victory": bool, "beats": Array[SkullKeepCombatBeat]}
Dictionary SkullKeepCombatService::resolve_guardian_turn(
    TypedArray<Ref<SkullKeepGuardian>> guardians, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Callable is_free) {
    TypedArray<Ref<SkullKeepCombatBeat>> beats;
    Int damage = 0;
    Int killer_kind = -1;
    // Z. 1000: `ZZ=1`, und Z. 1100 setzt es auf 0, sobald ein lebender
    // Waechter an die Reihe kommt. Ein Waechter, der in DIESEM Zug den
    // Spieler aus den Augen verliert (Z. 1130), verhindert den Sieg deshalb
    // noch -- gemeldet wird er erst im naechsten Zug.
    bool nobody_left = true;
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        if (!guardian->is_alive()) {
            continue;
        }
        nobody_left = false;
        // Z. 1100.
        if (absi(guardian->offset.x) < ATTACK_RANGE && absi(guardian->offset.y) < ATTACK_RANGE) {
            Dictionary attack = _resolve_guardian_attack(guardian, character, rng, guardians);
            beats.append_array(attack["beats"_s].to<TypedArray<Ref<SkullKeepCombatBeat>>>());
            damage += to_int(attack["damage"_s]);
            if (truthy(attack["player_killed"_s])) {
                killer_kind = guardian->kind;
                return _turn_result(beats, damage, killer_kind, false);
            }
            continue;
        }
        // Z. 1110-1122: einen Schritt auf den Spieler zu, notfalls ausweichen.
        if (_move_guardian(guardian, rng, is_free)) {
            Ref<SkullKeepCombatBeat> step = SkullKeepCombatBeat::pause(guardians, SkullKeepCombatBeat::STEP_SECONDS);
            step->sound = SOUND_MONSTER_STEPS;
            step->is_step = true;
            beats.append(step);
        }
        // Z. 1130: zu weit weg -- der Waechter verschwindet.
        if (absi(guardian->offset.x) > SIGHT_DISTANCE || absi(guardian->offset.y) > SIGHT_DISTANCE) {
            guardian->hit_points = 0;
        }
    }
    // Z. 1010: `IFZZTHEN ... SIEG`.
    return _turn_result(beats, damage, killer_kind, nobody_left);
}

Dictionary SkullKeepCombatService::_turn_result(TypedArray<Ref<SkullKeepCombatBeat>> beats, Int damage, Int killer_kind, bool victory) {
    return dict(
        {{"beats"_s, beats},
         {"damage"_s, damage},
         {"killer_kind"_s, killer_kind},
         {"victory"_s, victory},
         {"player_killed"_s, killer_kind >= 0},
         {"lines"_s, SkullKeepCombatBeat::all_lines(beats)},
         {"sound_event_ids"_s, SkullKeepCombatBeat::all_sounds(beats)}});
}

// Z. 1110-1122 samt Ausweichroutine. `true`, wenn sich der Waechter bewegt
// hat -- nur dann klingt Z. 1122.
bool SkullKeepCombatService::_move_guardian(Ref<SkullKeepGuardian> guardian, Ref<RandomNumberGenerator> rng, Callable is_free) {
    Vector2i offset = guardian->offset;
    // Z. 1110: `J=X(N)-SGN(X(N)):K=Y(N)-SGN(Y(N))`.
    Vector2i target = Vector2i(offset.x - signi(offset.x), offset.y - signi(offset.y));
    // Z. 1111-1114: diagonal, dann nur senkrecht, dann nur waagerecht.
    for (Vector2i candidate : array_of<Vector2i>({target, Vector2i(offset.x, target.y), Vector2i(target.x, offset.y)})) {
        if (candidate == offset) {
            continue;
        }
        if (truthy(is_free.call(candidate))) {
            guardian->offset = candidate;
            return true;
        }
    }
    // Z. 1116 -> 1300: vier Richtungen ab einer gewuerfelten, dann aufgeben.
    return _evade(guardian, rng, is_free);
}

// Z. 1300-1355. Die Reihenfolge ist Sued, West, Ost, Nord -- `ON I GOTO`
// faellt bei `I=5` in die Nordzeile durch, das ist der Ringschluss.
//
// Anders als der Verfolgungsschritt begrenzt jede Zeile den Versatz selbst
// auf +-4; ein Waechter weicht also nie aus dem Sichtfeld heraus.
bool SkullKeepCombatService::_evade(Ref<SkullKeepGuardian> guardian, Ref<RandomNumberGenerator> rng, Callable is_free) {
    Array ORDER = array({Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT, Vector2i::UP});
    // Z. 1300: `I=FNR(4)`, Z. 1310 zaehlt vor dem ersten Versuch einmal hoch.
    Int index = _roll(rng, EVASION_DIRECTIONS) - 1;
    for (Int attempt = 0; attempt < EVASION_DIRECTIONS; ++attempt) {
        Vector2i direction = ORDER[imod(index + attempt, EVASION_DIRECTIONS)].to<Vector2i>();
        Vector2i candidate = guardian->offset + direction;
        if (absi(candidate.x) > SIGHT_DISTANCE || absi(candidate.y) > SIGHT_DISTANCE) {
            continue;
        }
        if (truthy(is_free.call(candidate))) {
            guardian->offset = candidate;
            return true;
        }
    }
    // Z. 1310: `IFZ=5THENJ=1:RETURN` -- der Waechter bleibt stehen und ist
    // dabei stumm (Z. 1116 springt an Z. 1122 vorbei).
    return false;
}

// Z. 1200-1236: der Angriff eines Waechters auf den Spieler.
Dictionary SkullKeepCombatService::_resolve_guardian_attack(
    Ref<SkullKeepGuardian> guardian, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng,
    TypedArray<Ref<SkullKeepGuardian>> group) {
    // Z. 1200 `POKE892,87`: das Zeichen steht auf dem Feld der FIGUR.
    TypedArray<Ref<SkullKeepCombatBeat>> beats = array_of<Ref<SkullKeepCombatBeat>>({SkullKeepCombatBeat::marker(
        group, Vector2i::ZERO, SkullKeepCombatBeat::TILE_STRIKE, SkullKeepCombatBeat::COLOR_MONSTER_STRIKE, SOUND_MONSTER_ATTACKS,
        SkullKeepCombatBeat::MONSTER_STRIKE_SECONDS)});
    Ref<SkullKeepCombatBeat> after = SkullKeepCombatBeat::pause(group, SkullKeepCombatBeat::AFTER_MONSTER_SECONDS);
    // Z. 1202: `IFFNR(20)<13+4*MAGOTO1210` -- sonst Z. 1204, ohne ein Wort.
    if (!(_roll(rng, 20) < ATTACK_THRESHOLD + ATTACK_THRESHOLD_PER_KIND * guardian->kind)) {
        beats.append(after);
        return dict({{"beats"_s, beats}, {"damage"_s, 0}, {"player_killed"_s, false}});
    }
    // Z. 1210: `IFFNR(20)>PAGOTO1220`.
    if (!(_roll(rng, 20) > character->defense)) {
        beats.append(
            SkullKeepCombatBeat::marker(
                group, Vector2i::ZERO, SkullKeepCombatBeat::TILE_IMPACT, SkullKeepCombatBeat::COLOR_PARRY, SOUND_PLAYER_PARRIES,
                SkullKeepCombatBeat::PLAYER_PARRIES_SECONDS));
        beats.append(after->say(array_of<String>({PLAYER_PARRIES_LINE})));
        return dict({{"beats"_s, beats}, {"damage"_s, 0}, {"player_killed"_s, false}});
    }
    // Z. 1220-1230.
    beats.append(
        SkullKeepCombatBeat::marker(
            group, Vector2i::ZERO, SkullKeepCombatBeat::TILE_IMPACT, SkullKeepCombatBeat::COLOR_HIT, SOUND_MONSTER_HITS,
            SkullKeepCombatBeat::MONSTER_HITS_SECONDS));
    Int damage = monster_damage(guardian->kind, character->equipped_armor_id, rng);
    beats.append(
        SkullKeepCombatBeat::marker(
            group, Vector2i::ZERO, SkullKeepCombatBeat::TILE_IMPACT, SkullKeepCombatBeat::COLOR_HIT, ""_s,
            SkullKeepCombatBeat::MONSTER_HIT_TEXT_SECONDS)
            ->say(
                array_of<String>(
                    {MONSTER_HIT_LINE % guardian->display_name(), damage >= HEAVY_HIT_THRESHOLD ? HEAVY_HIT_LINE : LIGHT_HIT_LINE,
                     HIT_TAIL_LINE})));
    beats.append(after);
    // Z. 1230/1231: `HP=HP-Z`, `IFHP<1THENHP=0`.
    Int vitality = maxi(character->vitality - damage, 0);
    character->vitality = vitality;
    after->vitality = vitality;
    return dict({{"beats"_s, beats}, {"damage"_s, damage}, {"player_killed"_s, vitality <= 0}});
}

// Z. 1224-1226: `Z=22+MA*5 : Z=Z-FNR(Z/3.5) : Z=Z-RS+(RS=6)`.
//
// `FNR(X)` ist `INT(X*RND)+1`, hier also 1..6 (Phantom) bzw. 1..7 (Golem).
// Der Schaden kann durch schwere Ruestung auf 0 fallen; das Original rechnet
// dann schlicht `HP-0`.
Int SkullKeepCombatService::monster_damage(Int kind, Int armor_index, Ref<RandomNumberGenerator> rng) {
    Int damage = MONSTER_DAMAGE_BASE + MONSTER_DAMAGE_PER_KIND * kind;
    damage -= Int(double(damage) / MONSTER_DAMAGE_DIVISOR * rng->randf()) + 1;
    damage -= armor_index;
    if (armor_index == MAGIC_ARMOR_INDEX) {
        // `(RS=6)` ist in CBM-BASIC -1, und der Term steht auf der
        // Schadensseite -- ein Punkt weniger.
        damage -= 1;
    }
    return maxi(damage, 0);
}

// Z. 13022/13024: die Todesursache haengt am Typ (`K=MA+1`).
String SkullKeepCombatService::death_source_name(Int kind) {
    return DEATH_SOURCE_NAMES()[clampi(kind, 0, DEATH_SOURCE_NAMES().size() - 1)];
}

Int SkullKeepCombatService::living_count(TypedArray<Ref<SkullKeepGuardian>> guardians) {
    Int count = 0;
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        if (guardian->is_alive()) {
            count += 1;
        }
    }
    return count;
}

static const ClassBinder<SkullKeepCombatService> binder_SkullKeepCombatService(
    "SkullKeepCombatService", "res://scripts/locations/skull_keep_combat_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
