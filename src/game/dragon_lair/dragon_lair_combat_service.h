// Uebersetzt aus scripts/dragon_lair/dragon_lair_combat_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class DragonLairEncounterState;

// Reine Kampflogik fuer den Riesenlindwurm im Drachenhort (Original
// Zeile 300-350/2000-2054, siehe
// docs/giant_lindworm_special_battle_analysis.md und
// docs/giant_lindworm_flame_mechanics.md). Kein Node, kein Szenenwechsel,
// kein RNG-Seed-Handling ausser dem uebergebenen RandomNumberGenerator.
//
// `attack_head()` bildet die Original-Reihenfolge exakt ab (Zeile
// 314-336): 1) Trefferwurf (unabhaengig von der Position!), 2)
// Positionspruefung ("DANEBEN!" nur bei erfolgreichem Trefferwurf und
// falscher Spalte/Reihe), 3) Pruefung auf bereits toten Kopf, 4)
// Paraden-Wurf (mit Bypass bei kritischem Trefferwurf), 5) Schaden.
class DragonLairCombatService : public RefCounted {
    DDD_CLASS(DragonLairCombatService, RefCounted)
public:
    static constexpr Int HEAD_COUNT = 3;
    static constexpr Int HEAD_MAX_HP = 100;
    // Original Zeile 300: nur mit der Zauberschwinge (W$-Index 18, siehe
    // data/items/weapons.json) kann der Riesenlindwurm ueberhaupt verletzt
    // werden.
    static constexpr Int ZAUBERSCHWINGE_WEAPON_ID = 18;
    // Z. 301/302, an den Original-PRINT-Grenzen (Abweichung Nr. 118).
    static const TypedArray<String>& MSG_WRONG_WEAPON_LINES();
    inline static const String MSG_MISS = "VERFEHLT!"_s;
    // Z. 316 (`PRINT"{91}{9E}DANEBEN!{13}`) -- falsche Spalte oder falsche
    // Reihe. Erreicht wird sie aus Z. 320.
    inline static const String MSG_OFF_TARGET = "DANEBEN!"_s;
    // Z. 322 druckt denselben Begriff **ohne Ausrufezeichen und ohne `{13}`**:
    // `IFM(K)=.THENSYS5681:PRINT"{91}{9E}DANEBEN"D$SPC(X+X+1)"..."`. Die Zeile
    // bleibt offen, weil dahinter die Grafik des bereits abgeschlagenen Kopfes
    // gezeichnet wird. Zwei Zweige, zwei Wortlaute -- der Port kannte bis zum
    // 2026-08-21 nur einen (Abweichung Nr. 135).
    inline static const String MSG_HEAD_ALREADY_DEAD = "DANEBEN"_s;
    // Z. 326: `PRINT"{91}DRACHE PARIERT{13}"` -- **ohne** Artikel und **ohne**
    // Ausrufezeichen, 14 Zeichen. KORRIGIERT 2026-08-21 (Abweichung Nr. 135):
    // hier stand `"DER DRACHE PARIERT!"`, 19 Zeichen, das im Meldungsfenster zu
    // `DER DRACHE PARIE` / `RT!` zerfiel. Dasselbe erfundene "DER" hatte Nr. 129
    // eine Zeile tiefer schon einmal entfernt (`DRACHENKOPF IST`) -- und dabei
    // dieses hier stehen lassen.
    inline static const String MSG_PARRIED = "DRACHE PARIERT"_s;
    inline static const String MSG_LUCKY_HIT = "GLÜCKSTREFFER!"_s;
    inline static const String MSG_GOOD_HIT = "GUTER TREFFER!"_s;
    inline static const String MSG_HIT = "GETROFFEN!"_s;
    // Z. 336 `PRINT"{99}DRACHENKOPF IST{13}"` -- diese Zeile kommt nach JEDEM
    // Treffer, und Z. 340-344 bzw. 350 haengen den Zustand darunter. Der Port
    // hatte bis zum 2026-08-21 nur den Sonderfall "abgeschlagen", und den mit
    // einem erfundenen "DER" davor (Abweichung Nr. 129).
    inline static const String MSG_HEAD_STATUS_PREFIX = "DRACHENKOPF IST"_s;
    // Z. 350.
    inline static const String MSG_HEAD_SEVERED = "ABGESCHLAGEN!"_s;
    // Z. 340-344: die Zustandsstaffel des getroffenen Kopfes. Jeder Kopf
    // startet bei 100 (Z. 20 `FORI=0TO2:M(I)=100`), die Schwellen sind
    // `>80`, `>60`, `>40`, `>20`, sonst.
    //
    // Dieselbe Staffel gibt es im Weltkartenkampf (CombatState), im Dungeon
    // (DungeonCombatState) und in der Schaedelfeste -- nur der Drachenhort
    // hatte sie nicht. Die Schwellen sind hier andere, deshalb eine eigene
    // Tabelle statt einer geteilten.
    static const Array& HEAD_STATUS_LADDER();
    inline static const String MSG_HEAD_BARELY_ALIVE = "KAUM AM LEBEN."_s;
    // Z. 2010 und 2026, je zwei Zeilen (Abweichung Nr. 118/132). Bei
    // "DER DRACHE SPEIT FEUER!" war der Fehler sichtbar: der zeichenbasierte
    // Umbruch trennt nach 16 Zeichen hinter "DER DRACHE SPEIT" und schiebt
    // das Leerzeichen in die naechste Zeile -- " FEUER!" statt "FEUER!".
    static const TypedArray<String>& MSG_DRAGON_INHALES_LINES();
    static const TypedArray<String>& MSG_DRAGON_BREATHES_FIRE_LINES();
    // Erste Zeile des Feueratems -- der Controller unterscheidet daran die
    // beiden Drachenzuege (siehe DragonLairController Z. 520/744).
    inline static const String MSG_DRAGON_BREATHES_FIRE = "DER DRACHE SPEIT"_s;
    // Original Zeile 2005: `IFFNR(20)<16GOTO2020` -- 15/20 = 75% Feueratem,
    // 25% Chance auf reines Luftholen ohne Schaden.
    static constexpr Int FIRE_BREATH_CHANCE_PERCENT = 75;
    // Die Klaenge des Drachenkampfs (data/audio/sound_effect_events.json).
    //
    // Der Hieb haengt an Z. 314 und steht dort VOR dem Trefferwurf -- er
    // klingt also auch bei "VERFEHLT!" und "DANEBEN!". Nur der Waffenabweis
    // (Z. 300-302) bleibt stumm: er springt mit `GOTO100` zurueck, bevor
    // Z. 314 erreicht ist.
    //
    // Der abgeschlagene Kopf (Z. 350) ruft DIESELBE Unterroutine wie der
    // Treffer (30054), steht aber an einer anderen Stelle und traegt deshalb
    // einen eigenen Namen.
    inline static const String SOUND_PLAYER_ATTACKS = "dragon_lair_player_attacks"_s;
    inline static const String SOUND_DRAGON_PARRIES = "dragon_lair_dragon_parries"_s;
    inline static const String SOUND_PLAYER_HITS = "dragon_lair_player_hits"_s;
    inline static const String SOUND_HEAD_SEVERED = "dragon_lair_dragon_head_severed"_s;
    inline static const String SOUND_DRAGON_INHALES = "dragon_lair_dragon_inhales"_s;
    inline static const String SOUND_DRAGON_BREATHES_FIRE = "dragon_lair_dragon_breathes_fire"_s;
    inline static const String SOUND_PLAYER_FLEES = "dragon_lair_player_flees"_s;

    static String head_status_line(Int vitality);
    static TypedArray<Int> create_heads();
    static bool is_all_heads_defeated(TypedArray<Int> heads);
    static Dictionary attack_head(
        Ref<CharacterData> character, TypedArray<Int> heads, Ref<DragonLairEncounterState> state, Ref<RandomNumberGenerator> rng);
    static Dictionary dragon_breath(TypedArray<Int> heads, Ref<RandomNumberGenerator> rng);
    static TypedArray<String> damage_lines(Int damage);
};

}  // namespace ddd
