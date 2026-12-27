// Uebersetzt aus scripts/dungeon3d/kroloc_crypt_combat_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class QuestItemState;

// Skriptierter Bosskampf gegen Graf Kroloc in der Gruft (Original Zeile
// 5600-5645/5300-5385, siehe
// docs/kroloc_castle_original_inventory.md Abschnitt 7.2). Reine Logik,
// kein Node, kein Szenenwechsel, kein eigenes RNG-Seed-Handling -- analog
// zu dragon_lair_combat_service.gd. KEIN paralleles Kampfsystem: nutzt
// fuer Angriffs-/Paradewerte bewusst dieselben CharacterData-Felder und
// denselben CombatEquipmentCalculator wie der reguläre Kampf.
//
// Original-Befund (siehe Inventaranalyse Abschnitt 7.2): normale Angriffe
// (Taste "A") schlagen NIE durch (immer Fehlschlag oder Parade des
// Grafen), Zaubersprueche werden IMMER absorbiert. Der einzige Sieg-Pfad
// ist BENUTZE EICH/DOLC mit besessenem Eichendolch (Questgegenstand
// `eichendolch`, Flag `original_49349_eichendolch_obtained`, bereits
// implementiert). Der Graf greift nach JEDER Spieleraktion (ausser einem
// erfolgreichen Toetungsversuch) automatisch an -- kein Fluchtabzug,
// beliebig oft wiederholbar (Negativbefund, siehe Inventaranalyse
// Abschnitt 9/12).
class KrolocCryptCombatService : public RefCounted {
    DDD_CLASS(KrolocCryptCombatService, RefCounted)
public:
    inline static const String DUNGEON_ID = "kroloc_castle"_s;
    inline static const String EICHENDOLCH_ITEM = "eichendolch"_s;
    inline static const String DEFEATED_FLAG = "original_49359_graf_kroloc_defeated"_s;
    inline static const String DISPLAY_NAME = "GRAF KROLOC"_s;
    // Nr. 103: alle Meldungstexte dieser Datei stehen an den ORIGINAL-PRINT-
    // Grenzen vorgebrochen (je ein `\n` pro `SYS5681`) -- das
    // Meldungsfenster bricht zeichenbasiert um, nicht wortbasiert (siehe
    // IngameScreen._wrap_to_width()), und traf die Originalgrenze bisher nur
    // zufällig.
    //
    // Z. 5610/5611. Anders als `twnm` (Schatzlager) schreibt `twnp` "DU
    // BETRITTST" mit zweitem T -- der Tippfehler steht nur in `twnm`.
    inline static const String MSG_ENTER_1 = "DU BETRITTST\nEINEN GRÖSSEREN\nRAUM - DIE\nGRUFT DES GRAFEN\nKROLOC!"_s;
    // Z. 5616.
    inline static const String MSG_ENTER_2 = "DER GRAF GREIFT\nDICH SOFORT AN!"_s;
    // Eine leere Zeile im Textfenster: zwei `SYS5681` ohne `PRINT` dazwischen
    // (Nr. 324). Dieselbe Form wie in DungeonCombatState.
    inline static const String BLANK_LINE = ""_s;
    // Index in enter_messages(), VOR dem die Tastenpause von Z. 5614 steht.
    static constexpr Int ENTER_KEY_PAUSE_INDEX = 1;
    // Z. 5640 `PRINT"ATTACKIERE{13}":SYS5681:PRINT"GRAF KROLOC{13}"` -- zwei
    // Zeilen und **keine** Auslassungspunkte. Die drei Punkte hier waren
    // hinzuerfunden; im ganzen Block steht hinter keinem Aktionswort ein
    // "...".
    inline static const String MSG_ATTACK_INTRO = "ATTACKIERE\nGRAF KROLOC"_s;
    inline static const String MSG_ATTACK_MISS = "DU VERFEHLST."_s;
    // Z. 5642.
    inline static const String MSG_ATTACK_PARRIED = "DER VAMPIRGRAF\nPARIERT."_s;
    // Z. 5644 `PRINT"ZAUBERSPRUCH{13}";` -- ebenfalls ohne Auslassungspunkte
    // (siehe MSG_ATTACK_INTRO). Die drei Punkte in MSG_SPELL_ABSORBED sind
    // dagegen echt: Z. 5645 druckt "MAGIE...".
    inline static const String MSG_SPELL_INTRO = "ZAUBERSPRUCH"_s;
    inline static const String MSG_SPELL_ABSORBED = "DER VAMPIRGRAF\nABSORBIERT ALLE\nMAGIE..."_s;
    // Z. 5631.
    inline static const String MSG_COUNT_ATTACKS = "DER GRAF GREIFT\nDICH AN!"_s;
    inline static const String MSG_COUNT_MISSES = "ER VERFEHLT."_s;
    inline static const String MSG_COUNT_PARRIED = "DU PARIERST."_s;
    inline static const String MSG_COUNT_HITS = "ER TRIFFT DICH!"_s;
    // Z. 5630 `PRINT"WIE BITTE...?{13}` -- **drei** Punkte, nicht zwei. Die
    // Erkundungsschleife (Z. 199) und die regulaere Kampfschleife (Z. 1190)
    // schreiben "WIE BITTE..?" mit zwei Punkten; die Gruftschleife ist im ganzen
    // Treiber die einzige Stelle mit drei. Die Zeile faellt ohne Sprung nach
    // Z. 5631 durch, der Graf greift also auch nach einer unbekannten Taste an.
    inline static const String MSG_UNKNOWN_COMMAND = "WIE BITTE...?"_s;
    // Z. 5621 `Z=Z+1:IFZ>100THENPRINT"WARTEN...{13}":GOTO5631`. Erreichbar auf
    // zwei Wegen: ueber den Leerlaufzaehler und ueber die Leertaste, die ihn in
    // Z. 5622 (`IFU$=" "THENZ=666:U$=""`) mit Absicht ueber die Schwelle setzt.
    inline static const String MSG_WAIT = "WARTEN..."_s;
    inline static const String MSG_USE_NOT_RECOGNIZED = "NICHT JETZT"_s;
    inline static const String MSG_USE_DONT_HAVE = "HAST DU NICHT!"_s;
    // Z. 5380-5382 bzw. 5384.
    inline static const String MSG_KILL_1 = "DU STÖSST DEM\nGRAFEN KROLOC\nDEN EICHENDOLCH\nGENAU IN SEIN\nUNTOTES HERZ!"_s;
    inline static const String MSG_KILL_2 = "GRAF KROLOC\nIST TOT!"_s;
    // Nr. 325, am Original gemessen (2026-12-23): Z. 5380 beginnt mit
    // `SYS5681:SYS5681` (Leerzeile hinter `-WAS? DOLC`), Z. 5382 setzt die
    // Wartemarke auf Spalte 15 (nach der Taste eine Leerzeile). Hinter
    // `IST TOT!` steht bis zum Cursor der Erkundung EINE Leerzeile (Nr. 389,
    // ueber den echten Weg `B`/`DOLC` gemessen; die frueheren drei stammten aus
    // einem Direktsprung nach Z. 5380).
    static constexpr Int KILL_KEY_PAUSE_INDEX = 2;
    static constexpr Int KILL_TRAILING_BLANK_LINES = 1;
    // twnp Z. 5700, an den Original-PRINT-Grenzen vorgebrochen: der Satz steht
    // dort auf ZWEI Zeilen (`PRINT"DU VERLÄSST"` / `SYS5681:PRINT"DIE GRUFT."`).
    // Ohne Farbbyte, also weiss. Dieselbe Bauform wie twnm Z. 5700
    // (DungeonTurnProcessor.MSG_LEAVE_ROOM_LINES), nur mit anderem Ort.
    static const TypedArray<String>& MSG_LEAVE_LINES();
    // Original Zeile 5632: `FNR(20)<6` -- 5/20-Fehlschlagchance des Grafen.
    static constexpr Int COUNT_MISS_THRESHOLD = 6;
    // Original Zeile 5635: fester Basisschaden 30, reduziert um Ruestungs-/
    // Schildwert (siehe CombatEquipmentCalculator: `armor_value`==ausgeruesteter
    // Index, `shield_value`==1/2 fuer klein/gross, exakt wie Original `RS`/`SH`).
    static constexpr Int COUNT_BASE_DAMAGE = 30;
    // Die Klaenge des Grafenkampfs (data/audio/sound_effect_events.json).
    //
    // Nur EINER faerbt dabei den Bildschirm, und die Farbe steht beim AUFRUFER:
    // Z. 5634 `POKE53281,2:GOSUB30054:POKE53281,0`. Alle anderen rufen ihre
    // Unterroutine nackt.
    inline static const String SOUND_ATTACKS_ON_ENTRY = "kroloc_count_attacks_on_entry"_s;
    inline static const String SOUND_COUNT_MISSES = "kroloc_count_misses"_s;
    inline static const String SOUND_PLAYER_PARRIES = "kroloc_player_parries"_s;
    inline static const String SOUND_COUNT_HITS = "kroloc_count_hits"_s;
    inline static const String SOUND_PLAYER_MISS = "kroloc_player_miss"_s;
    inline static const String SOUND_COUNT_PARRIES = "kroloc_count_parries"_s;
    inline static const String SOUND_ABSORBS_MAGIC = "kroloc_count_absorbs_magic"_s;
    inline static const String SOUND_COUNT_DESTROYED = "kroloc_count_destroyed"_s;
    // Z. 5634: C64-Farbe 2 (rot), vom Aufrufer gesetzt und sofort
    // zurueckgenommen.
    static constexpr Int COUNT_HIT_FLASH_COLOR = 2;
    // Z. 5383: `FORI=0TO48:POKE831,FNR(15):GOSUB30054:SYS50976:NEXT` -- der
    // Zerfall des Grafen rattert **neunundvierzig** Mal, begleitet von
    // flackernder Sprite-Farbe.
    static constexpr Int DESTRUCTION_SOUND_REPEATS = 49;
    // Z. 5383 am Original gemessen (2026-12-25): die 49 Durchlaeufe dauern
    // 4,23 s. Jeder wuerfelt die Farbe neu (`FNR(15)`, also 1-15, nie schwarz).
    static constexpr double DESTRUCTION_STEP_SECONDS = 4.23 / 49.0;
    static constexpr Int DESTRUCTION_COLOR_COUNT = 15;
    // Z. 5615 `POKE830,24:POKE831,1:SYS50976` -- der Graf traegt das Bild des
    // Zyklopen in Weiss und steht nach der Wartemarke im Raum.
    static constexpr Int COUNT_GRAPHIC_ID = 24;
    static constexpr Int COUNT_COLOR_INDEX = 1;
    // Z. 5618: die Klangrampe haelt das Programm an, erst danach kommen Cursor
    // und Leerlaufzaehler; bis dahin gedrueckte Tasten verfallen
    // (`POKE198,0`). Gemessen: 1,70 s von der Taste bis zum Cursor.
    static constexpr double ENTRY_RAMP_SECONDS = 1.70;

    static Dictionary _step(String sound_event_id, Int flash_color_index = -1);
    static bool has_defeated(Ref<GameFlagState> flag_state);
    static TypedArray<String> enter_messages(Ref<GameFlagState> flag_state, TypedArray<Dictionary> sound_steps = TypedArray<Dictionary>());
    static TypedArray<String> resolve_player_attack(
        Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, TypedArray<Dictionary> sound_steps = TypedArray<Dictionary>(),
        Dictionary message_color_indices = Dictionary());
    static TypedArray<String> resolve_player_spell(
        TypedArray<Dictionary> sound_steps = TypedArray<Dictionary>(), Dictionary message_color_indices = Dictionary());
    static Dictionary resolve_count_attack(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    static Dictionary resolve_use_word(String keyword, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state);
    static TypedArray<String> leave_messages();
};

}  // namespace ddd
