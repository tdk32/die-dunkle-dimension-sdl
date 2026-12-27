// Uebersetzt aus scripts/turns/round_timer_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class RoundTimerResult;

class RoundTimerService : public RefCounted {
    DDD_CLASS(RoundTimerService, RefCounted)
public:
    // Originalgetreuer Rundentimer (siehe
    // docs/original_round_timer_and_auto_wait_analysis.md). Bildet
    // `ddd.twna.prg` Z. 9/13/14 nach: ein reiner Sekundenzaehler, der bei
    // Ablauf denselben Aktionspfad wie manuelles Warten anstossen soll --
    // dieser Service fuehrt diese Aktion selbst NICHT aus (keine UI, kein
    // WorldTurn, kein Szenenwechsel), sondern meldet ueber advance() genau
    // einmal pro Ablauf `auto_wait_requested=true` (Doppelschutz via
    // RoundTimerState.AUTO_WAIT_REQUESTED/RESOLVING). Der Aufrufer entscheidet,
    // was "Warten" bedeutet, und ruft anschliessend reset() auf.
    //
    // GEMESSEN am 2026-08-12 -- und zwar IM LAUFENDEN SPIEL, nicht in nacktem
    // BASIC. Der Unterschied ist gross und war die eigentliche Lehre dieser
    // Messreihe (siehe Analyse Abschnitt 3):
    //
    //   Schleife                     nacktes BASIC   im Spiel gemessen
    //   Weltkarte, Erkundung            470 Jiffies      598 Jiffies
    //   Weltkarte, Kampfbefehl          627 Jiffies      753 Jiffies
    //
    // Methode im Spiel: die BASIC-Variable `Z` steht in der Variablentabelle
    // (ueber `VARTAB` $2D/$2E zu finden, Eintrag `5A 00`). Emulation anhalten,
    // Jiffyuhr ($A0-$A2) UND `Z` im selben Halt lesen, weiterlaufen lassen,
    // erneut anhalten und lesen. Die Rate ist die Differenz beider Werte --
    // beide Messungen muessen aus demselben Halt stammen, sonst passt das Paar
    // nicht zusammen.
    //
    // **Zur Staffelung nach Programmposition** (Stand 2026-08-13, alle fuenf
    // Schleifen im laufenden Spiel gemessen): ein rueckwaertsgerichtetes `GOTO`
    // sucht seine Zielzeile ab dem Programmanfang, und das kostet messbar Zeit
    // je durchlaufener Zeile. In `twna` folgen die drei Messwerte diesem
    // Zusammenhang sehr genau:
    //
    //   Zielzeile   Zeilen davor   gemessen   Gesetz 0,882 + 0,00508*n
    //      74            74         1,270           1,258   (-1,0 %)
    //     103           103         1,390           1,405   (+1,1 %)
    //     233           233         2,068           2,065   (-0,1 %)
    //
    // **Damit ist die frueher offene Frage entschieden**: die Buchstabenabfrage
    // in Z. 233 ist nicht deshalb langsamer, weil sie EINZEILIG gebaut ist,
    // sondern weil ihr Sprungziel 233 Zeilen hinter dem Programmanfang liegt.
    // Die einzeilige Bauform faellt in derselben Geraden nicht auf.
    //
    // **Das Gesetz taugt trotzdem nicht als Ersatz fuer eine Messung.** Ueber
    // den Treiber hinaus stimmt es nur grob: fuer `twnm` sagt es 0,918 und
    // 1,349 voraus, gemessen wurden 0,985 und 1,303 (-6,8 % / +3,6 %). Jeder
    // Treiber hat seine eigene Zeilenlaengenverteilung.
    //
    // Konsequenz fuer diese Klasse: **jede Schleife traegt ihren eigenen
    // gemessenen Wert.** Geerbte Werte gibt es seit dem 2026-08-13 keine mehr
    // -- und der Grund dafuer ist ein Messergebnis: die Richtungsabfrage
    // (Z. 103/104) war die bestmoegliche Naeherung ueberhaupt (gleicher
    // Treiber, gleiche Bauform, 29 Zeilen Abstand) und lag trotzdem 11 %
    // daneben; die Dungeonerkundung lag 23 % daneben.
    //
    // Zweite Gegenprobe: eine fruehere Sitzung mass in der Druidenhuette
    // (`twnb`, 300 Schritte) rund 5,2 s, also 1,04 Jiffies je Schritt -- dieselbe
    // Groessenordnung wie die 1,28 hier und weit ueber dem nackten BASIC.
    //
    // Die Jiffyuhr laeuft auf dem PAL-C64 mit rund 60 Hz (siehe
    // [[reference_kernal_irq_is_60hz_on_pal]]).
    static constexpr double JIFFY_HZ = 60.0;
    // twna Z. 13/14 -- Leerlauf der Weltkarte. Volle Spanne vom Cursor bis
    // `WARTEN...` an der Jiffyuhr, an zwei Orten: 598 / 599 / 597 / 597
    // (2026-12-24, Abweichung Nr. 354). Bis dahin standen hier 769 aus
    // Stichproben von `Z`; deren Rate (1,281) ist die des KAMPFES (1,270) --
    // das Bild war damals nicht mitgelesen worden. Zum Gesetz unten (0,948
    // J je Schritt bei 13 Zeilen davor) passen nur die 598.
    static constexpr Int DEFAULT_DURATION_JIFFIES = 598;
    static constexpr double DEFAULT_DURATION_SECONDS = double(DEFAULT_DURATION_JIFFIES) / JIFFY_HZ;
    // twna Z. 74/75 -- Befehlseingabe des Taktikkampfs. Eine Paarstichprobe im
    // laufenden Kampf (1,256 Jiffies je Schritt).
    static constexpr Int COMBAT_DURATION_JIFFIES = 753;
    static constexpr double COMBAT_DURATION_SECONDS = double(COMBAT_DURATION_JIFFIES) / JIFFY_HZ;
    // twna Z. 103/104 -- Richtungsabfrage des Taktikkampfs ("KEINE").
    // **Im laufenden Kampf gemessen** (2026-08-13): 1,390 Jiffies je Schritt
    // aus drei Stichproben (1,4070 / 1,3846 / 1,3788), Streuung 2 %.
    //
    // Sie war bis dahin die "beste Naeherung, die es gibt" -- gleicher Treiber,
    // gleiche zweizeilige Bauform, nur 29 Zeilen von der Befehlseingabe
    // entfernt -- und lag trotzdem **11 % daneben**. Genau das ist der Grund,
    // warum diese Klasse keine geerbten Werte mehr fuehrt, wo eine Messung
    // moeglich ist.
    static constexpr Int DIRECTION_PROMPT_DURATION_JIFFIES = 834;
    static constexpr double DIRECTION_PROMPT_DURATION_SECONDS = double(DIRECTION_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    // twna Z. 233/292 -- Buchstabenabfrage (Vorgabewaffe bzw. "KEINER").
    // **Im laufenden Spiel gemessen** (2026-08-12): 2,056 Jiffies je Schritt,
    // also 1233 Jiffies fuer 600 Schritte = 20,6 s. Zweite, gruebere
    // Stichprobe: 2,049 -- reproduziert.
    //
    // Das ist der Beleg dafuer, dass die Schleifen eines Treibers eben NICHT
    // alle gleich schnell zaehlen (siehe Klassendoku oben): 2,06 gegen 1,26
    // bei der Befehlseingabe. Zwei Unterschiede kommen infrage -- die Schleife
    // ist **einzeilig** (`233 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO233`, das `GOTO`
    // springt auf die eigene Zeile) und sie liegt 160 Zeilen tiefer im
    // Programm. Welcher der beiden die 60 Prozent ausmacht, ist NICHT
    // untersucht; hier steht der gemessene Wert, keine Herleitung.
    //
    // Messweg (billiger als gedacht, fuer die restlichen Schleifen
    // wiederverwendbar): Z. 232/233 ist die gemeinsame Waffenwechselroutine und
    // mit `W` direkt von der Weltkarte erreichbar, ein Kampf ist nicht noetig.
    // `Z` ueber `VARTAB` ($2D/$2E, Namensbytes 5A 00) suchen, dann Jiffyuhr
    // ($A0-$A2) und `Z` im SELBEN Halt lesen. Fenster kurz halten: `Z` laeuft
    // bei 600 auf 0 zurueck, und auch eine Stichprobe mit GESTIEGENEM `Z` kann
    // einen vollen Umlauf enthalten -- so kam fuer die Weltkarte einmal 6,70
    // statt 1,28 heraus. Bildschirmzustand an beiden Enden mitlesen.
    static constexpr Int LETTER_PROMPT_DURATION_JIFFIES = 1233;
    static constexpr double LETTER_PROMPT_DURATION_SECONDS = double(LETTER_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    // twnm/twnp Z. 110/112 -- Dungeonerkundung. **In der Schatzhoehle gemessen**
    // (2026-08-13): 0,985 Jiffies je Schritt aus vier Stichproben (0,9890 /
    // 0,9681 / 0,9835 / 1,0000), Streuung 3 %.
    //
    // Das ist die **schnellste** der fuenf Schleifen und war mit dem geerbten
    // Weltkartenwert um 23 % zu lang angesetzt (769 statt 591). Der Grund
    // steht in der Klassendoku: das Sprungziel `110` ist die achte Zeile des
    // Treibers, das rueckwaertsgerichtete `GOTO` hat also fast nichts zu
    // durchsuchen.
    static constexpr Int DUNGEON_DURATION_JIFFIES = 591;
    static constexpr double DUNGEON_DURATION_SECONDS = double(DUNGEON_DURATION_JIFFIES) / JIFFY_HZ;
    // twnq Z. 501/502 -- Befehlseingabe des Waechterkampfs
    // (`501 Z=Z+1:IFZ>499GOTO519` / `502 GETU$:IFU$=""GOTO501`, Ausgang
    // `519 PRINT"WARTEN...":GOTO1000`). **Im laufenden Kampf gemessen**
    // (2026-08-19): zwei Laeufe ergaben 641,1 und 640,5 Jiffies (Raten 0,7799
    // und 0,7806 Z/Jiffy), Abweichung 0,09 %.
    //
    // Dieselbe Schwelle wie die Erkundungsschleife desselben Treibers (499),
    // aber 21 % laenger -- die Zaehlzeile liegt rund 390 Zeilen tiefer im
    // Programm.
    static constexpr Int SKULL_KEEP_COMBAT_DURATION_JIFFIES = 641;
    static constexpr double SKULL_KEEP_COMBAT_DURATION_SECONDS = double(SKULL_KEEP_COMBAT_DURATION_JIFFIES) / JIFFY_HZ;
    // twnq Z. 601/602 -- Richtungsabfrage des Angriffs
    // (`601 PRINT"-RICHTUNG? ";:Z=.` / `602 Z=Z+1:GETU$:IFU$=""ANDZ<599GOTO602`,
    // Ausgang `607 PRINT"KEINE":GOTO1000`). Einzeilig, springt auf sich selbst
    // -- und zaehlt trotzdem, anders als die Richtungsabfragen der Stadttreiber
    // (Nr. 59), weil das `Z=Z+1` in DERSELBEN Zeile steht.
    //
    // **Im laufenden Kampf gemessen** (2026-08-19): vier Fenster mit 0,6493 bis
    // 0,6507 Z/Jiffy, zwei Durchgaenge auf 0,07 % uebereinstimmend.
    static constexpr Int SKULL_KEEP_ATTACK_PROMPT_DURATION_JIFFIES = 921;
    static constexpr double SKULL_KEEP_ATTACK_PROMPT_DURATION_SECONDS = double(SKULL_KEEP_ATTACK_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    // twnp Z. 5621 -- Gruft des Grafen Kroloc
    // (`5621 Z=Z+1:IFZ>100THENPRINT"WARTEN...":GOTO5631`, Rueckspruch aus
    // Z. 5629). **Die kuerzeste Schwelle des Spiels** (100 statt 499/600) und
    // zugleich die langsamste Zaehlrate: 0,2875 Z/Jiffy.
    //
    // **Im laufenden Gruftkampf gemessen** (2026-08-19): zwei Laeufe mit 351,3
    // und 351,2 Jiffies, Abweichung 0,03 %. Das ergibt 5,85 s -- die kuerzeste
    // Leerlaufzeit im ganzen Spiel, keine 5 Sekunden ueber der Druidenhuette.
    //
    // Die Langsamkeit hat zwei Gruende, die sich nicht trennen lassen: das
    // Sprungziel liegt ganz hinten in einem 554-Zeilen-Treiber, und die
    // Schleife durchlaeuft je Umlauf acht Vergleichszeilen (5622-5629), bevor
    // sie zurueckspringt.
    static constexpr Int KROLOC_CRYPT_DURATION_JIFFIES = 351;
    static constexpr double KROLOC_CRYPT_DURATION_SECONDS = double(KROLOC_CRYPT_DURATION_JIFFIES) / JIFFY_HZ;
    // twnn Z. 110/112 -- Erkundungsschleife des Drachenlagers
    // (`110 Z=Z+1:IFZ>600GOTO200` / `112 GETU$:IFU$=""GOTO110`, Ausgang
    // `200 PRINT"WARTEN...":GOTO2000`). **Im laufenden Original gemessen**
    // (2026-08-19): zwei Laeufe ueber monotone Zaehlsegmente ergaben 580,9 und
    // 581,1 Jiffies (Raten 1,0346 und 1,0343 Z/Jiffy), Abweichung 0,03 %.
    //
    // Das Sprungziel 110 ist die dritte Zeile des Treibers -- entsprechend
    // schnell zaehlt die Schleife. Der Ausgang ist NICHT `GOTO100`, sondern
    // `GOTO2000`: das Drachenlager laesst nach jedem Zug den Lindwurm ziehen.
    static constexpr Int DRAGON_LAIR_DURATION_JIFFIES = 581;
    static constexpr double DRAGON_LAIR_DURATION_SECONDS = double(DRAGON_LAIR_DURATION_JIFFIES) / JIFFY_HZ;
    // twnm/twnp Z. 3010/3110/4010 -- die drei Buchstabenabfragen der
    // 3D-Dungeons (Waffe `W`, Ruestung `R`, Zauber `Z`). Alle drei einzeilig
    // und auf sich selbst springend, alle drei mit Schwelle `Z<600`, also 600
    // Durchlaeufen -- und trotzdem drei verschiedene Dauern:
    //
    //   Zeile   Taste  Rate Z/Jiffy   Dauer     Fenster
    //   3010    W      0,5797         1035      5
    //   3110    R      0,5626         1067      3
    //   4010    Z      0,5298         1132      4
    //
    // **In der Schatzhoehle gemessen** (2026-08-19, je Oeffnung ein Fenster,
    // Streuung innerhalb einer Zeile unter 0,3 %). Die Staffelung folgt der
    // Zeilenposition, wie schon in `twna`: je weiter hinten das Sprungziel,
    // desto laenger sucht BASIC es ab Programmanfang.
    //
    // Sie sind rund doppelt so langsam wie die Erkundungsschleife desselben
    // Treibers (0,58 gegen 1,05 Z/Jiffy) -- wer hier den Erkundungswert erbt,
    // liegt um 80 % daneben.
    static constexpr Int DUNGEON_WEAPON_PROMPT_DURATION_JIFFIES = 1035;
    static constexpr double DUNGEON_WEAPON_PROMPT_DURATION_SECONDS = double(DUNGEON_WEAPON_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    static constexpr Int DUNGEON_ARMOR_PROMPT_DURATION_JIFFIES = 1067;
    static constexpr double DUNGEON_ARMOR_PROMPT_DURATION_SECONDS = double(DUNGEON_ARMOR_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    static constexpr Int DUNGEON_SPELL_PROMPT_DURATION_JIFFIES = 1132;
    static constexpr double DUNGEON_SPELL_PROMPT_DURATION_SECONDS = double(DUNGEON_SPELL_PROMPT_DURATION_JIFFIES) / JIFFY_HZ;
    // twnq Z. 110/120 -- Erkundungsschleife der Schaedelfeste
    // (`110 Z=Z+1:IFZ>499GOTO200` / `120 GETU$:IFU$=""GOTO110`, Ausgang
    // `200 PRINT"WARTEN...":GOTO100`). **Im laufenden Original gemessen**
    // (2026-08-18, Verfahren in docs/idle_loop_measurement_method.md
    // Abschnitt 4): zwei unabhaengige Laeufe ueber die Zaehlrate von `Z`
    // ergaben 529,3 und 528,4 Jiffies (Medianraten 0,9465 und 0,9482 Z/Jiffy),
    // Abweichung 0,17 %.
    //
    // Die Schwelle ist mit 499 die NIEDRIGSTE aller gemessenen Schleifen, die
    // Rate mit ~0,947 Z/Jiffy zugleich die zweitschnellste -- 529 Jiffies sind
    // damit 8,82 s, gut zwei Sekunden weniger als die Dungeonerkundung.
    static constexpr Int SKULL_KEEP_DURATION_JIFFIES = 529;
    static constexpr double SKULL_KEEP_DURATION_SECONDS = double(SKULL_KEEP_DURATION_JIFFIES) / JIFFY_HZ;
    // twnm/twnp Z. 1110/1120 -- Dungeonkampf. **Im laufenden Kampf gemessen**
    // (2026-08-13): 1,303 Jiffies je Schritt aus drei Stichproben (1,2979 /
    // 1,3118 / 1,2979), Streuung 1 %. Der geerbte Weltkartenwert lag hier nur
    // 2 % daneben -- dass er bei der Erkundungsschleife desselben Treibers um
    // 23 % danebenlag, zeigt, dass "gleicher Treiber" als Begruendung nichts
    // taugt.
    static constexpr Int DUNGEON_COMBAT_DURATION_JIFFIES = 782;
    static constexpr double DUNGEON_COMBAT_DURATION_SECONDS = double(DUNGEON_COMBAT_DURATION_JIFFIES) / JIFFY_HZ;

    double duration_seconds = 0.0;
    double elapsed_seconds = 0.0;
    Int state = 0;
    Dictionary pause_reasons;
    String last_reset_reason;

    RoundTimerService();
    void _init(double p_duration_seconds = DEFAULT_DURATION_SECONDS);
    void start();
    void reset(String reason = ""_s);
    void pause(String reason);
    void resume(String reason);
    bool is_paused();
    Ref<RoundTimerResult> advance(double delta);
    void acknowledge_auto_wait();
    double get_remaining_seconds();
    bool is_auto_wait_pending();
};

}  // namespace ddd
