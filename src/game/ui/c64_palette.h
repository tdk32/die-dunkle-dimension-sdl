// Uebersetzt aus scripts/ui/c64_palette.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Die 16 Farben des C64, wie das Original sie in `POKE`-Anweisungen adressiert.
//
// **Verbindliches Farbprofil des Projekts: dschwen.** Quelle ist
// `reverse-engineering-dschwen/res/palette.json` -- dieselbe Tabelle, mit der
// alle Grafiken extrahiert wurden (`palette_profile: "dschwen"` in
// assets/combat/tiles/combat_tiles.json und
// assets/combat/actors/combat_actors.json). Der Bildschirmblitz erscheint
// hinter eben diesen Grafiken und muss deshalb dieselben Werte benutzen.
//
// **Korrektur 2026-08-15 (Nr. 65).** Hier standen bis dahin die Werte der
// *Colodore*-Palette (Index 2 = `129, 51, 56`) unter der Ueberschrift „Werte
// aus dem dschwen-Profil". Die Behauptung war falsch: dschwen fuehrt fuer
// Index 2 `104, 55, 43`. Die Begruendung widerlegte sich damit selbst -- sie
// rechtfertigte die Wahl mit der Uebereinstimmung zum Kampf-Tilemanifest,
// stimmte aber gerade mit diesem nicht ueberein. Ein rotes Dungeon-Monster
// wurde in Colodore-Rot eingefaerbt, waehrend die Kachel daneben
// dschwen-Rot zeigte.
//
// Die drei uebrigen Farbtabellen im Projekt:
//
//   scripts/dungeon3d/dungeon_monster_graphics.gd  delegiert seit Nr. 65 hierher
//   scripts/boot/original_intro_scroller.gd        seit Nr. 65 dieselbe Tabelle
//   scripts/map/map_tile_palette.gd                gar keine C64-Palette,
//                                                  sondern Debug-Platzhalter
//                                                  je Kachel-ID (bleibt)
class C64Palette : public RefCounted {
    DDD_CLASS(C64Palette, RefCounted)
public:
    // Index = Farbwert, den das Original nach $D020/$D021 schreibt.
    // Werte 1:1 aus reverse-engineering-dschwen/res/palette.json.
    static const TypedArray<Color>& COLORS();
    // Die Register, die das Original fuer Rahmen und Hintergrund pokt.
    static constexpr Int BORDER_REGISTER = 53280;      // $D020
    static constexpr Int BACKGROUND_REGISTER = 53281;  // $D021
    // Die PETSCII-Farbsteuerbytes, wie sie in jedem `PRINT` des Originals
    // stehen -- Byte -> Registerwert.
    //
    // **Warum das hier steht (Abweichung Nr. 283):** eine Farbe im Port war
    // bisher entweder eine benannte Konstante (`CYAN_MESSAGE_COLOR`) oder das
    // Ergebnis einer Sprecherrolle. Beides ist eine Uebersetzung, und beim
    // Uebersetzen geht die Quelle verloren -- `twnq` Z. 2130 sagt `{9F}`, und
    // ob daraus im Port Cyan wird, war nur noch am Ergebnis pruefbar. Mit
    // dieser Tabelle steht die Originalangabe selbst im Code: wer die Zeile
    // liest, sieht das Steuerbyte, das in der `.prg` steht.
    //
    // Die Zuordnung ist die Standardtabelle des C64. Vier ihrer Eintraege sind
    // im Projekt **live gemessen** und stimmen: `{96}` hellrot (10, Nr. 286),
    // `{99}` hellgruen (13), `{9F}` cyan (3) und `{9E}` gelb (7) -- siehe die
    // Farbkonstanten von IngameScreen.
    static const Dictionary& PETSCII_COLOR_CODES();

    static Color color(Int index);
    static Int color_index_for_petscii(Int code);
    static Color petscii(Int code);
};

}  // namespace ddd
