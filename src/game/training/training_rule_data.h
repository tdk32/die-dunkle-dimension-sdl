// Uebersetzt aus scripts/training/training_rule_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Eine belegte Trainingsregel (siehe docs/training_system_analysis.md,
// Abschnitte "Kostenformel", "Steigerungsformel" und "Obergrenzen").
// `selection_keyword` ist das Schluesselwort, mit dem der Spieler genau
// diese Regel auswaehlt -- bei den vier allgemeinen Trainern identisch
// mit dem trainer.keyword (kein separater Auswahlschritt belegt), bei
// ATOR unterscheidet es Angriff ("ANGR") von Verteidigung ("VERT"), siehe
// Abschnitt 3.4 "Auswahl" des Implementierungsauftrags.
// `increment_rule` ist immer `{"mode": "fixed_add", "amount": 1}` --
// keine andere Steigerungsform ist belegt.
// `confirmation_required` unterscheidet die Original-Auswahlmechanik
// (Abschnitt 3.4 des Auftrags, analog LevelUpRuleData.confirmation_required):
// bei ATOR bestaetigt die Auswahl des Schluesselworts ("ANGR"/"VERT")
// selbst die Anwendung (false, kein J/N -- ddd.twnc.prg Z. 1075-1087),
// bei den vier allgemeinen Trainern ist eine explizite J/N-Bestaetigung
// belegt (true, GOSUB970 -- z. B. ddd.twne.prg Z. 1154-1155).
class TrainingRuleData : public RefCounted {
    DDD_CLASS(TrainingRuleData, RefCounted)
public:
    String rule_id;
    String trainer_id;
    Int target_stat = -1;
    Int point_type = -1;
    Int point_cost = 1;
    Int gold_cost = 0;
    Dictionary increment_rule;
    Int minimum_value = 0;
    Int maximum_value = 0;
    Int level_requirement = 0;
    // Der Wert, bei dem der Trainer die **Absage** ausspricht -- im Original
    // ein eigenes Literal in der Torzeile, das mit `maximum_value` nicht
    // zusammenfallen muss (Abweichung Nr. 297).
    //
    // ATOR prueft zweistufig: die Torzeile entscheidet, ob der Spieler
    // ueberhaupt in die Trainingsroutine kommt
    // (`twnc` Z. 1084 `IFAT=18ORPEEK(49344)>.GOTO1077`, Z. 1086
    // `IFPA=17ORPEEK(49344)>.GOTO1082`), die Routine dahinter spricht dann die
    // Absage aus. Wer die Torzeile nicht trifft, bekommt Z. 1073, also
    // „DAZU MUSST DU ERST NOCH ETWAS ERFAHRENER WERDEN."
    //
    // Bei der **Parade** steht in der Torzeile die **17**, waehrend die
    // Obergrenze der G64 auf **18** liegt (Z. 1082 `IFJ=18GOTO1078`; die
    // Referenzauflage hat dort noch die 17). Bei PA=18 ohne Kampfpunkt nennt
    // das Original deshalb nicht die Absage des Trainers, sondern den
    // Erfahrungssatz.
    //
    // Die vier allgemeinen Trainer haben keine Torzeile -- sie pruefen erst
    // die Obergrenze, dann den Punktestand (`twne` Z. 1158/1159, `twnf`
    // Z. 1110/1112, `twng` Z. 1110/1112, `twni` Z. 1314/1316). Fehlt das Feld,
    // faellt es deshalb auf `maximum_value` zurueck und aendert nichts.
    Int refusal_gate_value = 0;
    Dictionary additional_requirements;
    String current_value_behavior;
    String selection_keyword;
    bool confirmation_required = false;
    String source_reference;
    String confidence;

    static Ref<TrainingRuleData> from_dict(Dictionary entry);
    Int get_increment_amount();
};

}  // namespace ddd
