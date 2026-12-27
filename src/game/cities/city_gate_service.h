// Uebersetzt aus scripts/cities/city_gate_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityGateData;
class CityMapData;
class CityNPCRuntimeState;

// Fuehrt die Torfreigabe aus Mubraks Stadtzoll aus (ddd.twnj.prg Z. 1010)
// und beantwortet die Vorabfrage aus Z. 1002. Reine Logik ohne Dialog --
// die Texte fuehrt CityGateConversation.
//
// Der Zoll ist **kein Weltflag, sondern Kartenzustand**: Z. 1002 prueft mit
// `IFPEEK(7385)<>21` das Tile selbst. Man zahlt bei jedem Besuch erneut.
// Genau deshalb speichert dieser Dienst nichts und setzt kein Flag -- ein
// Weltflag waere eine Erfindung.
//
// **BELEGT 2026-08-26 (Nr. 199.8).** Bis dahin war das eine Behauptung --
// `docs/mubrak_city_toll_analysis.md` raeumte selbst ein, dass sie nicht
// verifiziert ist, und aus `twnj` allein ist sie es auch nicht: der Treiber
// setzt beim Bezahlen kein Flag ausserhalb des Kartenpuffers und laedt ihn
// nicht. Die Kette steht in `konj`:
//
//   twna 414  ...PRINT"***  MUBRAK  ***":POKE2,9        Ortsindex 9
//   konj  60  IFI=3THENLOAD"DDD.MAP"+A$,8,1             laedt DDD.MAPJ neu
//
// `ddd.mapj.prg` laedt nach $1800 = 6144 und ist 1505 Byte gross, deckt
// also 6144-7648 ab -- und die Torfreigabe der Z. 1010 schreibt nach
// 7384-7387, mitten hinein. Der Kartenpuffer wird beim Betreten frisch von
// Diskette gefuellt, das Tor ist wieder zu.
//
// Anders als bei der Peep-Show-Luke (PeepShowService) muss hier **auch das
// `collision_grid` nachgezogen werden**: die Wachen treten dauerhaft zur
// Seite, der Weg bleibt offen, bis die Karte neu geladen wird.
// Ergebnis von `open()` -- fuer Tests und Debug-Ausgaben.
class CityGateService : public RefCounted {
    DDD_CLASS(CityGateService, RefCounted)
public:
    class Result : public RefCounted {
        DDD_CLASS(CityGateService::Result, RefCounted)
    public:
        bool applied = false;
        Int changed_tiles = 0;
        Int moved_npcs = 0;
        String blocked_reason;
    };

    static bool is_open(Ref<CityGateData> gate, Ref<CityMapData> map_data);
    static Ref<CityGateService::Result> open(
        Ref<CityGateData> gate, Ref<CityMapData> map_data,
        TypedArray<Ref<CityNPCRuntimeState>> npc_states = TypedArray<Ref<CityNPCRuntimeState>>());
    static bool _move_npc(TypedArray<Ref<CityNPCRuntimeState>> npc_states, String npc_id, Vector2i from, Vector2i to);
    static void _apply_npc_move(Ref<CityNPCRuntimeState> state, Vector2i to);
};

}  // namespace ddd
