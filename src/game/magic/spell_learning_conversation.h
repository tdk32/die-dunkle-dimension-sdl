// Uebersetzt aus scripts/magic/spell_learning_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class LocationDialogueStep;
class SpellLearningQuote;
class SpellLearningResult;
class SpellOfferData;
class SpellTeacherData;

// Der Zauberlernzweig eines Ordensgespraechs (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 8/9,
// ddd.twnk.prg/ddd.twnl.prg Z. 2000-2720).
//
// **Kein eigenstaendiges Gespraech.** Im Original ist das Themenwort eines
// Lehrers (Z. 405-412, z.B. `IFH=2ANDN$="LICH"GOTO2000`) ein Zweig
// DESSELBEN Schluesselwortverteilers, in dem auch `NAME`/`BERU`/`GESU`/
// `WIED` und die Loreworte des Ordens stehen. Deshalb fuehrt
// NpcKeywordConversation das Gespraech und ruft hier `begin_learning()`,
// sobald das Themenwort faellt; nach jedem Ausgang (GOTO400) steht
// `state.mode == Mode.FINISHED` und der Verteiler uebernimmt wieder.
//
// Rueckgabewert jeder Eingabemethode ist eine Folge von
// `LocationDialogueStep` -- die 1:1-Abbildung der Original-Ausgabefolge.
// Die Texte stehen als **Original-PRINT-Zeilen** in
// data/magic_orders/spell_learning_texts.json (SpellLearningTextCatalog),
// nicht als Fliesstext: das Meldungsfenster bricht zeichenbasiert um.
//
// Originalablauf:
//
//     Themenwort -> Z. 2000ff Beschreibung
//                -> GOSUB960 + "MOECHTEST DU IHN / ERLERNEN?" (J/N)
//          N     -> Z. 2005  "JEDER GUTE ZAUBERER MUSS IHN BEHERRSCHEN."
//          J     -> Z. 2010  Klugheitspruefung (KG < KG(H-2)) -> Absage
//                -> Z. 2020  "GIB MIR <Z> GOLDSTUECKE, DANN ..." (J/N)
//          N     -> Z. 2022 -> Z. 2005 (derselbe Absagetext)
//          J     -> Z. 2023  zu wenig Gold -> "DU HAST NICHT GENUG GOLD!"
//                -> Z. 2030  GOSUB9004 (Goldabzug), "DANKE, ALSO DER
//                            SPRUCH GEHT SO:" + GOSUB960
//                -> Rezept   + GOSUB960 + Astralkostenhinweis
//
// WICHTIG: Der Zauber wird ausschliesslich ueber SpellLearningService
// vergeben (keine Parallellogik); diese Klasse rechnet nichts aus.
//
// Ein schon bekannter Zauber wird genauso gelehrt und bezahlt (Nr. 442).
class SpellLearningConversation : public RefCounted {
    DDD_CLASS(SpellLearningConversation, RefCounted)
public:
    // `AWAITING_INTEREST` -- GOSUB970 auf "MOECHTEST DU IHN ERLERNEN?"
    // `AWAITING_PRICE`    -- GOSUB970 auf "GIB MIR <Z> GOLDSTUECKE ... JA?"
    // `FINISHED`          -- GOTO400: der Lernzweig ist zu Ende, das Gespraech
    //                        laeuft im Verteiler weiter.
    struct State {
        static constexpr Int AWAITING_INTEREST = 0;
        static constexpr Int AWAITING_PRICE = 1;
        static constexpr Int FINISHED = 2;
    };

    bool is_active = false;
    Int state = State::FINISHED;
    // Z. 800-819: die gelbe Sprecherkopfzeile. Setzt der Aufrufer sie nicht,
    // bleibt der Block ohne Kopf (der Verteiler hat ihn dann schon gedruckt).
    TypedArray<String> speaker_header_lines;
    Ref<SpellTeacherData> _teacher;
    Ref<CharacterData> _character;
    Ref<SpellOfferData> _pending_offer;
    // Fuer die Anzeige des Ergebnisses (F3-Debugtext, Tests).
    Ref<SpellLearningQuote> last_quote;
    Ref<SpellLearningResult> last_result;

    void _init(Ref<SpellTeacherData> teacher, Ref<CharacterData> character);
    String selection_keyword();
    TypedArray<Ref<LocationDialogueStep>> begin_learning();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _handle_interest_answer(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _handle_price_answer(bool answer);
    TypedArray<Ref<LocationDialogueStep>> _answer_steps(bool answer);
    Ref<SpellOfferData> _offer();
    void _finish();
    TypedArray<Ref<LocationDialogueStep>> _block_and_finish(TypedArray<Ref<LocationDialogueStep>> steps, String block);
    TypedArray<Ref<LocationDialogueStep>> _order_block_steps(String block);
    TypedArray<Ref<LocationDialogueStep>> _ask_steps(String block);
    TypedArray<Ref<LocationDialogueStep>> _speech_steps(Array lines, TypedArray<Int> page_breaks, bool closes_quote = true);
    TypedArray<Ref<LocationDialogueStep>> _lines_steps(Array lines, TypedArray<Int> page_breaks, bool closes_quote = false);
    TypedArray<Ref<LocationDialogueStep>> _quoted_lines(Array lines, TypedArray<Int> page_breaks, bool opens_quote, bool closes_quote);
    TypedArray<Ref<LocationDialogueStep>> _closing_steps();
};

}  // namespace ddd
