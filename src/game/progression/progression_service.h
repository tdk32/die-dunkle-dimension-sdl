// Uebersetzt aus scripts/progression/progression_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class ExperienceResult;
class KingData;
class KingLevelUpRequest;
class KingLevelUpResult;
class LevelUpResult;
class LevelUpRuleData;

// Erfahrungsgutschrift (siehe docs/progression_system_analysis.md). Reine
// Logikklasse -- keine UI, kein Szenenwechsel.
//
// Sauber getrennt (Aufgabenstellung "ZIEL", Korrektur siehe Abschnitt 0/3):
// 1. Erfahrungsgutschrift im Kampf -- grant_experience().
// 2. Erkennen eines moeglichen Stufenaufstiegs -- ProgressionCatalog.
//    get_available_level_ups()/can_level_up(), von grant_experience() nur
//    GELESEN und im ExperienceResult gespiegelt.
// 3. Tatsaechlicher Stufenaufstieg -- apply_level_up_at_king(), gerufen von
//    KingConversation im Gespraech mit CASIODORUS REX. Belegt in
//    docs/king_level_up_analysis.md (`ddd.twnc.prg`): neue
//    Maximalvitalitaet `54 + 45 * level`, ein Kampf- und zwei allgemeine
//    Trainingspunkte je Stufe, Maximalstufe 21. Astralenergie, Attribute
//    und die aktuelle Vitalitaet bleiben unberuehrt.
//
//    KORRIGIERT 2026-08-21 (Abweichung Nr. 121): hier stand "bleibt dem
//    kuenftigen Koenig-NPC vorbehalten ... wendet mangels belegter
//    Steigerungsregeln NICHTS an". Das war der Stand, bevor der Koenig
//    analysiert und gebaut wurde.
//
// grant_experience() veraendert ausschliesslich CharacterData.experience --
// NIEMALS level, vitality_max, astral_energy_max, attack, defense oder die
// vier Eigenschaftswerte, und fuellt auch nie die aktuelle Vitalitaet/
// Astralenergie auf.
class ProgressionService : public RefCounted {
    DDD_CLASS(ProgressionService, RefCounted)
public:
    // Original-Erfahrungsobergrenze (`IFEF>999999THENEF=999999`, siehe Analyse
    // Abschnitt 1.2).
    static constexpr Int MAX_EXPERIENCE = 999999;
    // Maschinelle Sperrgruende des Koenigsaufstiegs -- **keine Anzeigetexte**.
    // Was der Spieler liest, steht in KingConversation.MAX_LEVEL_LINES bzw.
    // NOT_ENOUGH_EXPERIENCE_LINES, dort an den PRINT-Grenzen von `twnc`
    // Z. 1220-1223 viergeteilt. Kurzschluessel statt Saetzen, damit hier gar
    // nicht erst eine zweite Textquelle entsteht (Abweichung Nr. 133).
    inline static const String MAX_LEVEL_REASON = "max_level_reached"_s;
    inline static const String NOT_ENOUGH_EXPERIENCE_REASON = "not_enough_experience"_s;

    static Ref<ExperienceResult> grant_experience(Ref<CharacterData> character, Int amount);
    static Int calculate_level_for_experience(Int experience);
    static void penalize_experience(Ref<CharacterData> character, Int amount);
    static Ref<KingLevelUpResult> apply_level_up_at_king(
        Ref<CharacterData> character, Ref<KingData> king, Ref<KingLevelUpRequest> request = nullptr,
        Ref<RandomNumberGenerator> rng = nullptr);
    static String _validate_level_up_request(Ref<CharacterData> character, Ref<KingData> king, Ref<KingLevelUpRequest> request);
    static String _validate_level_up_rule(Ref<LevelUpRuleData> rule);
    static Int _determine_target_level(Ref<CharacterData> character, Ref<LevelUpRuleData> rule);
    static TypedArray<Ref<LevelUpResult>> _prepare_level_up_results(
        Ref<CharacterData> character, Int target_level, Ref<LevelUpRuleData> rule, Ref<RandomNumberGenerator> _rng);
    static void _fill_before_values(
        Ref<LevelUpResult> entry, Ref<CharacterData> character, Int level, Int vitality_max, Int combat_points, Int attribute_points);
    static Int _calculate_vitality_max(Int level, Ref<LevelUpRuleData> rule);
    static void _apply_prepared_level_ups(Ref<CharacterData> character, TypedArray<Ref<LevelUpResult>> prepared);
    static TypedArray<String> king_level_messages_for_test(Int level);
    static TypedArray<String> _build_king_level_messages(Int level);
    static String _rank_for_level(Int level);
};

}  // namespace ddd
