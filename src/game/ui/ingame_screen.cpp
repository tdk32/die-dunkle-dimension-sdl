#include "game/ui/ingame_screen.h"

#include "game/audio/original_audio_controller.h"
#include "game/core/original_timing.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_map_name_banner.h"
#include "game/ui/ddd_player_status_panel.h"

namespace ddd {

void IngameScreen::_onready() {
    Node2D::_onready();
    _background = cast<ColorRect>(get_node_or_null("Background"_s));
    _paper_flash = cast<ColorRect>(get_node_or_null("PaperFlash"_s));
    _map_border = cast<NinePatchRect>(get_node_or_null("BorderLayer/MapBorder"_s));
    _status_border = cast<NinePatchRect>(get_node_or_null("BorderLayer/StatusBorder"_s));
    _status_corner_mask = cast<ColorRect>(get_node_or_null("BorderLayer/StatusCornerMask"_s));
    _map_name_banner = cast<DddMapNameBanner>(get_node_or_null("BorderLayer/MapNameBanner"_s));
    _compass_banner = cast<DddMapNameBanner>(get_node_or_null("BorderLayer/CompassBanner"_s));
    _game_viewport_container = cast<Node2D>(get_node_or_null("ContentRoot/GameViewportContainer"_s));
    _status_panel_container = cast<Control>(get_node_or_null("ContentRoot/StatusPanelContainer"_s));
    _inventory_overview_container = cast<Control>(get_node_or_null("ContentRoot/InventoryOverviewContainer"_s));
    _inventory_overview_body_label = cast<DddBitmapLabel>(get_node_or_null("ContentRoot/InventoryOverviewContainer/BodyLabel"_s));
    _message_label = cast<DddBitmapLabel>(get_node_or_null("ContentRoot/MessageArea/MessageLabel"_s));
    _corner_marker_label = cast<DddBitmapLabel>(get_node_or_null("ContentRoot/StatusLine/StatusLineLabel"_s));
    _prompt_label = cast<DddBitmapLabel>(get_node_or_null("ContentRoot/MessageArea/PromptLabel"_s));
    _status_line_label = cast<DddBitmapLabel>(get_node_or_null("ContentRoot/StatusLine/StatusLineLabel"_s));
    _debug_overlay = cast<Control>(get_node_or_null("DebugOverlay"_s));
    _debug_label = cast<Label>(get_node_or_null("DebugOverlay/DebugLabel"_s));
}

const Color& IngameScreen::BLOCKED_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[10];
    return value;
}

const Color& IngameScreen::LIGHT_GREEN_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[13];
    return value;
}

const Color& IngameScreen::CYAN_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[3];
    return value;
}

const Color& IngameScreen::SWAMP_GAS_MESSAGE_COLOR() {
    static const Color value = LIGHT_GREEN_MESSAGE_COLOR();
    return value;
}

const Color& IngameScreen::YELLOW_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[7];
    return value;
}

const Color& IngameScreen::FLEE_PENALTY_COLOR() {
    static const Color value = YELLOW_MESSAGE_COLOR();
    return value;
}

const Color& IngameScreen::MISS_MESSAGE_COLOR() {
    static const Color value = BLOCKED_MESSAGE_COLOR();
    return value;
}

const Color& IngameScreen::PURPLE_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[4];
    return value;
}

const Color& IngameScreen::PARRY_MESSAGE_COLOR() {
    static const Color value = PURPLE_MESSAGE_COLOR();
    return value;
}

const Color& IngameScreen::PROMPT_COLOR() {
    static const Color value = FLEE_PENALTY_COLOR();
    return value;
}

const Color& IngameScreen::DIGIT_PLACEHOLDER_COLOR() {
    static const Color value = C64Palette::COLORS()[6];
    return value;
}

const Color& IngameScreen::ORANGE_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[8];
    return value;
}

const Color& IngameScreen::SPELL_CONCENTRATION_COLOR() {
    static const Color value = ORANGE_MESSAGE_COLOR();
    return value;
}

const Color& IngameScreen::LIGHT_BLUE_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[14];
    return value;
}

const Color& IngameScreen::MEDIUM_GREY_MESSAGE_COLOR() {
    static const Color value = C64Palette::COLORS()[12];
    return value;
}

