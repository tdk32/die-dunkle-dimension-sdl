#include "game/dragon_lair/dragon_lair_combat_service.h"

#include "game/character/character_data.h"
#include "game/dragon_lair/dragon_lair_encounter_state.h"

namespace ddd {

const TypedArray<String>& DragonLairCombatService::MSG_WRONG_WEAPON_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"MIT DIESER WAFFE"_s, "KANNST DU DEN"_s, "RIESENLINDWURM"_s, "NICHT VERLETZEN!"_s});
    return value;
}

const Array& DragonLairCombatService::HEAD_STATUS_LADDER() {
    static const Array value = array_of<Array>(
        {array({80, "KAUM ANGEKRATZT."_s}), array({60, "LEICHT VERLETZT."_s}), array({40, "VERWUNDET."_s}),
         array({20, "SCHWER VERLETZT."_s})});
    return value;
}

// Z. 340-344: der Zustandstext zu einer Kopfvitalitaet. `vitality` ist der
// Wert NACH dem Schaden.
String DragonLairCombatService::head_status_line(Int vitality) {
    for (Variant entry : HEAD_STATUS_LADDER()) {
        if (vitality > to_int(entry[0])) {
            return to_string(entry[1]);
        }
    }
    return MSG_HEAD_BARELY_ALIVE;
}

const TypedArray<String>& DragonLairCombatService::MSG_DRAGON_INHALES_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER DRACHE HOLT"_s, "TIEF LUFT..."_s});
    return value;
}

const TypedArray<String>& DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER DRACHE SPEIT"_s, "FEUER!"_s});
    return value;
}

TypedArray<Int> DragonLairCombatService::create_heads() {
    TypedArray<Int> heads;
    for (Int i = 0; i < HEAD_COUNT; ++i) {
        heads.append(HEAD_MAX_HP);
    }
    return heads;
}

bool DragonLairCombatService::is_all_heads_defeated(TypedArray<Int> heads) {
    for (Int hp : heads) {
        if (hp > 0) {
            return false;
        }
    }
    return true;
}

// `state` liefert Spalte/Reihe (siehe DragonLairEncounterState) und wird
// bei Treffern direkt mutiert (Original `M(K)=M(K)-Z`). Rueckgabe
// `consumes_turn=false` nur beim Waffenabweis (Original Zeile 300-302:
// `GOTO100`, ueberspringt den Feueratem-Hub komplett) -- jeder andere
// Ausgang (VERFEHLT/DANEBEN/PARIERT/Treffer) laeuft ueber `GOTO2000` und
// LOEST somit weiterhin einen Feueratem-Wurf aus.
Dictionary DragonLairCombatService::attack_head(
    Ref<CharacterData> character, TypedArray<Int> heads, Ref<DragonLairEncounterState> state, Ref<RandomNumberGenerator> rng) {
    if (character == nullptr || character->equipped_weapon_id != ZAUBERSCHWINGE_WEAPON_ID) {
        // Z. 300-302: der einzige stumme Ausgang -- er erreicht Z. 314 nie.
        return dict({{"messages"_s, MSG_WRONG_WEAPON_LINES().duplicate()}, {"consumes_turn"_s, false}, {"sound_event_ids"_s, Array()}});
    }
    // Z. 314: `GOSUB30050` steht VOR dem Wurf, der Hieb klingt also immer.
    TypedArray<String> sounds = array_of<String>({SOUND_PLAYER_ATTACKS});
    Int hit_roll = rng->randi_range(1, 20);
    if (hit_roll > character->attack) {
        return dict({{"messages"_s, array({MSG_MISS})}, {"consumes_turn"_s, true}, {"sound_event_ids"_s, sounds}});
    }
    Int head_index = state->head_index_at_position();
    if (head_index < 0) {
        return dict({{"messages"_s, array({MSG_OFF_TARGET})}, {"consumes_turn"_s, true}, {"sound_event_ids"_s, sounds}});
    }
    if (heads[head_index] <= 0) {
        // Z. 322, nicht Z. 316 -- hier ohne Ausrufezeichen.
        return dict({{"messages"_s, array({MSG_HEAD_ALREADY_DEAD})}, {"consumes_turn"_s, true}, {"sound_event_ids"_s, sounds}});
    }
    if (hit_roll >= 3) {
        Int parry_roll = rng->randi_range(1, 20);
        if (parry_roll <= 10) {
            // Z. 326: der Paradeklang steht hinter "DRACHE PARIERT".
            sounds.append(SOUND_DRAGON_PARRIES);
            return dict({{"messages"_s, array({MSG_PARRIED})}, {"consumes_turn"_s, true}, {"sound_event_ids"_s, sounds}});
        }
    }
    Int damage = rng->randi_range(1, 7) + 9;
    TypedArray<String> messages;
    // Z. 330: der Trefferklang steht VOR der Meldung und faellt bei jedem
    // Treffer an, nicht nur bei den beiden Sonderfaellen.
    sounds.append(SOUND_PLAYER_HITS);
    if (hit_roll == 1) {
        messages.append(MSG_LUCKY_HIT);
    } else if (hit_roll == 2) {
        damage -= 7;
        messages.append(MSG_GOOD_HIT);
    } else {
        damage -= 7;
        messages.append(MSG_HIT);
    }
    damage = maxi(damage, 1);
    heads.set(head_index, maxi(heads[head_index] - damage, 0));
    // Z. 336: die Kopfzeile kommt immer, unabhaengig vom Ausgang.
    messages.append(MSG_HEAD_STATUS_PREFIX);
    if (heads[head_index] <= 0) {
        // Z. 337 `IFM(K)<1GOTO350`.
        messages.append(MSG_HEAD_SEVERED);
        // Z. 350: hinter "ABGESCHLAGEN!".
        sounds.append(SOUND_HEAD_SEVERED);
    } else {
        messages.append(head_status_line(heads[head_index]));
    }
    return dict({{"messages"_s, messages}, {"consumes_turn"_s, true}, {"sound_event_ids"_s, sounds}});
}

