// Uebersetzt aus scripts/quests/keyword_interaction_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class QuestItemState;
class TravelState;

class KeywordInteractionRequest : public RefCounted {
    DDD_CLASS(KeywordInteractionRequest, RefCounted)
public:
    String npc_id;
    String location_id;
    String keyword_text;
    String normalized_keyword;
    String followup_text;
    Ref<CharacterData> character_state;
    Ref<GameFlagState> flag_state;
    Ref<QuestItemState> quest_item_state;
    // Ziel des `grant_vehicle`-Effekts (siehe KeywordInteractionService): der
    // Schiffskauf legt ein Fahrzeug auf seinen Ankerplatz, statt ein
    // Questitem zu vergeben. Null, solange der Aufrufer keinen Fahrzeugkauf
    // erlaubt -- eine Regel mit `grant_vehicle` wird dann blockiert.
    Ref<TravelState> travel_state;
    String interaction_id;
    // Vom Aufrufer nach einer bereits gezeigten Kostenbestaetigung ("DAS KOSTET DICH
    // X GOLD...WILLST DU BEZAHLEN?") auf true gesetzt, bevor interact() erneut
    // aufgerufen wird. Siehe KeywordInteractionService fuer den Kosten-Gate-Ablauf
    // (Originalmuster GOSUB9000).
    bool confirmed = false;
    // Vom Aufrufer auf true gesetzt, sobald alle "confirm_gates" der Regel
    // (mehrere aufeinanderfolgende J/N-Gates vor einem Kosten-/Quiz-Gate,
    // Originalmuster z. B. ddd.twnf.prg Z. 1147-1152 "bist du wuerdig?" +
    // "willst du kaufen?" vor GOSUB9000) bereits einzeln bestaetigt wurden.
    // Siehe KeywordInteractionService._check_confirm_gates().
    bool gates_confirmed = false;
    // Die getippte Stueckzahl einer `quantity_prompt`-Regel (Fackelkauf in
    // Muspel, `ddd.twni.prg` Z. 1133-1137 `WIEVIELE? 00`). `quantity_supplied`
    // unterscheidet "noch nicht gefragt" von der gueltigen Eingabe `00`, die
    // das Original in Z. 1137 (`IFJ=.`) als eigenen Ausgang behandelt.
    Int quantity = 0;
    bool quantity_supplied = false;
};

}  // namespace ddd