const Dictionary& IngameScreen::_LINE_COLOR_OVERRIDES() {
    static const Dictionary value = dict({
        {"DANEBEN!"_s, MISS_MESSAGE_COLOR()},
        {"DU PARIERST."_s, PARRY_MESSAGE_COLOR()},
        {"-RICHTUNG? "_s, PROMPT_COLOR()},  // **ENTFALLEN 2026-08-26 (Nr. 194).** Hier stand
                                            // `"OK, SPEICHERE...": BLOCKED_MESSAGE_COLOR` mit Beleg aus `twna`
                                            // Z. 462 -- der Zeile UNSERER Auflage. Der Port folgt beim Speichern
                                            // der G64 (Speicherplatzabfrage seit 2026-08-19), und deren Z. 614
                                            // druckt ohne eigenes Farbbyte, also weiss. Der Eintrag war damit ein
                                            // toter Rueckfallwert, der eine falsche Farbe behauptet haette, sobald
                                            // jemand den alten Text wieder benutzt.

        {"-WELCHER? "_s, PROMPT_COLOR()},
        {"-WELCHE? (A-S) "_s, PROMPT_COLOR()},  // Ruestungswechsel im Dungeon (`ddd.twnm.prg`/`ddd.twnp.prg` Z. 3100,
                                                // Farbbyte $9E wie bei der Waffenzeile).

        {"-WELCHE? (A-G) "_s, PROMPT_COLOR()},  // Zaubermenue (`twna` Z. 294-306, `twnm`/`twnp` Z. 4020-4110). Der
                                                // Zaubername selbst bleibt weiss -- Z. 295 druckt ihn ohne eigenes
                                                // Farbbyte hinter das `{05}` der Eingabeaufforderung. Alles andere hat
                                                // eines, und zwar in allen sechs Treibern dasselbe (byteweise
                                                // nachgezaehlt, siehe docs/status_panel_analysis.md Abschnitt 0 zur
                                                // Methode):
                                                //
                                                //   {81} DU KONZENTRIERST / DICH...   orange
                                                //   {9F} ES GELINGT!                  cyan
                                                //   {96} GELINGT NICHT! / WOZU JETZT? / KANNST DU NICHT!   hellrot
                                                //   {9E} KEINER                       gelb
                                                //
                                                // Dazu die Sperrmeldungen, alle in Hellrot -- entweder mit eigenem
                                                // {96} oder als Folgezeile, die es erbt (eine PETSCII-Farbe gilt bis
                                                // zur naechsten):
                                                //
                                                //   {96} ZU WENIG / INGREDENZIEN!        twna 298, twnm/twnp 4045
                                                //   {96} NICHT GENUG / ASTRALENERGIE!    twna 303, twnm/twnp 4085
                                                //   {96} ZU WENIG / ASTRALENERGIE!       twnk/twnl/twnq 3008
                                                //   {96} DU KANNST DEN / SPRUCH NICHT!   twnk/twnl/twnq 3006
                                                //
                                                // Jede dieser Zeilen kommt im ganzen Spiel NUR mit dieser einen Farbe
                                                // vor (ueber alle Treiber gezaehlt). Aehnlich aussehende Zeilen sind
                                                // andere Zeichenketten und deshalb kein Konflikt: `INGREDENZIEN:` mit
                                                // Doppelpunkt ist die weisse Inventurueberschrift (twnm/twnp 14120),
                                                // `INGREDENZIEN.%` gehoert einem Haendlergespraech (twni 3010) und
                                                // `ASTRALENERGIE` ohne Ausrufezeichen steht mitten in einem Satz des
                                                // Zauberlehrers (twnk 2302).

        {"ZU WENIG"_s, MISS_MESSAGE_COLOR()},
        {"NICHT GENUG"_s, MISS_MESSAGE_COLOR()},
        {"ASTRALENERGIE!"_s, MISS_MESSAGE_COLOR()},
        {"INGREDENZIEN!"_s, MISS_MESSAGE_COLOR()},
        {"DU KANNST DEN"_s, MISS_MESSAGE_COLOR()},
        {"SPRUCH NICHT!"_s, MISS_MESSAGE_COLOR()},  // Die einzige Ausnahme, und zwar eine belegte: `ZU WENIG ZUTATEN`
                                                    // (twnk/twnl/twnq Z. 3010) traegt KEIN eigenes Farbbyte, und der Weg
                                                    // dorthin fuehrt an Z. 3006/3008 vorbei. Die letzte gesetzte Farbe
                                                    // stammt aus der J/N-Abfrage Z. 971 (`PRINTU$"{99}"`), also
                                                    // HELLGRUEN -- nicht Hellrot wie die anderen Sperrmeldungen.

        {"ZU WENIG ZUTATEN"_s, LIGHT_GREEN_MESSAGE_COLOR()},
        {"DU KONZENTRIERST"_s, SPELL_CONCENTRATION_COLOR()},
        {"DICH..."_s, SPELL_CONCENTRATION_COLOR()},
        {"ES GELINGT!"_s, CYAN_MESSAGE_COLOR()},
        {"GELINGT NICHT!"_s, MISS_MESSAGE_COLOR()},
        {"WOZU JETZT?"_s, MISS_MESSAGE_COLOR()},
        {"KANNST DU NICHT!"_s, MISS_MESSAGE_COLOR()},
        {"KEINER"_s, PROMPT_COLOR()},  // Ausgang der beiden Ego-3D-Dungeons (`twnm`/`twnp` Z. 950,
                                       // `{9E}NACH DRAUSSEN. `). Sie laeuft als gewoehnliche Rundenmeldung
                                       // durch show_message() und kann ihre Farbe deshalb nur hier bekommen --
                                       // anders als der Abschied des Drachenhorts (`twnn` Z. 5100), der
                                       // ebenfalls gelb ist, aber vom Controller direkt gefaerbt gedruckt wird
                                       // (DragonLairController.LEAVE_MESSAGE_LINES).

        {"NACH DRAUSSEN."_s, PROMPT_COLOR()},  // "NICHT HIER!" traegt an JEDER Fundstelle dasselbe `{96}` wie
                                               // BLOCKIERT!: `twnm`/`twnp` Z. 900 (Klettern ohne Leiter) und `twna`
                                               // Z. 56 (Landung der Feuerechse auf einer verbotenen Kachel). Andere
                                               // Fundstellen hat der Text in keinem der 18 Treiber -- ein globaler
                                               // Eintrag ist deshalb kein Kompromiss, sondern die vollstaendige Regel.

        {"NICHT HIER!"_s, MISS_MESSAGE_COLOR()},  // Die drei Meldungsgruppen der beiden Ego-3D-Dungeons, die ueber
                                                  // `DungeonTurnResult.messages` und damit ueber show_message() laufen.
                                                  // Sie standen bis 2026-08-24 weiss auf dem Schirm (Abweichung Nr. 179,
                                                  // live gemessen: "RUMMS!" und "DAS LICHT IST / VERBRAUCHT!" in der
                                                  // Schatzhoehle):
                                                  //
                                                  //   212 IFPEEK(J)=1OR(PEEK(J)=2ANDT=.)THENSYS5681:PRINT"{96}RUMMS!{13}"…
                                                  //   214 IFPEEK(J)=5ANDT=.THENSYS5681:PRINT"{96}DIE TÜR LÄSST{13}":
                                                  //       SYS5681:PRINT"SICH NICHT{13}
                                                  //   216 IFPEEK(J)=5ANDT=.THENSYS5681:PRINT"ÖFFNEN.{13}":GOTO100
                                                  //   220 P=J:GOSUB30000:T=.:IFF=1THENSYS5681:PRINT"{9A}DAS LICHT IST{13}":
                                                  //       SYS5681:PRINT"VERBRAUCHT!{13}
                                                  //
                                                  // "SICH NICHT", "ÖFFNEN." und "VERBRAUCHT!" tragen kein eigenes
                                                  // Farbbyte -- sie erben es von der Zeile davor (eine PETSCII-Farbe gilt
                                                  // bis zur naechsten, siehe [[reference_a_petscii_colour_lasts_until_the_next_one]]).
                                                  //
                                                  // Alle sechs Zeichenketten kommen im ganzen Spiel genau zweimal vor
                                                  // (`twnm` und `twnp`, ueber alle achtzehn Treiber nachgezaehlt) und dort
                                                  // mit genau dieser einen Farbe -- dieselbe Begruendung wie bei
                                                  // "NICHT HIER!" darueber.

        {"RUMMS!"_s, MISS_MESSAGE_COLOR()},
        {"DIE TÜR LÄSST"_s, MISS_MESSAGE_COLOR()},
        {"SICH NICHT"_s, MISS_MESSAGE_COLOR()},
        {"ÖFFNEN."_s, MISS_MESSAGE_COLOR()},
        {"DAS LICHT IST"_s, LIGHT_BLUE_MESSAGE_COLOR()},
        {"VERBRAUCHT!"_s, LIGHT_BLUE_MESSAGE_COLOR()},  // Abweichung Nr. 243: die Schatzhoehle. Von 108 `SYS5681:PRINT`-Zeilen
                                                        // in `twnm` tragen 45 ein fuehrendes Farbbyte; der Port zeigte den
                                                        // BENUTZE-Zweig und den Raumtext bis 2026-09-01 einfarbig weiss.
                                                        //
                                                        // **Jede dieser Zeichenketten ist ueber alle achtzehn Treiber geprueft**
                                                        // und kommt dort nur mit dieser einen Farbe vor -- verglichen wurde die
                                                        // VOLLSTAENDIGE Meldungszeile, wie sie auch hier nachgeschlagen wird,
                                                        // nicht ein Teilstring. Drei Zeilen der Szene sind deshalb NICHT hier:
                                                        // "DER SPLITTER" (vier Fundstellen in drei Farben), "HERAB!" (auch die
                                                        // Saeurefalle Z. 5241, hellgrau) und "HAST DU NICHT!" (twnj Z. 4129
                                                        // erbt Hellgruen aus Z. 4128) -- siehe Nr. 243.2.
                                                        //
                                                        // Eine geerbte Farbe ist nur im DURCHLAUFENDEN Fluss sicher. Alle
                                                        // Zeilen ohne eigenes Farbbyte stehen hier unmittelbar hinter ihrem
                                                        // Setzer, und keine von ihnen ist Sprungziel (nachgezaehlt). Die
                                                        // Gegenprobe dazu ist Z. 5700, siehe DungeonTurnProcessor.
                                                        //
                                                        //   5360 {96} NICHT JETZT                                    hellrot
                                                        //   5420 {9F} DIE TÜR ÖFFNET / SICH!                         cyan
                                                        //   5510 {9C} DU SPIELST EINEN / TON AN.                     purpur
                                                        //   5524 {9E} (DER SPLITTER) / REAGIERT!                     gelb
                                                        //   5534 {9F} ER SCHWEBT / (HERAB!)                          cyan
                                                        //   5550 {9E} DU NIMMST DEN / SPLITTER!                      gelb
                                                        //   5610 {9F} DU BETRITTST / … / RIESENLINDWURMS.            cyan
                                                        //   5615 {9E} DU FINDEST 500 / GOLDSTÜCKE!                   gelb
                                                        //   5618 {9F} DANN BEMERKST DU / … / DES.                    cyan
                                                        //   5621 {9F} ES IST DER  / … / ZERBRECHLICH!                cyan

        {"NICHT JETZT"_s, MISS_MESSAGE_COLOR()},
        {"DIE TÜR ÖFFNET"_s, CYAN_MESSAGE_COLOR()},
        {"SICH!"_s, CYAN_MESSAGE_COLOR()},
        {"DU SPIELST EINEN"_s, PURPLE_MESSAGE_COLOR()},
        {"TON AN."_s, PURPLE_MESSAGE_COLOR()},
        {"REAGIERT!"_s, YELLOW_MESSAGE_COLOR()},
        {"ER SCHWEBT"_s, CYAN_MESSAGE_COLOR()},
        {"DU NIMMST DEN"_s, YELLOW_MESSAGE_COLOR()},
        {"SPLITTER!"_s, YELLOW_MESSAGE_COLOR()},  // Der Raumtext. `DU BETRITTST` mit zwei T ist die G64-Fassung, der der
                                                  // Port folgt (Nr. 173) -- belegt ist die Farbe an `twnp` Z. 5610, das
                                                  // sie schon in der Referenzauflage richtig schreibt.

        {"DU BETRITTST"_s, CYAN_MESSAGE_COLOR()},
        {"EINEN GRÖSSEREN"_s, CYAN_MESSAGE_COLOR()},
        {"RAUM - DAS"_s, CYAN_MESSAGE_COLOR()},
        {"SCHATZLAGER DES"_s, CYAN_MESSAGE_COLOR()},
        {"RIESENLINDWURMS."_s, CYAN_MESSAGE_COLOR()},
        {"DU FINDEST 500"_s, YELLOW_MESSAGE_COLOR()},
        {"GOLDSTÜCKE!"_s, YELLOW_MESSAGE_COLOR()},
        {"DANN BEMERKST DU"_s, CYAN_MESSAGE_COLOR()},
        {"AN DER DECKE"_s, CYAN_MESSAGE_COLOR()},
        {"ETWAS GLITZERN-"_s, CYAN_MESSAGE_COLOR()},  // Kurz genug, um irgendwann zu kollidieren -- heute ist `DES.` in allen
                                                      // achtzehn Treibern eine einzige Zeile (twnm Z. 5619). Wer eine zweite
                                                      // baut, prueft diesen Eintrag mit.

        {"DES."_s, CYAN_MESSAGE_COLOR()},
        {"ES IST DER "_s, CYAN_MESSAGE_COLOR()},
        {"KRISTALLSPLIT-"_s, CYAN_MESSAGE_COLOR()},
        {"TER. DU ERKENNST"_s, CYAN_MESSAGE_COLOR()},
        {"IHN GLEICH WIE-"_s, CYAN_MESSAGE_COLOR()},
        {"DER. ABER ER"_s, CYAN_MESSAGE_COLOR()},
        {"HÄNGT ZU HOCH"_s, CYAN_MESSAGE_COLOR()},
        {"FÜR DICH UND"_s, CYAN_MESSAGE_COLOR()},
        {"NACH IHM ZU WER-"_s, CYAN_MESSAGE_COLOR()},
        {"FEN? ER IST"_s, CYAN_MESSAGE_COLOR()},
        {"ZERBRECHLICH!"_s, CYAN_MESSAGE_COLOR()},  // Die Reaktion der magischen Tuer auf die Drachenschuppenruestung
                                                    // (`twnm` Z. 6207-6212, DungeonDoorService.MSG_MAGIC_ARMOR_REACTION_*).
                                                    // Z. 6207 setzt `{9F}`, alles bis Z. 6212 erbt es im durchlaufenden
                                                    // Fluss, und keine der Zeilen ist Sprungziel.
                                                    //
                                                    // **Der Block kam nur ueber eine Gegenprobe dazu**, nicht aus der
                                                    // Analyse: `RIESENLINDWURMS.` steht sowohl im Raumtext (Z. 5611) als
                                                    // auch hier (Z. 6210). Der Eintrag fuer den Raumtext haette diese eine
                                                    // Zeile mitten in einer sonst weissen Meldung eingefaerbt. Wer eine
                                                    // Zeile hier eintraegt, sucht deshalb ihre ANDEREN Anzeigestellen im
                                                    // Port -- nicht nur ihre Fundstellen im Original.
                                                    //
                                                    // **Zwei Zeilen des Blocks fehlen und lassen ihn lueckenhaft** (siehe
                                                    // Nr. 243.5): `AUS DRACHEN-` traegt in `twnn` Z. 6090 Hellgruen, und
                                                    // `MAG. RÜSTUNG` kommt im Original aus der Ruestungstabelle (`W$(25)`)
                                                    // und nicht aus einem PRINT-Literal -- der Sweep kann sie also gar
                                                    // nicht pruefen, und in der Inventur steht derselbe Name in einer
                                                    // anderen Farbe.

        {"DU TRÄGST DIE"_s, CYAN_MESSAGE_COLOR()},
        {"SCHUPPEN. DIE"_s, CYAN_MESSAGE_COLOR()},
        {"TÜR REAGIERT AUF"_s, CYAN_MESSAGE_COLOR()},
        {"DIE ANGEBLICHE"_s, CYAN_MESSAGE_COLOR()},
        {"ANNÄHERUNG DES"_s, CYAN_MESSAGE_COLOR()},
        {"ES ERSCHEINT"_s, CYAN_MESSAGE_COLOR()},
        {"EIN SCHLÜSSEL-"_s, CYAN_MESSAGE_COLOR()},
        {"LOCH IN FORM"_s, CYAN_MESSAGE_COLOR()},
        {"EINER DRACHEN-"_s, CYAN_MESSAGE_COLOR()},
        {"KRALLE."_s, CYAN_MESSAGE_COLOR()},  // **Burg Kroloc kam auf demselben Weg dazu wie der Ruestungsblock.**
                                              // `DU BETRITTST` und `EINEN GRÖSSEREN` stehen im Schatzlager (`twnm`
                                              // Z. 5610) UND im Grufteintritt (`twnp` Z. 5610,
                                              // KrolocCryptCombatService.MSG_ENTER_1) -- die Eintraege oben haetten
                                              // die ersten zwei Zeilen dieser Meldung eingefaerbt und die restlichen
                                              // drei weiss gelassen.
                                              //
                                              // `twnp` Z. 5610 setzt ebenfalls `{9F}`, Z. 5611 und Z. 5616 erben es im
                                              // durchlaufenden Fluss, und keine der beiden ist Sprungziel. Die
                                              // Meldung ist damit vollstaendig.

        {"RAUM - DIE"_s, CYAN_MESSAGE_COLOR()},
        {"GRUFT DES GRAFEN"_s, CYAN_MESSAGE_COLOR()},
        {"KROLOC!"_s, CYAN_MESSAGE_COLOR()},
        {"DER GRAF GREIFT"_s, CYAN_MESSAGE_COLOR()},
        {"DICH SOFORT AN!"_s, CYAN_MESSAGE_COLOR()},  // Und noch eine Stufe weiter: `DER GRAF GREIFT` steht auch in
                                                      // MSG_COUNT_ATTACKS (`twnp` Z. 5631, der Angriff in jeder Kampfrunde).
                                                      // Auch dort `{9F}`, mit eigenem Farbbyte -- Z. 5631 ist achtfaches
                                                      // Sprungziel, was ohne eigenes Byte ein Problem gewesen waere.

        {"DICH AN!"_s, CYAN_MESSAGE_COLOR()},  // Burg Kroloc, zweiter Durchgang (Nr. 243.6). Aufgenommen sind nur
                                               // Bloecke, die VOLLSTAENDIG belegt sind -- eine halb gefaerbte Meldung
                                               // waere schlechter als eine weisse.
                                               //
                                               //   5380-5382 {9E} DU STÖSST DEM / GRAFEN KROLOC / DEN EICHENDOLCH /
                                               //                  GENAU IN SEIN / UNTOTES HERZ!      gelb
                                               //   5632      {96} ER VERFEHLT.                       hellrot
                                               //   5634      {96} ER TRIFFT DICH!                    hellrot
                                               //   5641      {96} DU VERFEHLST.                      hellrot
                                               //   6207/6208 {9F} OB SIE WOHL VER- / SCHLOSSEN IST?  cyan
                                               //   6211/6212 {9F} NEIN, EIN DRUCK / … / SCHWINGT AUF… cyan
                                               //
                                               // Keine dieser Programmzeilen ist Sprungziel, die geerbten Farben sind
                                               // also belegt.

        {"DU STÖSST DEM"_s, YELLOW_MESSAGE_COLOR()},
        {"GRAFEN KROLOC"_s, YELLOW_MESSAGE_COLOR()},
        {"DEN EICHENDOLCH"_s, YELLOW_MESSAGE_COLOR()},
        {"GENAU IN SEIN"_s, YELLOW_MESSAGE_COLOR()},
        {"UNTOTES HERZ!"_s, YELLOW_MESSAGE_COLOR()},
        {"ER VERFEHLT."_s, MISS_MESSAGE_COLOR()},
        {"ER TRIFFT DICH!"_s, MISS_MESSAGE_COLOR()},
        {"DU VERFEHLST."_s, MISS_MESSAGE_COLOR()},
        {"OB SIE WOHL VER-"_s, CYAN_MESSAGE_COLOR()},
        {"SCHLOSSEN IST?"_s, CYAN_MESSAGE_COLOR()},
        {"NEIN, EIN DRUCK"_s, CYAN_MESSAGE_COLOR()},
        {"AUF DIE KLINKE,"_s, CYAN_MESSAGE_COLOR()},
        {"UND DIE TÜR"_s, CYAN_MESSAGE_COLOR()},
        {"SCHWINGT AUF..."_s, CYAN_MESSAGE_COLOR()}  // **Vier Bloecke bleiben draussen**, jeder mit belegtem Grund -- und
                                                     // zwei davon haetten der Sweep-Ausgabe nach eingetragen gehoert.
                                                     //
                                                     // **NACHTRAG 2026-09-03 (Nr. 243.7): sie sind jetzt gebaut**, aber nicht
                                                     // hier. Sie laufen ueber `DungeonTurnResult.message_color_indices` --
                                                     // einen Farbkanal AN DER MELDUNG statt an der Zeile. Was unten steht,
                                                     // bleibt die Begruendung dafuer, warum die Tabelle sie nicht fassen
                                                     // kann; sie gilt unveraendert.
                                                     //
                                                     // `ATTACKIERE` / `GRAF KROLOC` (Z. 5640) meldet der Sweep als hellrot,
                                                     // weil Z. 5634 davorsteht. Z. 5640 ist aber SPRUNGZIEL (Z. 5623), und
                                                     // der Weg dorthin fuehrt ueber den Schleifenkopf Z. 5620
                                                     // (`PRINT"{05}@{C7}{9D}";`) -- die Zeile ist WEISS, wie jedes andere
                                                     // Aktionswort. Dasselbe gilt fuer `DU VERLÄSST` / `DIE GRUFT.`
                                                     // (Z. 5700, zwei Eingaenge, beide ueber ein `{05}`).
                                                     //
                                                     // `DER VAMPIRGRAF` traegt zwei Farben (Z. 5642 purpur, Z. 5644
                                                     // hellblau) -- damit blieben `MSG_ATTACK_PARRIED` und
                                                     // `MSG_SPELL_ABSORBED` je halb gefaerbt.
                                                     //
                                                     // `DU FINDEST EINEN` / `DU FINDEST EINE` gibt es im Original nicht als
                                                     // PRINT-LITERAL: Z. 6000 endet auf `PRINT"{9E}DU FINDEST";` -- mit
                                                     // Semikolon --, und Z. 6020/6030 haengen `" EINEN"`/`" EINE"` an. Der
                                                     // Farbsweep kann die Zeile deshalb nicht pruefen.
                                                     //
                                                     // **KORREKTUR 2026-09-03:** hier stand "Der Port fasst sie anders
                                                     // zusammen". Das ist falsch. Auf dem Schirm steht genau eine Zeile
                                                     // `DU FINDEST EINEN` und darunter `GEHEIMGANG!`, und
                                                     // `DungeonDoorService.MSG_FOUND_SECRET_LINES` bildet das Zeichen fuer
                                                     // Zeichen ab. Nicht der Umbruch war das Hindernis, sondern nur die
                                                     // Pruefbarkeit -- die Farbe selbst ist aus Z. 6000 eindeutig gelb
                                                     // (Nr. 243.7).
                                                     // Z. 5633 `PRINT"{9C}DU PARIERST.{13}"` bestaetigt nebenbei den
                                                     // aeltesten Eintrag dieser Tabelle: Violett, unabhaengig erhoben.
    });
    return value;
}

const Color& IngameScreen::BORDER_COLOR() {
    static const Color value = C64Palette::COLORS()[14];
    return value;
}

