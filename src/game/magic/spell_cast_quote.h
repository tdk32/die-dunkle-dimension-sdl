// Uebersetzt aus scripts/magic/spell_cast_quote.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellData;
class SpellTargetResult;

// Zustandslose Vorpruefung eines Zaubers. Keine Astralbuchung, kein RNG,
// keine Wirkung.
class SpellCastQuote : public RefCounted {
    DDD_CLASS(SpellCastQuote, RefCounted)
public:
    bool applicable = false;
    bool spell_known = false;
    bool context_valid = false;
    bool target_required = false;
    bool target_valid = false;
    bool range_valid = false;
    bool line_of_sight_valid = false;
    Int astral_cost = 0;
    bool astral_sufficient = false;
    TypedArray<Int> ingredients_required;
    bool ingredients_sufficient = true;
    Int variable_amount = -1;
    Int expected_healing = 0;
    String blocked_reason;
    String expected_effect;
    Ref<SpellData> spell;
    Ref<SpellTargetResult> target_result;
    TypedArray<String> messages;
    // Der Zaubername, den das Original vor jeder Pruefung druckt (Z. 295/4040
    // `PRINTZ$(J-1)`). Leer, solange gar kein gueltiger Zauber gewaehlt wurde --
    // dann steht im Original auch nichts da.
    //
    // Bewusst NICHT schon in `messages` eingemischt: `block()` setzt `messages`
    // an mehreren Stellen komplett neu, und der Name muss jede davon ueberleben.
    // Zusammengesetzt wird in `_with_spell_name()`.
    String spell_name_message;
    // Die Sperrmeldung OHNE den Zaubernamen. `messages` traegt beides zusammen;
    // wer den Namen selbst voranstellt (SpellCastingService.begin_cast() setzt
    // noch die Konzentrationszeilen dazwischen), braucht diese Fassung.
    TypedArray<String> block_messages;
    // **Abweichung Nr. 304.** Steht vor dieser Sperrmeldung im Original eine
    // Leerzeile?
    //
    // Der Unterschied ist ein einzelnes fuehrendes `SYS5681`. Sowohl Z. 295
    // (nach dem Zaubernamen) als auch Z. 299 (nach `DICH...`) enden bereits auf
    // `SYS5681`, der Cursor steht also ohnehin auf einer frischen Zeile -- ein
    // ZWEITES laesst diese Zeile leer stehen:
    //
    //   302  SYS5681:PRINT"{96}WOZU JETZT?{13}"   -> Leerzeile davor
    //   296  PRINT"{96}KANNST DU NICHT!{13}"      -> keine
    //
    // Am laufenden Original gemessen (2026-09-15) an allen sechs Ausgaengen,
    // auf der Weltkarte (`twna`) und im Dungeon (`twnm`) getrennt -- zwoelf
    // Messungen, beide Seiten gleich. Am Sonderort des Magierordens gibt es die
    // Leerzeile NICHT (`twnk` Z. 3018/3020 ohne fuehrendes `SYS5681`); deshalb
    // ist das hier ein Schalter und keine Regel.
    bool blank_line_before_block = false;

    Ref<SpellCastQuote> block(String reason, TypedArray<String> p_messages = TypedArray<String>(), bool p_blank_line_before = false);
    TypedArray<String> _with_spell_name(TypedArray<String> p_messages);
};

}  // namespace ddd
