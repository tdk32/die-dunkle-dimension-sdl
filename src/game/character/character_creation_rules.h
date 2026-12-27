// Uebersetzt aus scripts/character/character_creation_rules.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;

// Originalgetreue Charaktererstellungsregeln aus ddd.prep.prg (siehe
// docs/character_creation_analysis.md). Reine Spiellogik ohne UI/Eingabe --
// CharacterCreationController steuert den Ablauf, diese Klasse berechnet
// nur die Werte. Zufall ist ueber eine injizierbare RandomNumberGenerator
// testbar (siehe docs/character_creation_analysis.md Abschnitt 2.6).
class CharacterCreationRules : public RefCounted {
    DDD_CLASS(CharacterCreationRules, RefCounted)
public:
    // Original Zeile 1220: "FORI=0TO3:A(I)=5:NEXT".
    static constexpr Int BASE_STAT_VALUE = 5;
    // Original Zeile 1220: "A(K*3)=6" -- ein Punkt Bonus auf Staerke
    // (maennlich) bzw. Charisma (weiblich).
    static constexpr Int GENDER_BONUS = 1;
    // Original Zeile 1270: "A(L)=A(L)+2".
    static constexpr Int CHOSEN_STAT_BONUS = 2;
    // Original Zeile 1372: "IFA(J)=12GOTO1372" -- Wiederholung, solange die
    // zufaellig gewaehlte Eigenschaft bereits bei 12 liegt.
    static constexpr Int RANDOM_BONUS_STAT_CAP = 12;
    // Original Zeile 1220: "A(4)=7:A(5)=6" -- die Referenzauflage. Die G64
    // schreibt dort "A(5)=7" und in Z. 1386 "A(5)=9" statt 8: der
    // Verteidigungswert startet einen Punkt hoeher, in beiden Faellen. Der
    // Angriffswert (A(4)=7 bzw. 9) bleibt in beiden Auflagen gleich.
    //
    // Uebernommen am 2026-08-23 (Auftraggeberentscheidung, Abweichung
    // Nr. 172). Die erste Ausnahme der Projektregel greift nicht: das
    // Handbuch nennt in Kap. 1.4/1.5 ueberhaupt keine Startwerte fuer die
    // beiden Kampfwerte, es kann die Referenzauflage also nicht bestaetigen.
    static constexpr Int BASE_ATTACK = 7;
    static constexpr Int BASE_DEFENSE = 7;
    // Original Zeile 1384/1386: harte Zielwerte, kein additiver Bonus.
    static constexpr Int ATTACK_FOCUS_VALUE = 9;
    static constexpr Int DEFENSE_FOCUS_VALUE = 9;
    // Original Zeile 1440: "POKE49230,99:POKE49232,99" -- Start-Vitalitaet 99,
    // nicht 100 (siehe docs/character_creation_analysis.md Abschnitt 5 fuer die
    // Korrektur ggue. dem bisherigen Projektstand).
    static constexpr Int START_VITALITY = 99;
    // Original Zeile 1450: "POKE49241,1".
    static constexpr Int START_LEVEL = 1;
    // Original Zeile 1450: "POKE49244,50", Handbuch 1.5: "fünfzig Rationen".
    static constexpr Int START_FOOD = 50;
    // Original Zeile 1360-1364: Leicht=9, Mittel=6, Schwer=3 Bonuspunkte. Je
    // hoeher der Schwierigkeitsgrad, desto weniger Bonuspunkte (siehe Handbuch
    // 1.4: "Je höher der Schwierigkeitsgrad, desto schlechter wird der
    // Charakter ausgestattet.").
    static const Dictionary& DIFFICULTY_BONUS_POINTS();
    // Original Zeile 1050/1140: maximal 13 Zeichen erlaubt.
    static constexpr Int MAX_NAME_LENGTH = 13;
    // Original Zeile 1120: "IFU$=CHR$(13)THENIFT>2GOTO1160" -- Enter nur ab
    // mehr als 2 Zeichen (also mindestens 3) akzeptiert.
    static constexpr Int MIN_NAME_LENGTH = 3;
    // Original Zeile 1142: erlaubte Sonderzeichen zusaetzlich zu A-Z/0-9.
    inline static const String ALLOWED_NAME_EXTRA_CHARS = " .!'ÄÖÜ-"_s;
    // Zuordnung Eigenschaftswahl -> CharacterData-Feldname, in der Reihenfolge
    // S/G/K/C (Staerke/Geschicklichkeit/Klugheit/Charisma), identisch zur
    // Original-Tastenreihenfolge und zu A(0..3) im BASIC-Quelltext.
    static const TypedArray<String>& STAT_FIELD_NAMES();

    Ref<RandomNumberGenerator> _rng;

    void _init(Ref<RandomNumberGenerator> rng = nullptr);
    static bool is_allowed_name_character(String character);
    static bool is_valid_name(String name);
    static Int guess_gender_from_name(String name);
    Ref<CharacterData> create_base_character(String character_name, Int gender);
    void _apply_gender_bonus(Ref<CharacterData> character);
    void apply_chosen_stat_bonus(Ref<CharacterData> character, Int stat_index);
    Int get_difficulty_bonus_point_count(Int difficulty);
    Int apply_one_difficulty_bonus_point(Ref<CharacterData> character);
    TypedArray<Int> apply_difficulty_bonus(Ref<CharacterData> character, Int difficulty);
    void apply_combat_focus(Ref<CharacterData> character, Int focus);
    void finalize_start_state(Ref<CharacterData> character);
};

}  // namespace ddd