// Der Bildschirmblitz haengt am Klang, nicht an einer eigenen Animation: im
// Original setzt dieselbe BASIC-Zeile SID und Bildschirmfarbe. Die Zeitachse
// steckt im Effekt (SidEffectRenderResult.flash_steps). Bis Nr. 512 verband
// sich jeder Ort selbst, und die Weltkarte war vergessen.
void IngameScreen::_enter_tree() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr) {
        return;
    }
    if (!audio->screen_flash_changed.is_connected(method(this, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s))) {
        audio->screen_flash_changed.connect(method(this, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s));
    }
    if (!audio->screen_flash_finished.is_connected(method(this, &IngameScreen::reset_screen_flash, "reset_screen_flash"_s))) {
        audio->screen_flash_finished.connect(method(this, &IngameScreen::reset_screen_flash, "reset_screen_flash"_s));
    }
}

// Der geteilte Klangcontroller ueberlebt den Szenenwechsel, die Verbindung zu
// DIESEM Bildschirm darf das nicht.
void IngameScreen::_exit_tree() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    if (audio == nullptr) {
        return;
    }
    if (audio->screen_flash_changed.is_connected(method(this, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s))) {
        audio->screen_flash_changed.disconnect(method(this, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s));
    }
    if (audio->screen_flash_finished.is_connected(method(this, &IngameScreen::reset_screen_flash, "reset_screen_flash"_s))) {
        audio->screen_flash_finished.disconnect(method(this, &IngameScreen::reset_screen_flash, "reset_screen_flash"_s));
    }
}

void IngameScreen::_ready() {
    _load_text_output_settings();
    _configure_background();
    _configure_borders();
    _message_lines = _padded_start_lines();
    _message_line_colors = _padded_start_colors();
    _message_line_color_splits = _padded_start_splits();
    _message_line_colors_secondary = _padded_start_colors();
    _message_line_color_splits_second = _padded_start_splits();
    _message_line_colors_tertiary = _padded_start_colors();
    _message_line_highlights.clear();
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
    if (_debug_overlay != nullptr) {
        _debug_overlay->visible = false;
    }
    if (_message_label != nullptr) {
        _message_label->set_animated_cursor_codepoint(CURSOR_FOLLOWUP_GLYPH.unicode_at(0));
    }
}

Ref<Node2D> IngameScreen::get_game_viewport_container() {
    return _game_viewport_container;
}

// Das Textfenster als Container (ContentRoot/MessageArea, Spalte 24 / Zeile 11,
// 16 Zeichen breit). Wird gebraucht, um dort etwas anderes als Text
// einzublenden -- der Schriftzug des Schaedelfeste-Abspanns liegt als Bild vor.
Ref<Control> IngameScreen::get_message_area_container() {
    return cast<Control>(get_node_or_null("ContentRoot/MessageArea"_s));
}

Ref<Control> IngameScreen::get_status_panel_container() {
    return _status_panel_container;
}

Ref<DddPlayerStatusPanel> IngameScreen::get_status_panel() {
    return cast<DddPlayerStatusPanel>(_status_panel_container);
}

// Unterbricht die obere Kartenrahmenkante mit dem originalgetreuen
// Namensbanner (siehe DddMapNameBanner-Klassendoku, Dungeon-Ortsname z.B.
// "GEWOELBE 1"). Leerer Text (Standard, Aussenwelt/Staedte) zeigt wieder
// die durchgehende Kante. Von Dungeon3DController beim Betreten/Wechseln
// einer Ebene aufgerufen; wird beim Verlassen (Rueckkehr zur Weltkarte)
// nie erneut gesetzt, weil dort eine eigene, banner-lose IngameScreen-
// Instanz verwendet wird.
void IngameScreen::set_map_name_banner(String banner_text) {
    if (_map_name_banner != nullptr) {
        _map_name_banner->set_text(banner_text);
    }
}

// Kompassanzeige in der UNTEREN Kartenkante (`ddd.twnm.prg` Z. 300, siehe
// docs/navigation_aids_sextant_and_compass.md): dieselbe
// Endkappen-Unterbrechung wie oben, nur schmaler und mit der aktuellen
// Himmelsrichtung. Leerer Text (kein Kompass im Gepaeck, ausserhalb von
// Dungeons) zeigt wieder die durchgehende Kante -- genau wie im Original,
// wo Z. 300 ohne Flag 49354 gar nichts druckt.
void IngameScreen::set_compass_banner(String direction_text) {
    if (_compass_banner != nullptr) {
        _compass_banner->set_text(direction_text);
    }
}

String IngameScreen::get_map_name_banner_text() {
    return _map_name_banner != nullptr ? _map_name_banner->text : ""_s;
}

String IngameScreen::get_compass_banner_text() {
    return _compass_banner != nullptr ? _compass_banner->text : ""_s;
}

// Originalgetreu (DDD-Quellcode.bas GOSUB540 Z. 540-566,
// docs/inventory_system_analysis.md Abschnitt 2): die schreibgeschuetzte
// Inventuranzeige ersetzt voruebergehend die Statuswerte im rechten
// Fenster -- NICHT den 12-Zeilen-Textbereich.
//
// KORRIGIERT 2026-08-12 (Live-Vergleich im Original): der frueher hier
// uebergebene `title` ("INVENTUR") ist entfallen. Das Original druckt das
// Wort mit einem schmucklosen `PRINT` ins TEXTFENSTER, nicht als
// Ueberschrift der rechten Spalte -- der Seiteninhalt beginnt dort direkt in
// der obersten Zeile. Belegt am Bildschirmspeicher des laufenden Originals.
void IngameScreen::show_inventory_overview_page(TypedArray<String> body_lines) {
    if (_inventory_overview_container == nullptr) {
        return;
    }
    if (_status_panel_container != nullptr) {
        _status_panel_container->visible = false;
    }
    _inventory_overview_container->visible = true;
    if (_inventory_overview_body_label != nullptr) {
        _inventory_overview_body_label->set_text("\n"_s.join(PackedStringArray(body_lines)));
    }
}

// Stellt den normalen Statusbereich vollstaendig wieder her (Korrekturauftrag).
// Die Statuswerte selbst wurden waehrend der Anzeige nie veraendert, nur
// verdeckt (StatusPanelContainer bleibt durchgehend an
// GameState.character_updated gebunden) -- einfaches Sichtbarmachen genuegt.
void IngameScreen::hide_inventory_overview() {
    if (_inventory_overview_container != nullptr) {
        _inventory_overview_container->visible = false;
    }
    if (_status_panel_container != nullptr) {
        _status_panel_container->visible = true;
    }
}