// Original Zeile 2000-2054: laeuft nach JEDEM Spielerzug, solange
// mindestens ein Kopf noch lebt. `heads` bleibt unveraendert bei
// Luftholen (25%). Schaden skaliert mit der Anzahl noch lebender Koepfe
// (1 Kopf: 4-8, 2 Koepfe: 8-16, 3 Koepfe: 12-24).
Dictionary DragonLairCombatService::dragon_breath(TypedArray<Int> heads, Ref<RandomNumberGenerator> rng) {
    if (is_all_heads_defeated(heads)) {
        return dict({{"messages"_s, Array()}, {"damage"_s, 0}, {"sound_event_ids"_s, Array()}});
    }
    if (rng->randi_range(1, 100) > FIRE_BREATH_CHANCE_PERCENT) {
        // Z. 2010/2012: der Klang umschliesst "DER DRACHE HOLT TIEF LUFT..."
        // -- Z. 2010 setzt die Huellkurve und druckt, Z. 2012 gatet an und
        // faehrt die Rampe.
        return dict(
            {{"messages"_s, MSG_DRAGON_INHALES_LINES().duplicate()},
             {"damage"_s, 0},
             {"sound_event_ids"_s, array({SOUND_DRAGON_INHALES})}});
    }
    Int alive_heads = 0;
    for (Int hp : heads) {
        if (hp > 0) {
            alive_heads += 1;
        }
    }
    Int damage = 0;
    for (Int i = 0, i_end = alive_heads; i < i_end; ++i) {
        damage += rng->randi_range(1, 5) + 3;
    }
    // Z. 2024-2028: zwei Stimmen, angegatet hinter "DER DRACHE SPEIT FEUER!".
    // Z. 2044/2046 nennen danach die Zahl (Abweichung Nr. 154).
    TypedArray<String> lines = MSG_DRAGON_BREATHES_FIRE_LINES().duplicate();
    lines.append_array(damage_lines(damage));
    return dict({{"messages"_s, lines}, {"damage"_s, damage}, {"sound_event_ids"_s, array({SOUND_DRAGON_BREATHES_FIRE})}});
}

