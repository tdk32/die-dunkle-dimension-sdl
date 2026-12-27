#include "game/dungeon3d/dungeon_trap_data.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"

namespace ddd {

const TypedArray<String>& DungeonTrapData::MSG_TRAP_INTRO_LINES() {
    static const TypedArray<String> value = array_of<String>({"IN EINE FALLE"_s, "GELAUFEN:"_s});
    return value;
}

const TypedArray<String>& DungeonTrapData::MSG_EVADED_LINES() {
    static const TypedArray<String> value = array_of<String>({"GERADE NOCH"_s, "AUSGEWICHEN."_s});
    return value;
}

// Original Zeile 230: Fallencheck nur bei erfolgreicher Vorwaertsbewegung.
// `denominator` erlaubt die abweichende Ausloesewahrscheinlichkeit bei
// Burg Kroloc (FNR(7) statt FNR(6), siehe DungeonMapData.trap_chance_denominator).
bool DungeonTrapData::should_trigger(Ref<RandomNumberGenerator> rng, Int denominator) {
    return rng->randi_range(1, denominator) == 1;
}

// Z. 5206 `FORI=1TOG*1.5:GOSUB30052:NEXT`. Eine BASIC-FOR-Schleife mit
// gebrochener Obergrenze laeuft, solange der Zaehler <= Grenze ist -- bei
// `G=3` also `1,2,3,4` (Grenze 4.5), das ist `floor(G*1.5)`. Eigene
// Funktion, damit der Test gegen die Formel rechnen kann statt gegen
// Literale (Abweichung Nr. 195).
Int DungeonTrapData::treasure_sound_repeats(Int gold_found) {
    if (gold_found <= 0) {
        return 0;
    }
    return Int(floorf(double(gold_found) * 1.5));
}

const TypedArray<Int>& DungeonTrapData::STRIKE_REPEATED_TYPES() {
    static const TypedArray<Int> value =
        array_of<Int>({DungeonTrapResult::Type::TREASURE, DungeonTrapResult::Type::ACID, DungeonTrapResult::Type::ASTRAL_FIELD});
    return value;
}

Dictionary DungeonTrapData::_step(String sound_event_id, Int flash_color_index, Int variant_index) {
    return dict({{"sound_event_id"_s, sound_event_id}, {"flash_color_index"_s, flash_color_index}, {"variant_index"_s, variant_index}});
}

// Klang-/Blitzschritte eines Fallenzweigs, siehe Belegtabelle oben.
//
// Eigene Funktion statt Zweigen in roll(), weil sie ohne Wuerfel auskommt:
// roll() waehlt den Fallentyp per RNG, die Zuordnung Typ -> Klang ist
// dagegen fest und laesst sich so Zweig fuer Zweig gegen die Originalzeile
// pruefen (siehe tests/test_sound_effect_event_mapping.gd).
//
// `evaded` beendet die Sache nach dem Ausweichklang: Z. 5212 springt mit
// `GOTO100` zurueck in die Hauptschleife, die Typtabelle ab Z. 5220 wird
// also gar nicht mehr erreicht. Ein ausgewichener Steinschlag hat im
// Original weder den Steinschlagklang noch dessen Blitz.
//
// `gold_found` steuert allein den Goldzweig (Abweichung Nr. 195): Z. 5206
// laesst die Klickfolge `FORI=1TOG*1.5:GOSUB30052:NEXT` laufen, also
// `INT(G*1.5)`-mal statt einmal -- die Klanglaenge haengt an der gefundenen
// Menge. Dasselbe Muster ist fuer das Schatzlager (Z. 5615, fuenfzigmal)
// schon gebaut, siehe DungeonTurnProcessor.TREASURE_ROOM_GOLD_SOUND_REPEATS.
// Der Vorgabewert 0 haelt die Altaufrufe (Testsuiten) gueltig; er ergibt
// wie bisher genau einen Schritt.
TypedArray<Dictionary> DungeonTrapData::build_sound_steps(Int trap_type, bool evaded, Int gold_found) {
    TypedArray<Dictionary> steps;
    if (trap_type == DungeonTrapResult::Type::NONE) {
        return steps;
    }
    if (trap_type == DungeonTrapResult::Type::TREASURE) {
        for (Int _repeat = 0, repeat_end = maxi(treasure_sound_repeats(gold_found), 1); _repeat < repeat_end; ++_repeat) {
            steps.append(_step("dungeon_treasure_gold_found"_s));
        }
        return steps;
    }
    if (evaded) {
        steps.append(_step("dungeon_trap_evaded"_s));
        return steps;
    }
    switch (trap_type) {
        case DungeonTrapResult::Type::ROCKFALL: {
            steps.append(_step("dungeon_trap_rockfall"_s, FLASH_ROCKFALL));
            break;
        }
        case DungeonTrapResult::Type::WIND: {
            steps.append(_step("dungeon_magic_wind_blows_out_light"_s));
            break;
        }
        case DungeonTrapResult::Type::ACID: {
            for (Int _repeat = 0; _repeat < ACID_SOUND_REPEATS; ++_repeat) {
                steps.append(_step("dungeon_trap_acid"_s, FLASH_ACID));
            }
            break;
        }
        case DungeonTrapResult::Type::GAS: {
            steps.append(_step("dungeon_trap_gas"_s, FLASH_GAS));
            break;
        }
        case DungeonTrapResult::Type::ASTRAL_FIELD: {
            // Z. 5262 ist der einzige Zweig mit ZWEI Klangstellen: die
            // Schleife wechselt zwischen `POKE53281,3:GOSUB30050` und
            // `POKE53281,4:GOSUB30054`. Die Zuordnungsdatei fuehrt beide in
            // dieser Reihenfolge, `variant_index` greift sie ab -- die
            // Sprungliste bleibt damit in den Daten (Abschnitt 5.4 der
            // Umsetzungsdoku), nicht als zweiter Ereignisname im Code.
            for (Int _pair = 0; _pair < ASTRAL_SOUND_PAIRS; ++_pair) {
                steps.append(_step("dungeon_trap_astral_drain"_s, FLASH_ASTRAL_LOW, 0));
                steps.append(_step("dungeon_trap_astral_drain"_s, FLASH_ASTRAL_HIGH, 1));
            }
            break;
        }
        case DungeonTrapResult::Type::ARROW: {
            steps.append(_step("dungeon_trap_arrow"_s, FLASH_ARROW));
            break;
        }
        case DungeonTrapResult::Type::NEEDLE: {
            steps.append(_step("dungeon_trap_needle"_s, FLASH_NEEDLE));
            break;
        }
        case DungeonTrapResult::Type::EXPLOSION: {
            // Kein Blitz am Schritt: er steckt im Effekt selbst (siehe oben).
            steps.append(_step("dungeon_trap_explosion"_s));
            break;
        }
    }
    return steps;
}

// Ein Fallenwurf, Zeile fuer Zeile nach Z. 5200-5292.
//
// `dungeon_level_number` ist die 1-basierte Gewoelbe-Nummer (level_index+1) --
// dasselbe `K` wie im Begegnungscheck der Zeile 240, dessen Lesart bereits
// verifiziert ist (docs/dungeon_encounter_table_validation.md).
//
// `has_light` ist `F>0` fuer Z. 5231; `type_level_divisor` der Teiler aus
// Z. 5200 (siehe TYPE_LEVEL_DIVISOR).
//
// Ein Ergebnis mit `trap_type == NONE` heisst "kein Fallenereignis" und ist
// der EINZIGE Ausgang, nach dem im Original noch der Begegnungswurf laeuft
// (Z. 5200 `GOTO240`). Alle anderen enden den Zug.
Ref<DungeonTrapResult> DungeonTrapData::roll(
    Ref<CharacterData> character, Int dungeon_level_number, Ref<RandomNumberGenerator> rng, bool has_light, double type_level_divisor) {
    Ref<DungeonTrapResult> result = make<DungeonTrapResult>();
    // Z. 5200: H=FNR(9)-1
    Int trap_index = rng->randi_range(0, TRAP_TYPE_COUNT - 1);
    double divisor = type_level_divisor > 0.0 ? type_level_divisor : TYPE_LEVEL_DIVISOR;
    if (double(trap_index) / divisor > double(dungeon_level_number)) {
        return result;
    }
    // Die Enum-Reihenfolge ist genau H+1 (NONE/TREASURE/ROCKFALL/.../EXPLOSION).
    result->trap_type = trap_index + 1;
    // Z. 5202-5208: der Goldfund ist keine Falle. Er kehrt VOR der
    // Fallenmeldung und VOR dem Ausweichwurf zurueck.
    if (result->trap_type == DungeonTrapResult::Type::TREASURE) {
        Int level = maxi(dungeon_level_number, 1);
        result->gold_found = rng->randi_range(1, level * TREASURE_GOLD_PER_LEVEL) + 1;
        result->say(COLOR_YELLOW, array_of<String>({"DU FINDEST"_s, "EINE TRUHE MIT"_s, "%d GOLDSTÜCKEN!"_s % result->gold_found}));
        result->blank_line_after = true;
        result->sound_steps = build_sound_steps(result->trap_type, false, result->gold_found);
        return result;
    }
    // Z. 5210 -- steht vor allem Weiteren, auch vor dem Ausweichwurf.
    result->say(COLOR_YELLOW, MSG_TRAP_INTRO_LINES());
    // Z. 5212: `IFGE>FNR(22)THEN...:GOTO100`. Der Ruecksprung geht in die
    // Hauptschleife, NICHT in die Typtabelle ab Z. 5220 -- ein ausgewichener
    // Steinschlag nennt sich also nicht, wirkt nicht und blitzt nicht.
    if (character != nullptr && character->dexterity > rng->randi_range(1, EVASION_DENOMINATOR)) {
        result->evaded = true;
        result->say(COLOR_LIGHT_GREY, MSG_EVADED_LINES());
        result->sound_steps = build_sound_steps(result->trap_type, true);
        return result;
    }
    switch (result->trap_type) {
        case DungeonTrapResult::Type::ROCKFALL: {
            // Z. 5221: J=FNR(6)+1
            result->say(COLOR_LIGHT_GREY, array_of<String>({"STEINSCHLAG!"_s}));
            result->damage = rng->randi_range(1, 6) + 1;
            break;
        }
        case DungeonTrapResult::Type::WIND: {
            // Z. 5231 `IFF=.GOTO100`: brennt kein Licht, endet der Zweig VOR
            // der Meldung. Der Spieler sieht dann nur die zwei Zeilen aus
            // Z. 5210 und hoert nichts.
            if (!has_light) {
                result->blank_line_after = true;
                return result;
            }
            result->say(COLOR_LIGHT_BLUE, array_of<String>({"MAGISCHER WIND"_s, "BLÄST LICHT AUS!"_s}));
            result->light_extinguished = true;
            break;
        }
        case DungeonTrapResult::Type::ACID: {
            // Z. 5241/5242: J=FNR(11)+1
            result->say(COLOR_LIGHT_GREY, array_of<String>({"SÄURE TROPFT"_s, "HERAB!"_s}));
            result->damage = rng->randi_range(1, 11) + 1;
            break;
        }
        case DungeonTrapResult::Type::GAS: {
            // Z. 5251/5252: der Satz laeuft ueber drei Zeilen weiter, die
            // dritte kommt aus `GOSUB3404` -- "GAS STROEMT AUS; DU BIST
            // VERGIFTET!". Dort steigt die Giftstufe um 1; eine Betaeubung
            // gibt es an dieser Stelle nicht.
            result->say(COLOR_LIGHT_GREEN, array_of<String>({"GAS STRÖMT AUS;"_s, "DU BIST"_s, MSG_POISONED}));
            result->blank_line_after = true;
            result->poison_added = 1;
            break;
        }
        case DungeonTrapResult::Type::ASTRAL_FIELD: {
            // Z. 5261: J=FNR(19)+1, und die Menge steht in der Meldung.
            // `PRINT"ENTZIEHT DIR"J;` setzt um die Zahl BEIDE BASIC-Zwischen-
            // raeume: den Vorzeichenplatz davor und das Nachlaufleerzeichen
            // dahinter (Nr. 199.2). Beide sind hier ausgeschrieben; die Zeile
            // bleibt mit zweistelligem J genau 16 Zeichen breit und wird
            // deshalb nicht vorgebrochen.
            result->astral_lost = rng->randi_range(1, 19) + 1;
            result->say(
                COLOR_PURPLE, array_of<String>({"MAGISCHES FELD"_s, "ENTZIEHT DIR %d "_s % result->astral_lost, "ASTRALPUNKTE!"_s}));
            break;
        }
        case DungeonTrapResult::Type::ARROW: {
            // Z. 5271/5272: J=FNR(17)+1
            result->say(COLOR_LIGHT_GREY, array_of<String>({"EIN PFEIL AUS"_s, "DEM DUNKEL!"_s}));
            result->damage = rng->randi_range(1, 17) + 1;
            break;
        }
        case DungeonTrapResult::Type::NEEDLE: {
            // Z. 5281/5282: die zwei Stufen sind zwei Erhoehungen -- Z. 5282
            // um 1, dann geht `GOTO5252` durch `GOSUB3404` noch einmal um 1.
            // Ebenfalls KEINE Betaeubung.
            result->say(COLOR_LIGHT_GREEN, array_of<String>({"DURCH EINE"_s, "NADELFALLE"_s, "UM ZWEI STUFEN"_s, MSG_POISONED}));
            result->blank_line_after = true;
            result->poison_added = 2;
            break;
        }
        case DungeonTrapResult::Type::EXPLOSION: {
            // Z. 5290/5292: J=FNR(26)+1
            result->say(COLOR_ORANGE, array_of<String>({"EXPLOSION!"_s}));
            result->damage = rng->randi_range(1, 26) + 1;
            break;
        }
    }
    // Z. 5222: Steinschlag, Saeure, Pfeil und Explosion enden alle hier und
    // nennen dem Spieler die Trefferpunkte, BEVOR sie abgezogen werden.
    if (result->damage > 0) {
        result->say(COLOR_LIGHT_RED, array_of<String>({"%d SCHADENSPKT."_s % result->damage}));
    }
    result->sound_steps = build_sound_steps(result->trap_type, false);
    return result;
}

static const ClassBinder<DungeonTrapData> binder_DungeonTrapData(
    "DungeonTrapData", "res://scripts/dungeon3d/dungeon_trap_data.gd", [](ClassInfo& c) {
        c.constant("COLOR_YELLOW", [] { return Variant(DungeonTrapData::COLOR_YELLOW); });
        c.constant("COLOR_LIGHT_RED", [] { return Variant(DungeonTrapData::COLOR_LIGHT_RED); });
        c.constant("COLOR_LIGHT_GREEN", [] { return Variant(DungeonTrapData::COLOR_LIGHT_GREEN); });
        c.constant("COLOR_LIGHT_BLUE", [] { return Variant(DungeonTrapData::COLOR_LIGHT_BLUE); });
        c.constant("MSG_TRAP_INTRO_LINES", [] { return Variant(DungeonTrapData::MSG_TRAP_INTRO_LINES()); });
        c.constant("MSG_EVADED_LINES", [] { return Variant(DungeonTrapData::MSG_EVADED_LINES()); });
        c.constant("MSG_POISONED", [] { return Variant(DungeonTrapData::MSG_POISONED); });
    });

}  // namespace ddd
