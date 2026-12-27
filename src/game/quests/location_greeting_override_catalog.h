// Uebersetzt aus scripts/quests/location_greeting_override_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameFlagState;

// Antworten, die ein ganzer ORT gibt, sobald ein Weltzustand eingetreten
// ist -- unabhaengig davon, WEN der Spieler anspricht und welche Rolle der
// NPC hat (siehe data/quests/location_greeting_overrides.json).
//
// Das Original setzt sie in den Anredeblock, hinter das "AN." und VOR den
// Verteiler:
//
//     ddd.twnj.prg 297 PRINT"AN.{13}":IFPEEK(49352)GOTO1200
//
// `49352` wird im Schloss gesetzt, wenn der Spieler dem Koenig die
// Koordinaten Mubraks verraet (ddd.twnc.prg Z. 2028, 2000 Goldstuecke
// Belohnung). Danach beantwortet in Mubrak **jeder** NPC jede Anrede mit
// derselben Zurueckweisung und beendet das Gespraech (`GOTO897`) -- ohne
// Abschiedsfloskel, denn Z. 880-896 wird uebersprungen.
//
// Deshalb steht die Pruefung NICHT bei den Dialogregeln: sie greift vor
// jeder Rollenauswertung und vor jedem Dienstleisterzweig.
class LocationGreetingOverrideCatalog : public RefCounted {
    DDD_CLASS(LocationGreetingOverrideCatalog, RefCounted)
public:
    inline static const String OVERRIDES_PATH = "res://data/quests/location_greeting_overrides.json"_s;

    static Array _load(String path = OVERRIDES_PATH);
    static Dictionary get_override(String location_id, Ref<GameFlagState> flag_state, String path = OVERRIDES_PATH);
    static TypedArray<String> messages_of(Dictionary override);
    static TypedArray<Int> page_breaks_of(Dictionary override);
};

}  // namespace ddd
