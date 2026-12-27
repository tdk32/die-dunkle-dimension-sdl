// Uebersetzt aus scripts/training/training_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class TrainingRequest;
class TrainingResult;
class TrainingRuleData;

// Wendet eine einzelne Trainingssteigerung atomar an (siehe
// docs/training_system_analysis.md). Reine Logikklasse -- keine UI, keine
// trainerspezifischen Textmeldungen ("keine Trainerpfade im
// TrainingService"). Die belegten Originaltexte je Trainer gehoeren in
// TrainingConversation (Stufe 3); hier werden nur generische, technische
// Statusmeldungen erzeugt.
//
// Pruefreihenfolge bei der Anwendung einer Regel: **Torzeile**, dann Cap,
// dann Punktestand, dann Gold.
//
// Die Torzeile ist ATORs Eigenheit (`ddd.twnc.prg` Z. 1084/1086): sie
// entscheidet, ob der Spieler ohne Kampfpunkt ueberhaupt in die
// Trainingsroutine kommt, und sie vergleicht gegen ein **eigenes Literal**
// (`refusal_gate_value`), nicht gegen die Obergrenze. Wer sie verfehlt,
// bekommt den Erfahrungssatz aus Z. 1073 statt der Absage des Trainers.
// Bei der Parade steht dort die 17, waehrend die Obergrenze der G64 auf 18
// liegt -- deshalb nennt das Original bei PA=18 ohne Punkt den
// Erfahrungssatz (Abweichung Nr. 297).
//
// Bis zum 2026-09-11 stand hier „Cap zuerst, dann Punktestand" mit Z. 1084
// als Beleg. Fuer die **Attacke** stimmt das (Torliteral 18 = Cap 18), fuer
// die **Parade** nicht -- ein Beleg, der nur die Haelfte der Stelle liest.
//
// Die vier allgemeinen Trainer haben keine Torzeile; dort faellt
// `refusal_gate_value` auf `maximum_value` zurueck, und die Reihenfolge
// bleibt Cap vor Punktestand (`twne` Z. 1158/1159, `twnf` Z. 1110/1112,
// `twng` Z. 1110/1112, `twni` Z. 1314/1316).
class TrainingService : public RefCounted {
    DDD_CLASS(TrainingService, RefCounted)
public:
    inline static const String NO_TRAINING_POINTS_REASON = "no_training_points"_s;
    inline static const String CAPPED_REASON = "capped"_s;
    inline static const String NO_GOLD_REASON = "no_gold"_s;

    static TypedArray<Ref<TrainingRuleData>> get_available_rules(String trainer_id, Ref<CharacterData> character);
    static String can_train(Ref<TrainingRequest> request, Ref<CharacterData> character);
    static Ref<TrainingResult> apply_training(
        Ref<TrainingRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> _rng = nullptr);
    static String _validate_trainer_and_rule(Ref<TrainingRequest> request, Ref<CharacterData> character);
};

}  // namespace ddd