// Z. 2044/2046 -- der Drache sagt, wie hart er getroffen hat:
//
//     2044 K=0:FORI=1TOZZ:K=K+FNR(5)+3:NEXT:SYS5681:SYS5681:PRINT"{99}DU ERLEIDEST"K;
//     2046 POKE829,1:SYS5681:PRINT"SCHADENSPUNKTE!{13}":HP=HP-K:IFHP<1THENHP=0
//
// EINE Leerzeile, dann `DU ERLEIDEST <K>` (KORRIGIERT 2026-12-23: hier stand
// "zwei Leerzeilen" -- zwei `SYS5681` nach `FEUER!` beginnen zwei Zeilen,
// die erste bleibt leer; am G64-Original gemessen, Vergleich O. Der Code
// lieferte schon immer die eine) -- BASIC druckt die Zahl mit
// einem Leerzeichen davor. Die Zeile bleibt durch das Semikolon offen, das
// `SYS5681` in Z. 2046 schliesst sie, und `SCHADENSPUNKTE!` steht darunter.
//
// Der Port rechnete den Schaden bis zum 2026-08-21 aus, zog ihn ab und
// **nannte ihn nie**. Bei drei Koepfen sind das bis zu 24 Punkte je Zug --
// der Spieler sah seine Vitalitaet fallen, ohne zu erfahren, warum sie so
// schnell fiel. Die groesste Zahl (`DU ERLEIDEST 24`) ist 15 Zeichen breit
// und passt damit ins Fenster.
TypedArray<String> DragonLairCombatService::damage_lines(Int damage) {
    if (damage <= 0) {
        return TypedArray<String>();
    }
    return array_of<String>({""_s, "DU ERLEIDEST %d"_s % damage, "SCHADENSPUNKTE!"_s});
}

static const ClassBinder<DragonLairCombatService> binder_DragonLairCombatService(
    "DragonLairCombatService", "res://scripts/dragon_lair/dragon_lair_combat_service.gd", [](ClassInfo& c) {
        c.constant("MSG_WRONG_WEAPON_LINES", [] { return Variant(DragonLairCombatService::MSG_WRONG_WEAPON_LINES()); });
        c.constant("MSG_MISS", [] { return Variant(DragonLairCombatService::MSG_MISS); });
        c.constant("MSG_OFF_TARGET", [] { return Variant(DragonLairCombatService::MSG_OFF_TARGET); });
        c.constant("MSG_HEAD_ALREADY_DEAD", [] { return Variant(DragonLairCombatService::MSG_HEAD_ALREADY_DEAD); });
        c.constant("MSG_PARRIED", [] { return Variant(DragonLairCombatService::MSG_PARRIED); });
        c.constant("MSG_LUCKY_HIT", [] { return Variant(DragonLairCombatService::MSG_LUCKY_HIT); });
        c.constant("MSG_GOOD_HIT", [] { return Variant(DragonLairCombatService::MSG_GOOD_HIT); });
        c.constant("MSG_HIT", [] { return Variant(DragonLairCombatService::MSG_HIT); });
        c.constant("MSG_HEAD_STATUS_PREFIX", [] { return Variant(DragonLairCombatService::MSG_HEAD_STATUS_PREFIX); });
        c.constant("MSG_HEAD_SEVERED", [] { return Variant(DragonLairCombatService::MSG_HEAD_SEVERED); });
        c.constant("MSG_HEAD_BARELY_ALIVE", [] { return Variant(DragonLairCombatService::MSG_HEAD_BARELY_ALIVE); });
        c.constant("MSG_DRAGON_INHALES_LINES", [] { return Variant(DragonLairCombatService::MSG_DRAGON_INHALES_LINES()); });
        c.constant("MSG_DRAGON_BREATHES_FIRE_LINES", [] { return Variant(DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE_LINES()); });
        c.constant("MSG_DRAGON_BREATHES_FIRE", [] { return Variant(DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE); });
        c.constant("SOUND_PLAYER_FLEES", [] { return Variant(DragonLairCombatService::SOUND_PLAYER_FLEES); });
    });

}  // namespace ddd
