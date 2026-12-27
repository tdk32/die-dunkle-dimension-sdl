// Uebersetzt aus scripts/character/character_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zentrale Charakterdatenklasse. Reine Datenklasse ohne Erstellungs- oder
// Anzeigelogik (siehe CharacterCreationRules fuer die Erstellungsregeln und
// PlayerStatusPanel fuer die Anzeige). Werte und Bedeutung siehe
// docs/character_creation_analysis.md.
class CharacterData : public RefCounted {
    DDD_CLASS(CharacterData, RefCounted)
public:
    struct Gender {
        static constexpr Int MALE = 0;
        static constexpr Int FEMALE = 1;
    };
    struct Difficulty {
        static constexpr Int EASY = 0;
        static constexpr Int MEDIUM = 1;
        static constexpr Int HARD = 2;
    };
    struct CombatFocus {
        static constexpr Int ATTACK = 0;
        static constexpr Int DEFENSE = 1;
    };

    String character_name;
    Int gender = Gender::MALE;
    Int difficulty = Difficulty::MEDIUM;
    Int strength = 0;
    Int dexterity = 0;
    Int intelligence = 0;
    Int charisma = 0;
    Int attack = 0;
    Int defense = 0;
    Int vitality = 0;
    Int vitality_max = 0;
    Int astral_energy = 0;
    Int astral_energy_max = 0;
    Int experience = 0;
    // Original: POKE49241,1 bei Charaktererstellung (Zeile 1450, siehe
    // docs/character_creation_analysis.md Abschnitt 4) -- der Spieler beginnt
    // immer auf Stufe 1, nie auf Stufe 0 (docs/progression_system_analysis.md
    // setzt Stufe 1 als Ausgangspunkt der Schwellenformel voraus).
    Int level = 1;
    Int gold = 0;
    Int food = 0;
    Int poison_level = 0;
    bool stunned = false;
    // Original-Schlossroutine (`ddd.twnc.prg` Z. 1206-1207): Der Koenig
    // vergibt pro Stufe einen Kampftrainingspunkt (`49344 += 1`) und zwei
    // allgemeine Trainingspunkte (`49287 += 2`). Die eigentlichen Attribut-/
    // ATT.-/PAR.-Steigerungen erfolgen bei Trainern, nicht im Koenigsdialog.
    Int pending_combat_training_points = 0;
    Int pending_attribute_training_points = 0;
    // Verbleibende Zug-Anzahl der Betaeubung (siehe WorldTurnProcessor,
    // docs/turn_and_encounter_system_analysis.md Abschnitt 1.4/1.5; C64-Register
    // 49279). `stunned` bleibt der bereits bestehende, von der Statuszeile
    // gelesene Anzeigezustand (`stunned == stun_turns_remaining > 0`).
    Int stun_turns_remaining = 0;
    // Anzeigeform (siehe ddd_player_status_panel.gd/_format_active_effects):
    // Array einzelner Buchstaben ("S"/"L"/"G"/"Z", siehe
    // docs/ingame_screen_layout_analysis.md Abschnitt 10.2). Bleibt unveraendert
    // als flache Buchstabenliste fuer die bestehende, bereits getestete Anzeige.
    Array active_effects;
    // Verbleibende Zug-Anzahl je aktivem Zaubereffekt-Buchstaben (Schluessel wie
    // active_effects), siehe WorldTurnProcessor. Einzige Quelle der Wahrheit fuer
    // die Restdauer; active_effects wird daraus abgeleitet (Schluessel dieses
    // Dictionaries).
    Dictionary active_effect_turns;
    // Ausruestung (siehe docs/equipment_system_analysis.md). CharacterData ist
    // die einzige Quelle der Spielerausruestung -- EquipmentCatalog liefert nur
    // die Original-Gegenstandsdaten, haelt selbst keinen Spielerzustand.
    // Original-Vorgabe (Analyse Abschnitt 1/2/3): `0`=Haende (unbewaffnet,
    // immer verfuegbar), `0`=Kleidung (Basisruestung, immer verfuegbar),
    // `-1`=kein Schild.
    Int equipped_weapon_id = 0;
    Int equipped_armor_id = 0;
    Int equipped_shield_id = -1;
    // Minimales Besitzmodell (Aufgabenstufe 2, siehe Analyse Abschnitt "Stufe 2
    // Implementierungsplan"): welche Waffen-/Ruestungs-/Schild-IDs der
    // Charakter besitzt. Kein Mengenzaehler noetig -- das Original prueft nur
    // Besitz ja/nein (`PEEK(49247+J)=0`), keine Stapelmengen fuer Ausruestung.
    TypedArray<Int> owned_weapon_ids;
    TypedArray<Int> owned_armor_ids;
    TypedArray<Int> owned_shield_ids;
    // Bekannte Zauber (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md
    // Abschnitt 2 Punkt 8: `PEEK(49303+J)` -- jeder Zauber muss individuell
    // "gelernt" sein, der Spieler kennt zu Spielbeginn KEINEN Zauber, analog
    // zum bereits bestehenden Besitzmodell fuer Waffen/Ruestung/Schilde).
    // SpellCatalog bleibt einzige Quelle der Zauberdaten selbst -- hier nur
    // die IDs, kein doppeltes Zaubermodell.
    TypedArray<Int> known_spell_ids;
    // Original-Ingredienzenzaehler 49336..49343. Reihenfolge:
    // Schwefel, Knoblauch, Ginseng, Blutflechte, Zirbelkraut, Totenblume,
    // Gift der Nacht, Alraune. Mengen sind im Original zweistellig angezeigt
    // und auf 99 begrenzt.
    TypedArray<Int> ingredient_quantities;

    CharacterData();
    bool is_valid();
    Int get_ingredient_quantity(Int ingredient_id);
    void set_ingredient_quantity(Int ingredient_id, Int amount);
    void add_ingredient(Int ingredient_id, Int amount);
    bool has_ingredients(TypedArray<Int> ingredient_ids);
    bool consume_ingredients(TypedArray<Int> ingredient_ids);
    String get_gender_display_name();
    Int get_training_points(Int point_type);
    bool spend_training_points(Int point_type, Int amount);
    Int get_trainable_stat(Int stat);
    void set_trainable_stat(Int stat, Int value);
    String describe();
};

}  // namespace ddd
