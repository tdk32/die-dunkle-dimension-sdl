// Uebersetzt aus scripts/quests/service_keyword_fallback.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordCatalog;
class LocationDialogueStep;

// Der Rueckfallweg der Dienstleistergespraeche in den Schluesselwort-
// verteiler (Abweichung Nr. 149).
//
// **Das Original hat pro NPC genau EINEN Verteiler** (Z. 400-449). Ein
// Dienstleisterwort wie `HEIL`, `ESSE` oder `KRAE` ist darin nur ein Zweig
// neben `NAME`, `BERU`, `GESU`, `WIED` und allem, was sonst an dieser Rolle
// haengt. Der Port hat fuer fuenf Dienstleister eine eigene Gespraechs-
// klasse gebaut, und die ERSETZT den Verteiler:
// `CityController._begin_*_conversation()` kehrt zurueck, bevor
// `_begin_npc_keyword_conversation()` ueberhaupt erreicht wird.
//
// Bei Haendlern (Nr. 112) und Zauberlehrern (Nr. 111) wurde das aufgeloest,
// indem der Zweig an den Verteiler gehaengt wurde (`attach_merchant()`).
// Fuer die fuenf uebrigen Rollen waere derselbe Umbau gross; dieser
// Rueckfallweg loest den Kern des Problems mit deutlich weniger Risiko:
// kennt die Dienstleisterklasse ein Wort nicht, fragt sie erst den
// Verteiler und antwortet erst dann mit "DAZU KANN ICH DIR NICHTS SAGEN."
//
// **Was hier ausdruecklich NICHT geht.** Nur Regeln ohne Tor werden
// beantwortet -- keine Kostenfrage, keine J/N-Kette, kein Quiz, keine
// Gegenstandsvergabe, kein Flag. Solche Regeln brauchen einen eigenen
// Eingabemodus, den die Dienstleisterklasse nicht hat; sie fallen weiterhin
// auf die Sammelabsage. Stand 2026-08-21 betrifft das genau eine Regel
// (`castle_king_01` `MUBR`), und die beantwortet `KingConversation` selbst.
//
// Belegstelle fuer den Kern des Befunds: `twng` Z. 412 `IFN$="OPEC"GOTO1120`
// -- der EINZIGE Verteilerzweig aller acht Stadttreiber ohne `IFH=`-
// Bedingung. Er gilt fuer jede Rolle in Ackbah, also auch fuer Heiler,
// Wirt, Kraeuterweib und Trainer. (Die Referenzauflage schreibt dort
// `RAST`; die G64 hat das Wort ersetzt, siehe Abweichung Nr. 171.)
class ServiceKeywordFallback : public RefCounted {
    DDD_CLASS(ServiceKeywordFallback, RefCounted)
public:
    // Felder, deren Vorhandensein eine Regel zu einer Zustandsaenderung oder zu
    // einer mehrstufigen Eingabe macht. Ihre Namen stehen hier vollstaendig,
    // damit eine neu hinzugefuegte Torart nicht stillschweigend durchrutscht --
    // wer ein Feld ergaenzt und diese Liste vergisst, bekommt eine halb
    // beantwortete Regel statt einer Absage.
    static const TypedArray<String>& GATE_FIELDS();

    static Ref<KeywordCatalog>& _catalog();
    static Int& _catalog_stamp();

    static Ref<KeywordCatalog> _shared_catalog();
    static bool has_gate(Dictionary rule);
    static TypedArray<String> lines_for(String location_id, String npc_id, String keyword);
    static String echo_for(String location_id, String npc_id, String keyword);
    static bool keeps_cursor_for(String location_id, String npc_id, String keyword);
    static Ref<LocationDialogueStep> echo_step(
        String location_id, String npc_id, String keyword, String preset_echo = ""_s, String default_echo = " "_s);
    static TypedArray<Int> page_breaks_for(String location_id, String npc_id, String keyword);
};

}  // namespace ddd