// Zentrale Meldungs-API (siehe docs/ingame_screen_implementation.md
// Abschnitt "Meldungsbereich"). Controller greifen nie direkt auf Labels
// zu, sondern rufen ausschliesslich diese Methoden auf.
//
// Originalgetreues 12-Zeilen-Scrolling-Log (siehe MESSAGE_LOG_LINE_COUNT,
// docs/ingame_screen_layout_analysis.md Abschnitt 5 und 10.3, beides auf
// Nutzerhinweis ergaenzt): die Hauptschleife des Originals druckt bei
// jedem Zyklus zuerst den Cursor "▶" auf eine neue Zeile (siehe
// show_idle_cursor()); wird daraufhin eine Bewegung ausgefuehrt, wird der
// Richtungsname OHNE vorheriges Leeren direkt an diese Cursor-Zeile
// angehaengt (siehe append_movement_result(), ergibt z.B. "▶NORDEN");
// alle anderen Meldungen (blockiert, Ortswechsel, Dialogtexte) leeren die
// Zeile zuerst (siehe show_message(), ersetzt die aktuelle Zeile). Nach
// jeder abgeschlossenen Aktion steht wieder eine frische Cursor-Zeile
// bereit (Controller rufen show_idle_cursor() am Ende ihres
// Status-Updates auf).
void IngameScreen::show_message(String text) {
    if (_message_label == nullptr) {
        return;
    }
    PackedStringArray new_lines = text.split("\n"_s);
    // Original (SYS5681+PRINT): erste Teilzeile ersetzt die aktuelle
    // unterste Zeile in-place, kein Verschieben. Jede weitere Teilzeile
    // (mehrzeilige Meldungen, z.B. Cerfax-Antworten) beginnt dagegen eine
    // echte neue Zeile -- verschiebt daher alle vorhandenen Zeilen exakt
    // eine Position nach oben (siehe _push_line()). Jede Teilzeile wird
    // zusaetzlich auf MESSAGE_LOG_LINE_WIDTH vorgebrochen (siehe
    // MESSAGE_LOG_LINE_WIDTH-Klassendoku) -- ueberlange Teilzeilen erzeugen
    // dabei selbst weitere neue Zeilen (erster Brocken ersetzt in-place,
    // alle folgenden Brocken werden wie eine echte neue Zeile behandelt).
    TypedArray<String> first_chunks = _wrap_to_width(new_lines[0]);
    _message_lines.set(_message_lines.size() - 1, first_chunks[0]);
    _message_line_colors.set(_message_line_colors.size() - 1, _color_for_line(new_lines[0]));
    for (Int chunk_index = 1, chunk_index_end = first_chunks.size(); chunk_index < chunk_index_end; ++chunk_index) {
        _push_line(first_chunks[chunk_index]);
    }
    for (Int i = 1, i_end = new_lines.size(); i < i_end; ++i) {
        for (String chunk : _wrap_to_width(new_lines[i])) {
            _push_line(chunk);
        }
        _message_line_colors.set(_message_line_colors.size() - 1, _color_for_line(new_lines[i]));
    }
    // Sonderfall (Nutzerhinweis, siehe Live-Referenzscreenshot): "BLOCKIERT!"
    // wird von einer Leerzeile gefolgt, bevor die naechste Meldung/der Cursor
    // wieder normal weitermacht (Farbe selbst kommt bereits aus
    // _color_for_line() oben). "SUMPFGAS!" bekommt bewusst KEINE Leerzeile
    // (anders als BLOCKIERT!).
    if (text == BLOCKED_MESSAGE_TEXT) {
        _push_line(""_s);
    }
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Sonderfarbe fuer bekannte Original-Einzelzeilen (siehe MISS_MESSAGE_COLOR/
// PARRY_MESSAGE_COLOR/PROMPT_COLOR/_LINE_COLOR_OVERRIDES-Klassendoku) --
// wirkt PRO ZEILE, damit z.B. "-RICHTUNG? " auch innerhalb von
// "ATTACKE\n-RICHTUNG? " gelb wird, nicht nur wenn die GESAMTE
// show_message()-Eingabe exakt diesem Text entspricht. `fallback` deckt
// Aufrufer ab, deren unbekannte (z.B. dynamische, waffennamen-abhaengige)
// Zeilen NICHT die globale Standardfarbe, sondern eine eigene Vorgabe
// erhalten sollen (siehe append_new_lines()).
Color IngameScreen::_color_for_line(String line, Color fallback) {
    if (line == BLOCKED_MESSAGE_TEXT) {
        return BLOCKED_MESSAGE_COLOR();
    }
    if (line == SWAMP_GAS_MESSAGE_TEXT) {
        return SWAMP_GAS_MESSAGE_COLOR();
    }
    return _LINE_COLOR_OVERRIDES().get(line, fallback).to<Color>();
}

// Dieselbe Zuordnung fuer Aufrufer, die eine Zeile NICHT ueber
// `show_message()`/`append_new_lines()` darstellen, sondern ueber
// `append_movement_result()` an eine stehende Zeile haengen -- dort muss
// die Farbe des ANGEHAENGTEN Stuecks mitgegeben werden (Abweichung Nr. 303:
// `KEINER` haengt an der Zauber-Eingabezeile und ist trotzdem gelb).
Color IngameScreen::color_for_message_line(String line, Color fallback) {
    return _color_for_line(line, fallback);
}

// Haengt `lines` als vollstaendig NEUE Zeilen an (ersetzt -- anders als
// show_message() -- NICHT die aktuelle unterste Zeile). Fuer
// Mehrschritt-Ablaeufe, deren erster Teil bereits ueber show_message()/
// append_movement_result() dargestellt wurde und stehen bleiben soll:
// - CombatFieldController._perform_weapon_change() (Original GOSUB232):
//   Waffenname/Ergebnis duerfen die "-WELCHE? (A-S) <Buchstabe>"-Zeile
//   nicht ueberschreiben.
// - CombatFieldController._show_action_messages() im Angriffs-/Zauber-
//   Richtungsfall: Trefferergebnis ("DANEBEN!"/Schadenstext/...) darf die
//   "-RICHTUNG? <Kurzrichtung>"-Zeile nicht ueberschreiben (Live-VICE-
//   Pixelvergleich 2026-08-05 bestaetigt beide als getrennte, gleichzeitig
//   sichtbare Zeilen).
// `default_color` gilt fuer Zeilen ohne eigenen Eintrag in
// _LINE_COLOR_OVERRIDES (z.B. dynamische Waffennamen) -- bekannte
// Sondertexte (siehe _color_for_line()) behalten trotzdem ihre feste Farbe.
void IngameScreen::append_new_lines(TypedArray<String> lines, Color default_color) {
    if (_message_label == nullptr) {
        return;
    }
    for (String line : lines) {
        for (String chunk : _wrap_to_width(line)) {
            _push_line(chunk);
        }
        _message_line_colors.set(_message_line_colors.size() - 1, _color_for_line(line, default_color));
        // Siehe show_message()-Sonderfall: "BLOCKIERT!" wird immer von einer
        // Leerzeile gefolgt, unabhaengig davon, ueber welchen Weg es angezeigt
        // wird.
        if (line == BLOCKED_MESSAGE_TEXT) {
            _push_line(""_s);
        }
        if (line == SPELL_CONCENTRATION_LAST_LINE) {
            queue_reveal_pause(spell_concentration_seconds);
        }
    }
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Fluchtsequenz (CombatEscapeService.resolve_escape(), Nutzerhinweis, siehe
// Live-VICE-Referenzscreenshot): messages[0] ("-- DU FLIEHST --") erscheint
// in Standardfarbe, messages[1..] (Strafmeldung) in Gelb. Anders als
// show_message() wird die AKTUELLE Zeile nicht ersetzt, sondern nur neue
// Zeilen angehaengt -- die vorherige Zeile (typischerweise die
// Fluchtrichtung, siehe append_movement_result()) bleibt unveraendert
// stehen. Layout: Leerzeile, Kopfzeile, Leerzeile, Strafzeilen, Leerzeile.
void IngameScreen::show_flee_sequence(TypedArray<String> messages) {
    if (_message_label == nullptr || messages.is_empty()) {
        return;
    }
    _push_line(""_s);
    // "-- DU FLIEHST --" ist mit 16 Zeichen genau MESSAGE_LOG_LINE_WIDTH
    // lang (siehe dortige Klassendoku-Korrektur 2026-08-04) -- passt seither
    // ungebrochen ueber die normale _wrap_to_width()-Behandlung.
    for (String chunk : _wrap_to_width(messages[0])) {
        _push_line(chunk);
    }
    _push_line(""_s);
    for (Int i = 1, i_end = messages.size(); i < i_end; ++i) {
        for (String chunk : _wrap_to_width(messages[i])) {
            _push_line(chunk);
            _message_line_colors.set(_message_line_colors.size() - 1, FLEE_PENALTY_COLOR());
        }
    }
    // `ABGEZOGEN!{13}` + `SYS5681` (Z. 151) + `SYS5681` (Z. 537).
    _push_line(""_s);
    _push_line(""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Kampfbeginn-Sequenz (Nutzerhinweis 2026-08-05, Live-VICE-Referenzscreenshot
// einer Brueckentroll-Begegnung): DDD-Quellcode.bas Z. 57/490-493
// (Angriffsmeldung, hier `attack_lines`) -> Z. 69 "--- KONFLIKT ---" -> Z.
// 69-70 (Ausruestung, hier `equipment_lines`). Farben live per Pixelvergleich
// bestaetigt: Angriffsmeldung in Pink (identisch zu BLOCKED_MESSAGE_COLOR,
// RGB 238/123/149), "--- KONFLIKT ---" in Standardfarbe, Ausruestung in Gelb
// (identisch zu FLEE_PENALTY_COLOR, RGB 255/255/70). `attack_lines`/
// `equipment_lines` sind bereits vorgebrochene Original-PRINT-Zeilen (siehe
// CombatFieldController._build_encounter_attack_lines()/_build_equipment_lines())
// -- bewusst NICHT als eine lange Zeile durch show_message() gereicht, da
// dessen automatischer Zeilenumbruch rein zeichenbasiert ist (siehe
// _wrap_to_width()-Klassendoku) und z.B. "HÄNDE" mitten im Wort zerschneiden
// wuerde. Ersetzt (wie show_message()) die aktuelle unterste Zeile mit der
// ersten Angriffszeile, haengt danach echte neue Zeilen an. Ruft KEINEN
// show_idle_cursor() auf -- das bleibt Sache des Aufrufers (CombatFieldController),
// analog zu show_flee_sequence().
//
// `attack_lines` ist leer, wenn die Ansage schon im uebernommenen Fenster
// der Weltkarte steht (Nr. 423); `is_ambush` waehlt sonst ihre Farbe.
void IngameScreen::show_combat_encounter_start(TypedArray<String> attack_lines, TypedArray<String> equipment_lines, bool is_ambush) {
    if (_message_label == nullptr) {
        return;
    }
    bool first = true;
    for (String line : attack_lines) {
        if (first) {
            _message_lines.set(_message_lines.size() - 1, line);
            first = false;
        } else {
            _push_line(line);
        }
        _message_line_colors.set(_message_line_colors.size() - 1, _attack_color(is_ambush));
    }
    _push_line(""_s);
    _push_line("--- KONFLIKT ---"_s);
    if (!equipment_lines.is_empty()) {
        _push_line(""_s);
        for (String line : equipment_lines) {
            _push_line(line);
            _message_line_colors.set(_message_line_colors.size() - 1, FLEE_PENALTY_COLOR());
        }
    }
    _push_line(""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Die Ansage auf der Weltkarte (Nr. 423), gemessen:
//
//    9 Z=0:SYS5681:PRINT"{05}@{C7}{9D}";:IFPEEK(892)>31GOTO57
//   57 PRINT"{9D}  {13}{99}":SYS5681:...PRINTM$(K)"{13}":SYS5681:PRINT"GREIFT AN!{13}":SYS5681
//  490 K=22:POKE892,54:SYS4361:PRINT"{9D}{96}BRUECKENTROLLE{13}
//  491 SYS5681:POKE198,0:PRINT"UEBERFALLEN DICH!{13}":SYS5681:GOTO58
//
// Beide loeschen das Dreieck aus Z. 9. Der Ueberfall schreibt den Namen in
// DIESELBE Zeile (hellrot), der Wandergegner laesst sie leer und beginnt
// eine neue (hellgruen).
void IngameScreen::show_attack_announcement(PackedStringArray lines, bool is_ambush) {
    if (_message_label == nullptr || lines.is_empty()) {
        return;
    }
    finish_text_reveal();
    _push_line(""_s);
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        if (index == 0 && is_ambush) {
            _message_lines.set(_message_lines.size() - 1, lines[0]);
        } else {
            _push_line(lines[index]);
        }
        _message_line_colors.set(_message_line_colors.size() - 1, _attack_color(is_ambush));
    }
    _push_line(""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// `{96}` in Z. 490-493, `{99}` in Z. 57.
Color IngameScreen::_attack_color(bool is_ambush) {
    return is_ambush ? BLOCKED_MESSAGE_COLOR() : LIGHT_GREEN_MESSAGE_COLOR();
}

// Liefert die je nach Dreieckszustand geltende maximale Textlaenge einer
// Meldungszeile (Stufe 11). Oeffentlich fuer Tests/Folgecode, die die
// beiden Grenzwerte nicht erneut herleiten sollen.
Int IngameScreen::max_text_length_for_line(bool has_triangle) {
    return has_triangle ? MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE : MESSAGE_LOG_LINE_WIDTH;
}

// Bricht eine einzelne logische Zeile auf MESSAGE_LOG_LINE_WIDTH vor
// (identischer Algorithmus zu DddBitmapLabel._wrap_text() fuer eine
// einzelne Zeile ohne "\n") -- liefert immer mindestens einen Eintrag,
// auch fuer einen leeren String.
TypedArray<String> IngameScreen::_wrap_to_width(String value) {
    TypedArray<String> chunks;
    String remaining = value;
    while (remaining.length() > MESSAGE_LOG_LINE_WIDTH) {
        chunks.append(remaining.substr(0, MESSAGE_LOG_LINE_WIDTH));
        remaining = remaining.substr(MESSAGE_LOG_LINE_WIDTH);
    }
    chunks.append(remaining);
    return chunks;
}

// Haengt Text an die aktuelle (unterste) Log-Zeile an, ohne sie zu
// ersetzen -- original nur fuer erfolgreiche Bewegungsmeldungen belegt
// (siehe docs/ingame_screen_layout_analysis.md Abschnitt 10.3). `color`
// faerbt NUR den neu angehaengten Teil -- der bereits vorhandene Praefix
// behaelt seine bisherige Farbe unveraendert (siehe _set_line_split()).
// **Korrektur 2026-08-05** (erneuter, praeziserer Live-Pixelabgleich): eine
// Eingabeaufforderungszeile wie "-RICHTUNG? " ist NICHT durchgehend
// einfarbig -- "-RICHTUNG? " selbst bleibt gelb (PROMPT_COLOR), die
// angehaengte Antwort ("OST") ist dagegen weiss. Fruehere Annahme (ganze
// Zeile erhaelt `color`) war falsch. Default bleibt DEFAULT_MESSAGE_COLOR
// fuer bestehende Aufrufer (Weltkarten-Bewegung, dort ohnehin durchgehend
// weiss, da der Praefix "▶" ebenfalls weiss ist).
// `reveal` baut den ANGEHAENGTEN Teil zeichenweise auf, statt ihn sofort
// hinzustellen (Abweichung Nr. 293).
//
// **Warum das eine Unterscheidung braucht.** Diese Methode traegt zwei
// verschiedene Dinge in dieselbe Zeile:
//
//   das Echo einer Taste   Z. 930 `PRINTU$"{C7}{9D}";` -- ein Zeichen,
//                          das der Spieler gerade selbst gedrueckt hat
//   eine AUSGABE           Z. 2810 `PRINT"{9D}ÜLER{13}"` -- die
//                          Wortergaenzung, die das Programm dazuschreibt
//
// Im Original gehen **beide** durch CHROUT und erscheinen zeichenweise
// (siehe [[reference_original_text_output_speed]]); beim Echo faellt das
// nicht auf, weil es ein einziges Zeichen ist. Bei der Ergaenzung schon:
// `WAFF` wird zu `WAFFENSCHMIED`, und im Port stand das Wort schlagartig
// da -- am Geraet gemeldet (2026-09-09).
//
// Die Vorgabe `false` laesst jede bestehende Aufrufstelle unveraendert.
//
// `is_word_completion` sagt, dass der Anhang die **Wortergaenzung** einer
// Vierzeicheneingabe ist und nicht ein Tastenecho (J/N, Richtung). Nur
// dann baut er sich sichtbar auf (30 ms je Zeichen) und traegt die Pause
// dahinter -- siehe WORD_COMPLETION_SECONDS_PER_CHARACTER und
// KEYWORD_COMPLETION_PAUSE_SECONDS. Gesetzt wird es allein vom Renderer,
// der als einziger weiss, worauf gewartet wurde.
void IngameScreen::append_movement_result(String text, Color color, bool reveal, bool is_word_completion) {
    if (_message_label == nullptr) {
        return;
    }
    Int last_index = _message_lines.size() - 1;
    String prefix = _message_lines[last_index];
    TypedArray<String> chunks = _wrap_to_width(prefix + text);
    _message_lines.set(last_index, chunks[0]);
    if (chunks.size() == 1) {
        // Nur der einzeilige Fall: bricht das Anhaengen um, reihen die
        // nachgeschobenen Zeilen ihre Zeichen ohnehin selbst ein
        // (`_push_line()`), und ein zweiter Eintrag hier zaehlte doppelt.
        if (reveal) {
            _queue_reveal_for_append(text, is_word_completion);
        }
        // Nr. 475: haengt an einer Antwort schon ein Zeichen derselben Farbe
        // (zweite Ziffer), bleibt die Farbgrenze, wo sie ist.
        if (!_line_ends_in(last_index, color)) {
            _set_line_split(last_index, prefix.length(), color);
        }
    } else {
        // Seltener Sonderfall (Anhaengen erzeugt einen Zeilenumbruch): der
        // Split-Mechanismus deckt nur eine einzelne Ergebniszeile ab, daher
        // hier auf die alte Ganzzeilenfaerbung zurueckfallen.
        _message_line_colors.set(last_index, color);
        _set_line_split(last_index, -1, color);
    }
    for (Int chunk_index = 1, chunk_index_end = chunks.size(); chunk_index < chunk_index_end; ++chunk_index) {
        _push_line(chunks[chunk_index]);
    }
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Traegt der hintere Teil der Zeile bereits diese Farbe?
bool IngameScreen::_line_ends_in(Int index, Color color) {
    return index < _message_line_color_splits.size() && _message_line_color_splits[index] > 0
           && _message_line_color_splits_second[index] < 0 && _message_line_colors_secondary[index] == color;
}

// Original: druckt den Eingabe-Cursor "▶" auf eine frische, neue Zeile,
// bereit fuer die naechste Aktion (siehe show_message()-Dokumentation
// oben). Von Controllern am Ende jedes Status-Updates aufzurufen. Diese
// frische Cursor-Zeile traegt den animierten Cursor, bis
// sie durch append_movement_result()/show_message() veraendert wird.
void IngameScreen::show_idle_cursor() {
    if (_message_label == nullptr) {
        return;
    }
    _push_line(MOVEMENT_CURSOR);
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Nimmt die leere Befehlszeile wieder weg, wenn vor ihr noch Meldungen
// gedruckt werden (Nr. 439: der Eintrittszug, `twna` Z. 4-9).
void IngameScreen::withdraw_idle_cursor() {
    if (_message_label == nullptr || !is_idle_cursor_showing()) {
        return;
    }
    _message_lines.set(_message_lines.size() - 1, ""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Ob die unterste Zeile die leere Befehlszeile ist ("▶" mit Cursor), an die
// sich das naechste Aktionswort haengt.
bool IngameScreen::is_idle_cursor_showing() {
    return _awaiting_input_on_current_line && _message_lines.back() == MOVEMENT_CURSOR;
}

// Original-Eingabeaufforderung ("-RICHTUNG? "/"-WELCHER? "/"-WELCHE? (A-S) ",
// siehe CombatFieldController) als eigene NEUE Zeile (haengt nicht an die
// aktuelle Zeile an, anders als append_movement_result() -- die vorherige
// Befehlszeile, z.B. "▶ATTACKE", bleibt erhalten). Zeigt wie
// show_idle_cursor() einen animierten Cursor, bis append_movement_result()
// die Antwort anhaengt (Live-VICE-Pixelvergleich 2026-08-05: "-RICHTUNG? "
// traegt genauso wie die reine "▶"-Zeile einen Cursor, waehrend auf die Richtungstaste
// gewartet wird). **Korrektur 2026-08-05**: der animierte Cursor selbst ist
// weiss, nicht `color` -- Split bei `text.length()` sorgt dafuer, dass sowohl
// der Cursor als auch die spaeter via append_movement_result() angehaengte
// Antwort weiss bleiben, waehrend `text` selbst (z.B. "-RICHTUNG? ") seine
// Farbe behaelt.
// Die Wartemarke des Croupiers (`twnj` Z. 4405/4505):
//
//     4405 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE198,0:POKE2023,32
//
// `2023` ist Bildschirmzelle 1024+999, also **Zeile 24, Spalte 39**. Das
// Meldungsfenster endet auf Zeile 23 -- die Marke steht darunter in der
// untersten Bildschirmzeile (Abweichung Nr. 374, am Original gemessen). Bis
// 2026-12-25 sass sie im Port auf dem letzten Zeichen des Textes und
// ueberschrieb bei vollen Zeilen den Punkt oder das Anfuehrungszeichen.
// Farbe 1 (`POKE56295,1`) ist Weiss, unabhaengig vom Text (Nr. 282).
//
// Das unterscheidet den Wartepunkt von `GOSUB960`: der beginnt mit
// `SYS5681` eine neue, um 15 Zeichen eingerueckte Zeile (siehe
// show_input_prompt()), Z. 4405 dagegen setzt nur dieses eine Zeichen und
// loescht es danach mit `POKE2023,32` -- also mit einem LEERZEICHEN, nicht
// mit dem urspruenglichen Inhalt.
void IngameScreen::show_corner_wait_marker() {
    if (_corner_marker_label == nullptr) {
        return;
    }
    _corner_marker_label->set_animated_cursor_codepoint(CURSOR_FOLLOWUP_GLYPH.unicode_at(0));
    _corner_marker_label->set_text(" "_s.repeat(_corner_marker_label->max_columns - 1) + CURSOR_FOLLOWUP_GLYPH);
}

// `POKE2023,32`: nur diese eine Zelle wird geleert.
void IngameScreen::clear_corner_wait_marker() {
    if (_corner_marker_label != nullptr) {
        _corner_marker_label->set_text(""_s);
    }
}

bool IngameScreen::has_corner_wait_marker() {
    return _corner_marker_label != nullptr && !_corner_marker_label->text.is_empty();
}

void IngameScreen::show_input_prompt(String text, Color color) {
    if (_message_label == nullptr) {
        return;
    }
    _push_line(text);
    _message_line_colors.set(_message_line_colors.size() - 1, color);
    _set_line_split(_message_line_colors.size() - 1, text.length(), DEFAULT_MESSAGE_COLOR);
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Eine stehende Eingabeaufforderung mit ihrer bisherigen Antwort NEU
// schreiben, ohne eine Zeile anzufangen.
//
// Gebraucht von Ziffernabfragen, die ihre Anzeige waehrend des Tippens
// aendern: `twna` Z. 315-318 druckt `000`, setzt den Cursor mit drei
// `{9D}` zurueck und ueberschreibt die Nullen Ziffer fuer Ziffer. Die
// Ruecktaste (Z. 316) macht dasselbe rueckwaerts. Mit
// show_input_prompt() allein ginge das nicht -- die schiebt jedes Mal eine
// neue Zeile nach.
//
// Farbe wie bei show_input_prompt(): die Aufforderung in `color`, die
// Antwort dahinter in DEFAULT_MESSAGE_COLOR.
// `placeholder_length` nennt, wie viele Zeichen am ZEILENENDE noch die
// unueberschriebene blaue Schablone sind (Nr. 253). `0` = keine Schablone,
// dann verhaelt sich der Aufruf wie zuvor.
void IngameScreen::update_input_prompt(String text, String answer, Color color, Int placeholder_length) {
    if (_message_label == nullptr) {
        return;
    }
    finish_text_reveal();
    Int last_index = _message_lines.size() - 1;
    if (last_index < 0) {
        return;
    }
    _message_lines.set(last_index, text + answer);
    _message_line_colors.set(last_index, color);
    Int placeholder_start = -1;
    if (placeholder_length > 0) {
        placeholder_start = (text + answer).length() - placeholder_length;
    }
    _set_line_split(last_index, text.length(), DEFAULT_MESSAGE_COLOR, placeholder_start, DIGIT_PLACEHOLDER_COLOR());
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Faerbt die UNTERSTE Zeile nachtraeglich als **Ziffernabfrage mit blauer
// Schablone** ein (Abweichung Nr. 253).
//
// Das Original druckt die Schablone in Blau (`{1F}`), setzt den Cursor mit
// `{9D}` davor zurueck und ueberschreibt sie Ziffer fuer Ziffer in Weiss
// (`{05}`). Sichtbar sind dabei bis zu drei Farbabschnitte in einer Zeile:
//
//     -WIEVIEL? 4 0 0
//     ^gelb     ^weiss
//                 ^^^ blau
//
// `field_start` ist der Zeichenindex, an dem das Ziffernfeld beginnt (also
// die Laenge der Aufforderung), `placeholder_length` die Zahl der noch
// NICHT ueberschriebenen Stellen am Zeilenende. `placeholder_length = 0`
// laesst die Schablone weg (alle Ziffern getippt).
//
// Bewusst eine eigene Methode statt eines weiteren Parameters an
// show_message()/append_message_line(): die Zeile wird von vier
// verschiedenen Systemen erzeugt (Kampf, Zaubermenue, Kartenspiel,
// Mengenkauf), und alle vier bauen ihren Text unterschiedlich zusammen.
// Gemeinsam ist ihnen nur, was am Ende in der untersten Zeile steht.
void IngameScreen::mark_last_line_as_digit_field(Int field_start, Int placeholder_length, Color prompt_color) {
    mark_line_as_digit_field(_message_lines.size() - 1, field_start, placeholder_length, prompt_color);
}

// Dasselbe fuer eine BESTIMMTE Zeile des Fensters. Das Kartenspiel
// schreibt seine Einsatzzeile ueber `set_message_log_line()` an einen
// festen Index, nicht an das Fensterende (`twnj` Z. 4120).
void IngameScreen::mark_line_as_digit_field(Int index, Int field_start, Int placeholder_length, Color prompt_color) {
    if (_message_label == nullptr) {
        return;
    }
    if (index < 0 || index >= _message_lines.size()) {
        return;
    }
    _message_line_colors.set(index, prompt_color);
    Int placeholder_start = -1;
    if (placeholder_length > 0) {
        placeholder_start = _message_lines[index].length() - placeholder_length;
    }
    _set_line_split(index, field_start, DEFAULT_MESSAGE_COLOR, placeholder_start, DIGIT_PLACEHOLDER_COLOR());
    _trim_and_redraw_message_log();
}

// Haengt die blaue **Ziffernschablone** an die unterste Zeile (Nr. 253).
//
// `twni` Z. 1133 `PRINT"WIEVIELE? {1F}00{9D}{9D}{05}";` -- ein Leerzeichen
// hinter der Frage, dann zwei blaue Nullen, und der Cursor springt davor
// zurueck. **Ein Eingabecursor steht hier NICHT**: die Schablone tritt an
// seine Stelle. Wo das Original stattdessen `{C7}{9D}` druckt (Z. 3058,
// die Hundert-Muenzen-Frage), bleibt es beim Cursor -- deshalb steht die
// Schablone je Regel in den Daten und nicht als Automatik hier.
void IngameScreen::begin_digit_placeholder(String placeholder) {
    if (_message_label == nullptr || placeholder.is_empty()) {
        return;
    }
    Int index = _message_lines.size() - 1;
    if (index < 0) {
        return;
    }
    Color prompt_color = _message_line_colors[index];
    _message_lines.set(index, _message_lines[index] + " "_s + placeholder);
    _awaiting_input_on_current_line = false;
    mark_line_as_digit_field(index, _message_lines[index].length() - placeholder.length(), placeholder.length(), prompt_color);
}

// Ueberschreibt die Schablone mit den bisher getippten Ziffern (Z. 1135/
// 1137 `PRINTU$;`): getippte Ziffern weiss, der Rest bleibt blau.
void IngameScreen::update_digit_placeholder(String typed, Int digits) {
    if (_message_label == nullptr || digits <= 0) {
        return;
    }
    Int index = _message_lines.size() - 1;
    if (index < 0) {
        return;
    }
    String line = _message_lines[index];
    if (line.length() < digits) {
        return;
    }
    Int field_start = line.length() - digits;
    String rest = ""_s;
    if (typed.length() < digits) {
        rest = "0"_s.repeat(digits - typed.length());
    }
    _message_lines.set(index, line.substr(0, field_start) + typed + rest);
    mark_line_as_digit_field(index, field_start, rest.length(), _message_line_colors[index]);
}

// Eine Eingabemaske: `text` in `color`, die eingesetzten Zeichen und der
// Cursor darin in Weiss. Das Original druckt die Maske ganz und
// ueberschreibt danach ihre Luecken (`twnc` Z. 2012/2920).
// `cursor_column` = -1: alle Luecken sind gefuellt.
void IngameScreen::show_input_mask(String text, TypedArray<Int> filled_columns, Int cursor_column, Color color, bool new_line) {
    if (_message_label == nullptr) {
        return;
    }
    String shown = text;
    PackedInt32Array columns = PackedInt32Array(filled_columns);
    if (cursor_column >= 0) {
        shown = text.substr(0, cursor_column) + CURSOR_FOLLOWUP_GLYPH + text.substr(cursor_column + 1);
        columns.append(cursor_column);
    }
    if (new_line) {
        _push_line(shown);
    } else {
        finish_text_reveal();
    }
    Int index = _message_lines.size() - 1;
    _message_lines.set(index, shown);
    _message_line_colors.set(index, color);
    _set_line_split(index, -1, color);
    _message_line_highlights.set(index, columns);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Eine leere neue Zeile (Original: `SYS5681` ohne nachfolgendes `PRINT`,
// z.B. ddd.twnb.prg Z. 260/442/999). Die Trennung von append_message_line()
// ist bewusst -- das Original setzt Leerzeilen als eigenstaendiges
// Layoutmittel ein, nicht als Nebenwirkung einer Textausgabe.
void IngameScreen::push_blank_line() {
    if (_message_label == nullptr) {
        return;
    }
    _push_line(""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Eine neue Zeile mit FESTER Farbe (Original: `SYS5681` + `PRINT"{FARBE}TEXT"`).
// Anders als append_new_lines() greifen hier bewusst KEINE
// _LINE_COLOR_OVERRIDES -- Dialogtexte bestimmen ihre Farbe vollstaendig
// selbst und duerfen nicht zufaellig umgefaerbt werden, nur weil ihr
// Wortlaut mit einem Kampfmeldungstext uebereinstimmt. `text` muss bereits
// auf MESSAGE_LOG_LINE_WIDTH vorgebrochen sein (Original-PRINT-Zeilen sind
// das immer, siehe MESSAGE_LOG_LINE_WIDTH-Klassendoku); ueberlange Zeilen
// werden dennoch sicherheitshalber zeichenbasiert nachgebrochen.
// `emphasis_length` > 0 faerbt die ersten so vielen Zeichen WEISS und den
// Rest in `color` -- das Original schaltet die Farbe mitten in der Zeile um
// (`ddd.twnk.prg` Z. 2842 `PRINT"{05}RÜCKWÄRTS{99}!"`). Es gilt nur fuer die
// erste Zeile eines Umbruchs; laenger als eine Fensterzeile ist keine der
// belegten Hervorhebungen.
void IngameScreen::append_message_line(String text, Color color, Int emphasis_length) {
    if (_message_label == nullptr) {
        return;
    }
    bool first = true;
    for (String chunk : _wrap_to_width(text)) {
        _push_line(chunk);
        Int index = _message_line_colors.size() - 1;
        if (first && emphasis_length > 0) {
            // Weiss bis `emphasis_length`, danach die Rollenfarbe.
            _message_line_colors.set(index, DEFAULT_MESSAGE_COLOR);
            _set_line_split(index, emphasis_length, color);
        } else {
            _message_line_colors.set(index, color);
        }
        first = false;
    }
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Eine neue Zeile, deren Mittelstueck `[inset_start, inset_end)` in
// `inset_color` steht, der Rest in `outer_color` (Abweichung Nr. 341).
// Beleg: `ddd.twno.prg` Z. 6302 `PRINT"# {9E}DU BIST TOT! {05}#"` -- der
// Rahmen weiss, der Text gelb. `text` muss in eine Fensterzeile passen.
void IngameScreen::append_message_line_with_inset(String text, Color outer_color, Int inset_start, Int inset_end, Color inset_color) {
    if (_message_label == nullptr) {
        return;
    }
    _push_line(text);
    Int index = _message_line_colors.size() - 1;
    _message_line_colors.set(index, outer_color);
    _set_line_split(index, inset_start, inset_color, inset_end, outer_color);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// `ddd.twnk.prg` Z. 2810 `PRINT"{9D}ÜLER"`: `{9D}` ist CRSR LINKS und
// ueberschreibt bereits Gedrucktes -- aus dem getippten `SCHU` wird
// `SCHÜLER`. Loescht `count` Zeichen vom Ende der untersten Zeile.
void IngameScreen::backspace_message_line(Int count) {
    if (_message_label == nullptr || count <= 0) {
        return;
    }
    finish_text_reveal();
    Int last_index = _message_lines.size() - 1;
    String line = _message_lines[last_index];
    _message_lines.set(last_index, line.substr(0, maxi(0, line.length() - count)));
    _trim_and_redraw_message_log();
}

// Ersetzt die unterste Zeile durch `text` und laesst den Eingabecursor
// dahinter WEITER laufen (Original ddd.twnb.prg Z. 930:
// `PRINTU$"{C7}{LEFT}"` -- jeder getippte Buchstabe schiebt den Cursor eine
// Stelle weiter, die Zeile bleibt eingabebereit). Genau dafuer taugt weder
// append_movement_result() (beendet den Cursor) noch show_input_prompt()
// (beginnt eine neue Zeile).
void IngameScreen::set_input_line(String text, Color color) {
    if (_message_label == nullptr) {
        return;
    }
    finish_text_reveal();
    Int last_index = _message_lines.size() - 1;
    _message_lines.set(last_index, text);
    _message_line_colors.set(last_index, color);
    _set_line_split(last_index, -1, color);
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Beschreibt EINE bestimmte Zeile des Meldungsfensters, ohne zu scrollen.
//
// Das Meldungsfenster des Originals ist ein Bildschirmausschnitt und damit
// frei adressierbar: `PRINT LEFT$(D$,n)SPC(m)"..."` setzt den Cursor auf
// Zeile n-1, Spalte m und schreibt dort. Das Kartenspiel im Kasino von
// Mubrak (ddd.twnj.prg Z. 4150/4300/5070) nutzt das und beschreibt die
// vorletzte Zeile, waehrend die unterste stehen bleibt -- mit der reinen
// Scroll-API (`append_message_line()`) ist das nicht nachzubilden.
//
// `index` zaehlt von oben (0 = aelteste sichtbare Zeile,
// MESSAGE_LOG_LINE_COUNT-1 = unterste). Ausserhalb dieses Bereichs passiert
// nichts. `text` wird NICHT umgebrochen -- der Aufrufer schreibt in ein
// Zeichenraster fester Breite und muss selbst passen.
void IngameScreen::set_message_log_line(Int index, String text, Color color) {
    if (_message_label == nullptr || index < 0 || index >= _message_lines.size()) {
        return;
    }
    finish_text_reveal();
    _message_lines.set(index, text);
    _message_line_colors.set(index, color);
    _set_line_split(index, -1, color);
    if (index == _message_lines.size() - 1) {
        _awaiting_input_on_current_line = false;
    }
    _trim_and_redraw_message_log();
}

// Haengt die Eingabeaufforderung fuer eine J/N-Frage an die BESTEHENDE
// unterste Zeile an (Original ddd.twnb.prg Z. 970:
// `PRINT" {WHITE}{C7}{LEFT}"` -- ein Leerzeichen hinter der Frage, dahinter
// der weisse Cursor, waehrend die Fragezeile selbst ihre Farbe behaelt).
// Die spaeter ueber append_movement_result() angehaengte Antwort ("J"/"N")
// bleibt durch denselben Split ebenfalls weiss.
// `add_space` = false fuer die zweite Cursorform des Originals: dort steht
// das Leerzeichen im PRINT-Literal selbst
// (`PRINT"KAUFEN? (B-I) {05}{C7}{9D}"`, `ddd.twnd.prg` Z. 2022) und es gibt
// kein `GOSUB970`, das ein zweites nachschiebt. Siehe Abweichung Nr. 244.
void IngameScreen::begin_inline_input(Color cursor_color, bool add_space) {
    if (_message_label == nullptr) {
        return;
    }
    finish_text_reveal();
    Int last_index = _message_lines.size() - 1;
    if (add_space) {
        _message_lines.set(last_index, _message_lines[last_index] + " "_s);
    }
    if (add_space || !_line_ends_in(last_index, cursor_color)) {
        _set_line_split(last_index, _message_lines[last_index].length(), cursor_color);
    }
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Gegenstueck zu append_movement_result() fuer eine Sprungzeile, die an der
// Cursorstelle NICHTS druckt: `twng` Z. 1120 der G64 lautet
// `PRINT"{11}{13}"` -- CRSR RUNTER statt einer Wortergaenzung, weil das
// Schluesselwort `OPEC` schon das ganze Wort ist. Der Eingabecursor aus
// Z. 930 (`PRINT U$"{C7}{9D}"`) wird dadurch nicht ueberschrieben und
// bleibt stehen (Abweichung Nr. 214.8.2).
//
// In VICE am laufenden Original gemessen (2026-09-02), Original-PRINT-Folge
// aus Z. 900/930 nachgebaut:
//
//     {11}   Cursor 23/29 -> 24/29, Zeile 23: `@OPEC` + Schirmcode $47
//     " "    Cursor 23/29 -> 23/30, Zeile 23: `@OPEC` + Leerzeichen
//
// `DEIN BEGEHR?` steht in beiden Laeufen unveraendert -- **kein Bildlauf,
// keine Extrazeile**, der Unterschied ist genau ein Zeichen. Und er
// ueberlebt die zwei `SYS5681` aus `GOSUB800`: der Block wandert mit dem
// Fenster nach oben.
//
// Deshalb wird das Cursorzeichen hier in den ZEILENTEXT geschrieben statt
// ueber `_awaiting_input_on_current_line` nur an die unterste Zeile
// gezeichnet -- sonst waere es beim naechsten Zeilenvorschub weg.
// `DddBitmapLabel` animiert jedes Vorkommen von `animated_cursor_codepoint`,
// nicht nur das der letzten Zeile; im Original animiert der Treiber-IRQ
// ebenso den Zeichensatzplatz `$47` selbst, nicht eine Bildschirmzelle.
void IngameScreen::keep_inline_cursor(Color cursor_color) {
    if (_message_label == nullptr) {
        return;
    }
    finish_text_reveal();
    Int last_index = _message_lines.size() - 1;
    String prefix = _message_lines[last_index];
    _message_lines.set(last_index, prefix + CURSOR_FOLLOWUP_GLYPH);
    _set_line_split(last_index, prefix.length(), cursor_color);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

// Wichtige Korrektur (Nutzerhinweis): **nicht** das Dreieck "▶" selbst
// animiert, sondern ein separates Cursor-Zeichen dahinter. Das Dreieck
// bleibt deshalb immer statisch sichtbar; nur das nachfolgende Zeichen
// wechselt zwischen sichtbar (erneutes "▶", vereinfachter Platzhalter --
// das Dreieck bleibt statisch, nur CURSOR_FOLLOWUP_GLYPH dahinter ist animiert
// im Wechsel mit einem Leerzeichen. Sobald die Zeile durch
// append_movement_result()/show_message() veraendert wurde, laeuft
// nichts mehr.
// Original-Startzustand: die obersten 11 Zeilen sind leer, die Cursor-
// Zeile "▶" steht immer in Zeile 12 (unterste Zeile) -- siehe
// MESSAGE_LOG_LINE_COUNT-Klassendoku. `_message_lines` hat dadurch immer
// exakt MESSAGE_LOG_LINE_COUNT Eintraege, nie mehr, nie weniger.
TypedArray<String> IngameScreen::_padded_start_lines() {
    TypedArray<String> lines;
    for (Int i = 0, i_end = MESSAGE_LOG_LINE_COUNT - 1; i < i_end; ++i) {
        lines.append(""_s);
    }
    lines.append(MOVEMENT_CURSOR);
    return lines;
}

// Farb-Pendant zu _padded_start_lines() -- alle Zeilen starten in
// DEFAULT_MESSAGE_COLOR.
TypedArray<Color> IngameScreen::_padded_start_colors() {
    TypedArray<Color> colors;
    for (Int i = 0; i < MESSAGE_LOG_LINE_COUNT; ++i) {
        colors.append(DEFAULT_MESSAGE_COLOR);
    }
    return colors;
}

// Pendant zu _padded_start_colors() fuer _message_line_color_splits -- alle
// Zeilen starten ohne Farbaufteilung (siehe _message_line_color_splits-
// Klassendoku).
TypedArray<Int> IngameScreen::_padded_start_splits() {
    TypedArray<Int> splits;
    for (Int i = 0; i < MESSAGE_LOG_LINE_COUNT; ++i) {
        splits.append(-1);
    }
    return splits;
}

// Markiert die Zeile `index` als zweifarbig: Zeichen ab `split_at` erhalten
// `secondary_color` statt der in `_message_line_colors[index]` stehenden
// Hauptfarbe (siehe _message_line_color_splits-Klassendoku). `-1` als
// `split_at` hebt eine bestehende Aufteilung wieder auf.
void IngameScreen::_set_line_split(Int index, Int split_at, Color secondary_color, Int split_at_second, Color tertiary_color) {
    if (index < 0 || index >= _message_line_color_splits.size()) {
        return;
    }
    if (index < _message_line_highlights.size()) {
        _message_line_highlights.set(index, PackedInt32Array());
    }
    _message_line_color_splits.set(index, split_at);
    _message_line_colors_secondary.set(index, secondary_color);
    _message_line_color_splits_second.set(index, split_at_second);
    _message_line_colors_tertiary.set(index, tertiary_color);
}

// Verschiebt alle vorhandenen Zeilen exakt eine Position nach oben (die
// aelteste Zeile faellt aus dem Fenster) und schreibt `text` in die neu
// frei gewordene unterste Zeile (Zeile 12). `_message_lines` bleibt dabei
// immer exakt MESSAGE_LOG_LINE_COUNT lang -- kein Nachwachsen ueber die
// Fensterhoehe hinaus, kein Kuerzen erst im Nachhinein. Neue Zeilen starten
// immer in DEFAULT_MESSAGE_COLOR (Sonderfaerbung wird von den Aufrufern
// danach explizit gesetzt, siehe show_message()) und ohne Farbaufteilung.
void IngameScreen::_push_line(String text) {
    _queue_reveal_for_line(text);
    _message_lines.pop_front();
    _message_lines.append(text);
    _message_line_colors.pop_front();
    _message_line_colors.append(DEFAULT_MESSAGE_COLOR);
    _message_line_color_splits.pop_front();
    _message_line_color_splits.append(-1);
    _message_line_colors_secondary.pop_front();
    _message_line_colors_secondary.append(DEFAULT_MESSAGE_COLOR);
    _message_line_color_splits_second.pop_front();
    _message_line_color_splits_second.append(-1);
    _message_line_colors_tertiary.pop_front();
    _message_line_colors_tertiary.append(DEFAULT_MESSAGE_COLOR);
    _message_line_highlights.pop_front();
    _message_line_highlights.append(PackedInt32Array());
    message_log_scrolled.emit();
}

void IngameScreen::_trim_and_redraw_message_log() {
    // Sicherheitsnetz: haelt die unveraenderliche Fenstergroesse auch bei
    // kuenftigen Aufrufstellen ein, die versehentlich direkt an
    // _message_lines vorbeischreiben (regulaerer Betrieb aendert die
    // Groesse nie, siehe _push_line()).
    while (_message_lines.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_lines.pop_front();
    }
    while (_message_lines.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_lines.push_front(""_s);
    }
    while (_message_line_colors.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors.pop_front();
    }
    while (_message_line_colors.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors.push_front(DEFAULT_MESSAGE_COLOR);
    }
    while (_message_line_color_splits.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_color_splits.pop_front();
    }
    while (_message_line_color_splits.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_color_splits.push_front(-1);
    }
    while (_message_line_colors_secondary.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors_secondary.pop_front();
    }
    while (_message_line_colors_secondary.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors_secondary.push_front(DEFAULT_MESSAGE_COLOR);
    }
    while (_message_line_color_splits_second.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_color_splits_second.pop_front();
    }
    while (_message_line_color_splits_second.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_color_splits_second.push_front(-1);
    }
    while (_message_line_colors_tertiary.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors_tertiary.pop_front();
    }
    while (_message_line_colors_tertiary.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_colors_tertiary.push_front(DEFAULT_MESSAGE_COLOR);
    }
    while (_message_line_highlights.size() > MESSAGE_LOG_LINE_COUNT) {
        _message_line_highlights.pop_front();
    }
    while (_message_line_highlights.size() < MESSAGE_LOG_LINE_COUNT) {
        _message_line_highlights.push_front(PackedInt32Array());
    }
    TypedArray<String> display_lines = _message_lines.duplicate();
    Int last_index = display_lines.size() - 1;
    // Verallgemeinert (Nutzerhinweis 2026-08-05): frueher nur bei exakt "▶"
    // (reine Cursor-Zeile), jetzt fuer jede Zeile, die gerade auf Eingabe
    // wartet -- siehe _awaiting_input_on_current_line-Klassendoku. Der
    // Cursor-Textinhalt selbst ("▶" oder "-RICHTUNG? " etc.) steht bereits
    // unveraendert in der Zeile, hier wird nur das Folgezeichen angehaengt.
    // Es steht ab jetzt dauerhaft da (frueher wechselte es mit einem
    // Leerzeichen): animiert wird beim Zeichnen, nicht im Text.
    if (last_index >= 0 && _awaiting_input_on_current_line) {
        display_lines.set(last_index, display_lines[last_index] + CURSOR_FOLLOWUP_GLYPH);
    }
    _message_label->set_text("\n"_s.join(PackedStringArray(display_lines)));
    _apply_reveal_limit();
    _message_label->set_line_colors(_message_line_colors.duplicate());
    _message_label->set_line_color_splits(_message_line_color_splits.duplicate());
    _message_label->set_line_colors_secondary(_message_line_colors_secondary.duplicate());
    _message_label->set_line_color_splits_second(_message_line_color_splits_second.duplicate());
    _message_label->set_line_colors_tertiary(_message_line_colors_tertiary.duplicate());
    _message_label->highlight_color = DEFAULT_MESSAGE_COLOR;
    _message_label->set_line_highlight_columns(_message_line_highlights.duplicate());
}

// Der sichtbare Fensterinhalt als Liste `[{"text": …, "color": …}]`
// (Abweichung Nr. 262).
//
// Kampf und Weltkarte sind im Original **derselbe** Treiber (`twna`): beim
// Kampfende wechselt kein Bildschirm, das Meldungsfenster laeuft mit seinem
// ganzen Inhalt weiter. Der Port wechselt dafuer die Szene -- damit dabei
// nichts verlorengeht, nimmt er das Fenster mit.
Array IngameScreen::snapshot_message_lines() {
    Array snapshot;
    for (Int index = 0, index_end = _message_lines.size(); index < index_end; ++index) {
        Color color = DEFAULT_MESSAGE_COLOR;
        if (index < _message_line_colors.size()) {
            color = _message_line_colors[index];
        }
        snapshot.append(dict(
            {{"text"_s, _message_lines[index]},
             {"color"_s, color},  // Farbwechsel mitten in der Zeile (`-RICHTUNG? WEST`), Nr. 423.

             {"split"_s, _message_line_color_splits[index]},
             {"color2"_s, _message_line_colors_secondary[index]},
             {"split2"_s, _message_line_color_splits_second[index]},
             {"color3"_s, _message_line_colors_tertiary[index]}}));
    }
    return snapshot;
}

// Gegenstueck zu snapshot_message_lines(): setzt den Fensterinhalt.
//
// Die abschliessende Cursorzeile wird **nicht** uebernommen -- sie gehoert
// dem Zugkopf der neuen Szene, die sie selbst schreibt (`show_idle_cursor()`
// direkt im Anschluss). Ohne diesen frischen Zugkopf klebte die erste
// Meldung der neuen Szene am uebernommenen Text: im ersten Anlauf stand
// dort "3 GOLDSTÜCKE!WARTEN...", im zweiten fehlte dem "WARTEN..." das
// Dreieck, das im Original aus Z. 9 stammt.
// `keep_trailing_blanks`: nach Sieg und Flucht stehen vor dem naechsten
// Dreieck eine bzw. zwei Leerzeilen (Z. 157/257 und Z. 151/537, Nr. 429).
void IngameScreen::restore_message_lines(Array snapshot, bool keep_trailing_blanks) {
    if (_message_label == nullptr || snapshot.is_empty()) {
        return;
    }
    finish_text_reveal();
    Array lines = snapshot.duplicate();
    while (!lines.is_empty()) {
        Dictionary last = lines[lines.size() - 1].to<Dictionary>();
        if (to_string(last.get("text"_s, ""_s)).begins_with(MOVEMENT_CURSOR)) {
            lines.pop_back();
            continue;
        }
        break;
    }
    while (!keep_trailing_blanks && !lines.is_empty() && to_string(invoke(lines[lines.size() - 1], "get"_s, "text"_s, ""_s)).is_empty()) {
        lines.pop_back();
    }
    if (lines.is_empty()) {
        return;
    }
    while (lines.size() > MESSAGE_LOG_LINE_COUNT) {
        lines.pop_front();
    }
    for (Int index = 0; index < MESSAGE_LOG_LINE_COUNT; ++index) {
        Int offset = index - (MESSAGE_LOG_LINE_COUNT - lines.size());
        if (offset < 0) {
            set_message_log_line(index, ""_s);
            continue;
        }
        Dictionary entry = lines[offset].to<Dictionary>();
        Color color = DEFAULT_MESSAGE_COLOR;
        if (entry.has("color"_s)) {
            color = entry["color"_s].to<Color>();
        }
        set_message_log_line(index, to_string(entry.get("text"_s, ""_s)), color);
        if (entry.has("split"_s)) {
            _set_line_split(
                index, entry["split"_s].to<Int>(), entry["color2"_s].to<Color>(), entry["split2"_s].to<Int>(),
                entry["color3"_s].to<Color>());
        }
    }
    _trim_and_redraw_message_log();
}

// Original-Startzustand: 11 leere Zeilen plus eine Cursor-Zeile in Zeile
// 12, wartend auf die erste Eingabe (siehe _padded_start_lines()).
void IngameScreen::clear_message() {
    finish_text_reveal();
    _message_lines = _padded_start_lines();
    _message_line_colors = _padded_start_colors();
    _message_line_color_splits = _padded_start_splits();
    _message_line_colors_secondary = _padded_start_colors();
    _message_line_color_splits_second = _padded_start_splits();
    _message_line_colors_tertiary = _padded_start_colors();
    _message_line_highlights.clear();
    _awaiting_input_on_current_line = true;
    _trim_and_redraw_message_log();
}

// Leert das Startfenster samt seinem Cursor (Abweichung Nr. 402) -- fuer
// Orte, die mit einer Erzaehlung statt mit der Befehlszeile beginnen.
void IngameScreen::clear_start_cursor() {
    if (_message_label == nullptr) {
        return;
    }
    clear_message();
    _message_lines.set(_message_lines.size() - 1, ""_s);
    _awaiting_input_on_current_line = false;
    _trim_and_redraw_message_log();
}

void IngameScreen::show_prompt(String text) {
    if (_prompt_label != nullptr) {
        _prompt_label->set_text(text);
    }
}

void IngameScreen::set_status_line(String text) {
    if (_status_line_label != nullptr) {
        _status_line_label->set_text(text);
    }
}

bool IngameScreen::is_debug_visible() {
    return _debug_overlay != nullptr && _debug_overlay->visible;
}

void IngameScreen::set_debug_visible(bool visible_state) {
    if (_debug_overlay != nullptr) {
        _debug_overlay->visible = visible_state;
    }
}

void IngameScreen::set_debug_text(String text) {
    if (_debug_label != nullptr) {
        _debug_label->text = text;
    }
}

String IngameScreen::get_debug_text() {
    return _debug_label != nullptr ? _debug_label->text : ""_s;
}

// Erlaubt Controllern (z.B. DruidCottageController fuer den
// Heilungs-Blitzeffekt) den Bildschirmhintergrund voruebergehend zu
// veraendern, ohne selbst Kenntnis vom internen Background-Knoten zu haben.
Color IngameScreen::get_background_color() {
    return _background != nullptr ? _background->color : Color::BLACK;
}

//
// Nr. 509: Schwarz IST auf dem C64 die Bildschirmfarbe (`$D021`). Wechselt
// sie, leuchten auch die schwarzen Teile von Karte, Figuren und Schrift --
// das erledigt `PaperFlash` ueber dem fertigen Bild.
void IngameScreen::set_background_color(Color color) {
    if (_background != nullptr) {
        _background->color = color;
    }
    if (_paper_flash != nullptr) {
        _paper_flash->visible = color != Color::BLACK;
        cast<ShaderMaterial>(_paper_flash->material)->set_shader_parameter("paper"_s, color);
    }
}

void IngameScreen::_configure_background() {
    if (_background != nullptr) {
        _background->color = Color::BLACK;
        _background->set_size(Vector2(SCREEN_SIZE));
    }
}

// Bildschirmblitz eines Originaleffekts (`POKE53280`/`POKE53281`).
//
// Im Original ist der Blitz kein eigener Effekt, sondern die zweite Haelfte
// des Klangs -- dieselbe BASIC-Zeile setzt SID und Bildschirmfarbe (siehe
// docs/original_sound_effect_synthesis.md Abschnitt 3). Deshalb kommt er hier
// auch aus derselben Quelle: OriginalAudioController sendet
// `screen_flash_changed` waehrend der Effekt laeuft.
//
// `POKE53281` (Hintergrund) trifft das Background-Rechteck -- das ist der
// Port-Gegenwert zur Hintergrundfarbe des VIC-II.
//
// `POKE53280` (Rahmen) hat im Port KEINE Flaeche: der C64-Rahmen liegt
// ausserhalb der 320x200, und der Port rendert genau diese 320x200.
//
// BEWUSSTE ABWEICHUNG vom Original (Auftraggeberentscheidung 2026-08-28,
// Abweichung Nr. 223): **der Rahmen wird nicht nachgebaut.** Das ist kein
// offener Punkt mehr und war bis dahin an drei Stellen als einer notiert.
//
// Was dabei bekannt ist und bewusst in Kauf genommen wird (gemessen in
// Nr. 222.10 ueber alle 98 `POKE53280`-Stellen aller Treiber):
//
//   * Der Rahmen traegt im Original KEINE Information -- Zeile 1 jedes
//     Treibers setzt ihn schwarz, und jeder Blitz setzt ihn sofort zurueck.
//     Es gibt keine bleibende Rahmenfarbe.
//   * Die Mehrheit der Blitze faerbt Hintergrund UND Rahmen; die bleiben
//     zur Haelfte sichtbar.
//   * VIER Stellen blitzen NUR den Rahmen. Die sind im Port deshalb
//     ausschliesslich HOERBAR, nicht sichtbar: die Trainingsszenen in
//     `twnc` Z. 1080 (Attacke/Parade), `twne` Z. 1162 (Staerke),
//     `twnf` Z. 1115 (Gewandtheit), `twng` Z. 1115 (Charisma) -- sieben bis
//     zehn Blitze lang laeuft dort der Klang ohne Bild.
//   * Vier weisse Selbstzauber blitzen umgekehrt nur den Hintergrund
//     (`twna` 309/319/325/341, in `twnm`/`twnp` bytegleich) -- dort ist der
//     Port ohnehin vollstaendig originalgetreu.
//
// Der Wert wird weiter gemerkt (`last_border_color_index`), aber NICHT als
// Platzhalter fuer einen kuenftigen Rahmen, sondern damit ein Rahmenpoke
// nicht versehentlich das Hintergrundrechteck faerbt. Genau das haelt
// `tests/test_screen_flash.gd` fest.
void IngameScreen::apply_screen_flash(Int register_, Int color_index) {
    switch (register_) {
        case C64Palette::BACKGROUND_REGISTER: {
            last_background_color_index = color_index;
            set_background_color(C64Palette::color(color_index));
            break;
        }
        case C64Palette::BORDER_REGISTER: {
            last_border_color_index = color_index;
            break;
        }
    }
}

// Zurueck auf den Ruhezustand. Das Original laesst die Farbe stehen, bis die
// naechste Zeile sie setzt; der Port stellt Schwarz wieder her, weil sein
// Ruhezustand schwarz ist (_configure_background()).
void IngameScreen::reset_screen_flash() {
    last_background_color_index = 0;
    last_border_color_index = 0;
    set_background_color(Color::BLACK);
}

// Kartenbox und Statusbox brauchen unterschiedliche Eckenkombinationen an
// ihrer gemeinsamen Beruehrungsstelle oben (T-Verbindungsstueck statt
// einer einfachen 90-Grad-Ecke, siehe docs/ingame_border_analysis.md und
// tools/extract_ingame_border.py Modul-Docstring). Der Atlas enthaelt
// deshalb zwei nebeneinanderliegende 3x3-Nine-Patch-Bloecke ("map" und
// "status"), ausgewaehlt per `region_rect`.
void IngameScreen::_configure_borders() {
    if (!ResourceLoader::exists(BORDER_ATLAS_PATH)) {
        push_error("IngameScreen: Rahmenatlas fehlt: %s"_s % BORDER_ATLAS_PATH);
        return;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(BORDER_ATLAS_PATH));
    if (texture == nullptr) {
        push_error("IngameScreen: Rahmenatlas konnte nicht geladen werden."_s);
        return;
    }
    Dictionary block_regions = _load_border_block_regions();
    if (_map_border != nullptr) {
        _map_border->texture = texture;
        _map_border->region_rect = block_regions.get("map"_s, Rect2()).to<Rect2>();
        _map_border->modulate = BORDER_COLOR();
        _map_border->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        _configure_nine_patch_margins(_map_border);
        _map_border->position = Vector2(MAP_ORIGIN - Vector2i(CHAR_SIZE.x, CHAR_SIZE.y));
        // Breite und Hoehe bleiben symmetrisch (1 Zeichen Rand je Seite).
        // Die letzte Bildschirmzeile bleibt als durchgehender schwarzer Balken
        // ausserhalb des Kartenrahmens frei.
        Int map_border_width = MAP_SIZE.x + CHAR_SIZE.x * 2;
        Int map_border_height = MAP_SIZE.y + CHAR_SIZE.y * 2;
        _map_border->set_size(Vector2(double(map_border_width), double(map_border_height)));
    }
    // Abweichung Nr. 203: die beiden Kaesten teilen sich Bildschirmspalte 23.
    // In elf der zwoelf gemeinsamen Zellen zeichnen beide dasselbe Zeichen
    // ($72 in Zeile 0, $23 in den Zeilen 1-10) -- die Ueberlagerung faellt
    // nicht auf. In Zeile 11 schon: dort setzt der Kartenkasten seine
    // durchgehende Kante $23, der Statuskasten seine Sonderecke $6B darueber.
    //
    // $6B ist ein "Verjuengungs"-Muster: die linke der beiden Vertikallinien
    // laeuft weiter, die rechte endet. Genau dort ist es TRANSPARENT -- die
    // Kante darunter scheint durch, und die Verjuengung verschwindet. Sechs
    // Pixel, maschinell nachgerechnet (Bitmasken aus `ddd.chra.prg`).
    //
    // Eine deckende Maske dazwischen loescht die Kartenkante in genau dieser
    // Zelle. Sie liegt in der Szene zwischen MapBorder und StatusBorder, wird
    // also nach der Karte und vor dem Statusrahmen gezeichnet.
    if (_status_corner_mask != nullptr) {
        _status_corner_mask->position = Vector2(double(STATUS_AREA_ORIGIN.x), double(STATUS_AREA_SIZE.y - CHAR_SIZE.y));
        _status_corner_mask->set_size(Vector2(CHAR_SIZE));
        _status_corner_mask->color = Color::BLACK;
    }
    if (_status_border != nullptr) {
        _status_border->texture = texture;
        _status_border->region_rect = block_regions.get("status"_s, Rect2()).to<Rect2>();
        _status_border->modulate = BORDER_COLOR();
        _status_border->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        _configure_nine_patch_margins(_status_border);
        // Anders als die Kartenbox liegt die Statusbox mit ihrer rechten/oberen
        // Kante direkt am Bildschirmrand (320px Breite) -- der Rahmen darf
        // hier nicht wie bei der Karte zusaetzlich nach aussen wachsen, sonst
        // rage er ueber x=320 hinaus. STATUS_AREA_ORIGIN/SIZE ist bereits die
        // aussenkante der Box. Die Box ist kuerzer als die Bildschirmhoehe --
        // darunter liegt der unumrahmte Meldungsbereich (siehe
        // docs/ingame_border_analysis.md Abschnitt 10).
        _status_border->position = Vector2(STATUS_AREA_ORIGIN);
        _status_border->set_size(Vector2(STATUS_AREA_SIZE));
    }
}

Dictionary IngameScreen::_load_border_block_regions() {
    Dictionary regions;
    if (!FileAccess::file_exists(BORDER_JSON_PATH)) {
        push_error("IngameScreen: Rahmen-Metadaten fehlen: %s"_s % BORDER_JSON_PATH);
        return regions;
    }
    Ref<FileAccess> file = FileAccess::open(BORDER_JSON_PATH, FileAccess::READ);
    Ref<JSON> json = make<JSON>();
    if (json->parse(file->get_as_text()) != OK) {
        file->close();
        push_error("IngameScreen: Rahmen-Metadaten sind kein gueltiges JSON."_s);
        return regions;
    }
    file->close();
    Dictionary root = json->get_data().to<Dictionary>();
    Dictionary blocks = root.get("blocks"_s, Dictionary()).to<Dictionary>();
    for (Variant block_name : blocks.keys()) {
        Dictionary region = invoke(blocks[block_name], "get"_s, "region"_s, Dictionary()).to<Dictionary>();
        regions.set(
            block_name, Rect2(
                            double(to_int(region.get("x"_s, 0))), double(to_int(region.get("y"_s, 0))),
                            double(to_int(region.get("width"_s, 0))), double(to_int(region.get("height"_s, 0)))));
    }
    return regions;
}

void IngameScreen::_configure_nine_patch_margins(Ref<NinePatchRect> nine_patch) {
    nine_patch->patch_margin_left = CHAR_SIZE.x;
    nine_patch->patch_margin_top = CHAR_SIZE.y;
    nine_patch->patch_margin_right = CHAR_SIZE.x;
    nine_patch->patch_margin_bottom = CHAR_SIZE.y;
    nine_patch->axis_stretch_horizontal = NinePatchRect::AXIS_STRETCH_MODE_TILE;
    nine_patch->axis_stretch_vertical = NinePatchRect::AXIS_STRETCH_MODE_TILE;
}

// --- Zeichenweiser Textaufbau: Steuerung (siehe REVEAL_STEP_*) ---

// Liest die Projekteinstellungen. Fehlen sie, bleibt es bei den Vorgaben
// im Klassenkopf -- das Spiel laeuft also auch ohne Eintrag in
// project.godot, und Tests koennen die Felder direkt setzen.
void IngameScreen::_load_text_output_settings() {
    if (ProjectSettings::has_setting(TEXT_OUTPUT_SPEED_SETTING)) {
        text_output_speed_factor = to_float(ProjectSettings::get_setting(TEXT_OUTPUT_SPEED_SETTING));
    }
    if (ProjectSettings::has_setting(TEXT_OUTPUT_ENABLED_SETTING)) {
        text_output_reveal_enabled = truthy(ProjectSettings::get_setting(TEXT_OUTPUT_ENABLED_SETTING));
    }
}

bool IngameScreen::_reveal_active() {
    return text_output_reveal_enabled && text_output_speed_factor > 0.0;
}

// Kosten eines Schrittes, skaliert mit dem eingestellten Tempo.
//
// Die Wortergaenzungspause ist die Ausnahme: sie ist keine gemessene
// Originaldauer, sondern eine gewaehlte Wirkung (Nr. 294), und laeuft
// deshalb ungeteilt durch -- sonst waere sie bei `speed_factor 4.0` wieder
// unsichtbar, also genau das, wogegen sie gebaut wurde.
double IngameScreen::_reveal_step_seconds(Int kind, Int index) {
    if (kind == REVEAL_STEP_PAUSE) {
        // Eine Pause mit eigener Laenge (Nr. 288, Restpunkt) steht in
        // `_reveal_pause_seconds`; ohne Eintrag gilt die feste
        // Wortergaenzungspause aus Nr. 294.
        if (index >= 0 && _reveal_pause_seconds.has(index)) {
            return to_float(_reveal_pause_seconds[index]);
        }
        return KEYWORD_COMPLETION_PAUSE_SECONDS;
    }
    if (kind == REVEAL_STEP_COMPLETION_CHARACTER) {
        return WORD_COMPLETION_SECONDS_PER_CHARACTER;
    }
    double base = kind == REVEAL_STEP_LINE_BREAK ? OriginalTiming::TEXT_OUTPUT_SECONDS_PER_LINE_BREAK
                                                 : OriginalTiming::TEXT_OUTPUT_SECONDS_PER_CHARACTER;
    return base / text_output_speed_factor;
}

// Eine neue Zeile wird angehaengt: erst der Zeilenwechsel, dann ihre
// Zeichen. Auch eine LEERE Zeile bekommt ihren Zeilenwechsel -- im
// Original kostet `SYS5681` dort genauso viel.
void IngameScreen::_queue_reveal_for_line(String line_text) {
    if (!_reveal_active()) {
        return;
    }
    _drop_finished_reveal_steps();
    _reveal_steps.append(REVEAL_STEP_LINE_BREAK);
    for (Int _i = 0, i_end = line_text.length(); _i < i_end; ++_i) {
        _reveal_steps.append(REVEAL_STEP_CHARACTER);
    }
    _hidden_chars += line_text.length();
}

// Ein ANGEHAENGTER Teil derselben Zeile: nur seine Zeichen, kein
// Zeilenwechsel (Abweichung Nr. 293). `SYS5681` laeuft hier nicht -- das
// Original haengt in Z. 2810 an die stehende Zeile an.
// `pause_after` haengt die Wortergaenzungspause hinter die Zeichen
// (Nr. 294). Sie steht damit VOR allem, was danach eingereiht wird -- der
// Antworttext wartet automatisch mit, ohne dass ein Controller oder ein
// Wartezustand des Renderers etwas davon wissen muss.
void IngameScreen::_queue_reveal_for_append(String text, bool is_word_completion) {
    if (!_reveal_active() || text.is_empty()) {
        return;
    }
    _drop_finished_reveal_steps();
    // Eine Wortergaenzung baut sich SICHTBAR auf (30 ms je Zeichen), ein
    // Tastenecho im Originaltempo. Ohne das ist die Pause dahinter
    // wirkungslos: acht Zeichen kosten sonst 4 ms, und was man nicht
    // wachsen sieht, trennt auch nichts (Nr. 294, zweiter Teil).
    bool sichtbar = is_word_completion && !text.strip_edges().is_empty();
    Int schritt = sichtbar ? REVEAL_STEP_COMPLETION_CHARACTER : REVEAL_STEP_CHARACTER;
    for (Int _i = 0, i_end = text.length(); _i < i_end; ++_i) {
        _reveal_steps.append(schritt);
    }
    _hidden_chars += text.length();
    // Die Pause nur hinter einer SICHTBAREN Ergaenzung. Hat ein
    // Schluesselwort keine, druckt das Original in Z. 440 ein blosses
    // Leerzeichen -- dort haette sie keinen erkennbaren Anlass und wirkte
    // wie ein Haenger.
    if (sichtbar) {
        _reveal_steps.append(REVEAL_STEP_PAUSE);
    }
}

// Haelt die Warteschlange kurz: bereits abgearbeitete Schritte vorne weg.
void IngameScreen::_drop_finished_reveal_steps() {
    if (_reveal_index <= 0) {
        return;
    }
    _reveal_steps = _reveal_steps.slice(_reveal_index);
    // Die Pausendauern haengen am SCHRITTINDEX -- wandert die Schlange nach
    // vorn, muessen sie mitwandern. Was bereits abgearbeitet ist, faellt weg.
    if (!_reveal_pause_seconds.is_empty()) {
        Dictionary verschoben;
        for (Variant schluessel : _reveal_pause_seconds.keys()) {
            Int neu_index = to_int(schluessel) - _reveal_index;
            if (neu_index >= 0) {
                verschoben.set(neu_index, _reveal_pause_seconds[schluessel]);
            }
        }
        _reveal_pause_seconds = verschoben;
    }
    _reveal_index = 0;
}

// Gibt dem Label die Zeichengrenze. Die Deckelung auf die tatsaechliche
// Zeichenzahl ist ein Sicherheitsnetz: kommen mehr Zeilen auf einmal, als
// das Fenster fasst, sind die aeltesten schon herausgescrollt, bevor sie
// aufgebaut werden konnten -- ohne Deckel bliebe das Fenster dann leer.
void IngameScreen::_apply_reveal_limit() {
    if (_message_label == nullptr) {
        return;
    }
    if (!_reveal_active() || _hidden_chars <= 0) {
        _message_label->set_hidden_tail_characters(0);
        return;
    }
    // Der Eingabecursor haengt als eigenes Zeichen hinter dem Text, ohne in
    // `_hidden_chars` zu stehen. Ohne ihn mitzuzaehlen, war immer ein
    // Zeichen zu viel sichtbar -- im Kampf der erste Buchstabe der Meldung
    // (Nr. 386).
    Int cursor_glyphs = _awaiting_input_on_current_line ? 1 : 0;
    _message_label->set_hidden_tail_characters(mini(_hidden_chars + cursor_glyphs, _message_label->get_total_character_count()));
}

void IngameScreen::_process(double delta) {
    if (_reveal_index >= _reveal_steps.size()) {
        return;
    }
    _reveal_accum += delta;
    Int revealed = 0;
    while (_reveal_index < _reveal_steps.size()) {
        Int kind = _reveal_steps[_reveal_index];
        double cost = _reveal_step_seconds(kind, _reveal_index);
        if (_reveal_accum + REVEAL_EPSILON_SECONDS < cost) {
            break;
        }
        _reveal_accum -= cost;
        _reveal_index += 1;
        // Beide Zeichenarten geben ein Zeichen frei -- sie unterscheiden
        // sich nur in den Kosten (Nr. 294, zweiter Teil). Ein
        // `REVEAL_STEP_PAUSE` dagegen traegt keines und faellt hier durch.
        if (kind == REVEAL_STEP_CHARACTER || kind == REVEAL_STEP_COMPLETION_CHARACTER) {
            _hidden_chars = maxi(0, _hidden_chars - 1);
            revealed += 1;
        }
    }
    if (_reveal_index >= _reveal_steps.size()) {
        _reveal_steps = PackedByteArray();
        _reveal_index = 0;
        _reveal_accum = 0.0;
        _hidden_chars = 0;
        revealed += 1;
    }
    if (revealed > 0) {
        _apply_reveal_limit();
    }
}

// Zeigt den gesamten Fensterinhalt sofort. Wird ueberall dort gerufen, wo
// der Spieler an der Reihe ist -- eine Eingabe beweist, dass die Ausgabe
// davor fertig war.
void IngameScreen::finish_text_reveal() {
    _reveal_steps = PackedByteArray();
    _reveal_index = 0;
    _reveal_accum = 0.0;
    _hidden_chars = 0;
    _apply_reveal_limit();
}

// Laeuft gerade ein Aufbau? Fuer Aufrufer, die auf das Ende warten wollen.
bool IngameScreen::is_text_revealing() {
    return _reveal_index < _reveal_steps.size();
}

// Anzahl der noch nicht gezeichneten Zeichen (0 = alles sichtbar).
Int IngameScreen::get_hidden_character_count() {
    return _hidden_chars;
}

// Reiht eine Wartezeit EIGENER Laenge in den Textaufbau ein.
//
// **Abweichung Nr. 288, Restpunkt.** Das Original zeigt die Trefferansage
// (`twna` Z. 122-147) **vor** dem Gegnerzug (Z. 158-217); der Port gab
// beide Meldungsbloecke im selben Augenblick aus, waehrend die Bahnen erst
// danach flogen. Eine Pause dazwischen trennt sie wieder -- und zwar so,
// dass `_message_lines` **sofort vollstaendig** bleibt: verzoegert wird nur,
// wie viel davon gezeichnet ist.
//
// Das ist dieselbe Bauform wie bei der Wortergaenzung (Nr. 294) und
// derselbe Grundsatz wie in Nr. 288, zweiter Teil: *verzoegere das Bild,
// nicht den Zustand.* Ein Umbau von `_perform_player_action()` zur
// Koroutine haette die Meldungen erst nach der Animation in den Puffer
// gelegt und damit fuenf Pruefmasse gekippt, die den Zustand direkt nach
// der Eingabe lesen.
//
// `seconds <= 0` reiht nichts ein -- ein Zug ohne Bahn braucht keine Pause.
void IngameScreen::queue_reveal_pause(double seconds) {
    if (!_reveal_active() || seconds <= 0.0) {
        return;
    }
    _drop_finished_reveal_steps();
    _reveal_pause_seconds.set(_reveal_steps.size(), seconds);
    _reveal_steps.append(REVEAL_STEP_PAUSE);
}

// Restdauer der Aufbauwarteschlange in Sekunden.
//
// Der Gegenwert zu `get_hidden_character_count()`: die Zeichenzahl sagt,
// WIE VIEL noch aussteht, diese Zahl sagt, WIE LANGE. Erst damit ist eine
// reine Wartezeit ueberhaupt messbar -- ein `REVEAL_STEP_PAUSE` traegt kein
// einziges Zeichen bei (Nr. 294), taucht in der Zeichenzahl also gar nicht
// auf. Das bereits verbrauchte Zeitguthaben (`_reveal_accum`) ist
// abgezogen.
double IngameScreen::get_pending_reveal_seconds() {
    double total = 0.0;
    for (Int i = _reveal_index, i_end = _reveal_steps.size(); i < i_end; ++i) {
        total += _reveal_step_seconds(_reveal_steps[i], i);
    }
    return maxf(0.0, total - _reveal_accum);
}

// Tempo zur Laufzeit setzen. `1.0` = Originaltempo, `2.0` = doppelt so
// schnell (Vorgabe). Werte <= 0 schalten den Aufbau ab.
void IngameScreen::set_text_output_speed_factor(double factor) {
    text_output_speed_factor = factor;
    if (!_reveal_active()) {
        finish_text_reveal();
    }
}

static const ClassBinder<IngameScreen> binder_IngameScreen("IngameScreen", "res://scripts/ui/ingame_screen.gd", [](ClassInfo& c) {
    c.field("spell_concentration_seconds", &IngameScreen::spell_concentration_seconds);
    c.field("_message_line_colors", &IngameScreen::_message_line_colors);
    c.field("_message_line_color_splits", &IngameScreen::_message_line_color_splits);
    c.field("_message_line_colors_secondary", &IngameScreen::_message_line_colors_secondary);
    c.field("_message_line_color_splits_second", &IngameScreen::_message_line_color_splits_second);
    c.field("_message_line_colors_tertiary", &IngameScreen::_message_line_colors_tertiary);
    c.field("_message_lines", &IngameScreen::_message_lines);
    c.method("append_movement_result", &IngameScreen::append_movement_result, [] {
        return array({IngameScreen::DEFAULT_MESSAGE_COLOR, false, false});
    });
    c.method("show_idle_cursor", &IngameScreen::show_idle_cursor);
    c.method("is_idle_cursor_showing", &IngameScreen::is_idle_cursor_showing);
    c.method("has_corner_wait_marker", &IngameScreen::has_corner_wait_marker);
    c.method("append_message_line", &IngameScreen::append_message_line, [] { return array({IngameScreen::DEFAULT_MESSAGE_COLOR, 0}); });
    c.method("set_message_log_line", &IngameScreen::set_message_log_line, [] { return array({IngameScreen::DEFAULT_MESSAGE_COLOR}); });
    c.method("set_debug_visible", &IngameScreen::set_debug_visible);
    c.method("set_debug_text", &IngameScreen::set_debug_text);
    c.method("get_debug_text", &IngameScreen::get_debug_text);
});

}  // namespace ddd
