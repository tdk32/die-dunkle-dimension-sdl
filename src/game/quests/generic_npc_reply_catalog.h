// Uebersetzt aus scripts/quests/generic_npc_reply_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameFlagState;

// Laedt data/quests/generic_npc_replies.json -- die rollenabhaengigen
// Antworten auf die vier generischen Schluesselwoerter und die
// Abschiedsfloskel. Reine Ladeklasse ohne Zustand (Projektmuster, siehe
// HerbalistCatalog/MerchantCatalog).
//
// Original: `ddd.twnc.prg`-`ddd.twnj.prg` Z. 820-896. Die Sprungzeilen
// Z. 403/413/414/420/421 stehen wortgleich in allen acht Treibern, die
// Antwortbloecke dahinter sind je Rollennummer `H` verschieden:
//
//     Z. 413  NAME -> Z. 820-838   "ICH BIN <NAME>"
//     Z. 421  GESU -> Z. 840-858   "WIE GEHT'S?"
//     Z. 414  BERU -> Z. 860-878   "DEIN BERUF?"
//     Z. 403  GOLD -> Z. 1016      fuer JEDE Rolle derselbe Satz
//     Z. 420  WIED -> Z. 880-896   Abschiedsfloskel, dann Z. 897-898
//
// Die Datei entsteht maschinell aus den detokenisierten Treibern
// (`tools/city_dialogue/apply_generic_keywords.py`); die Werte wurden gegen
// die von Hand geschriebenen Tabellen der Dienstleisterklassen
// (HerbalistConversation, HealingConversation, InnkeeperConversation,
// TrainingConversation, MerchantConversation, KingConversation,
// CityGateConversation, OldSailorConversation) geprueft und stimmen dort
// ueberall ueberein.
class GenericNpcReplyCatalog : public RefCounted {
    DDD_CLASS(GenericNpcReplyCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/quests/generic_npc_replies.json"_s;
    // Z. 413/414/421/420: das getippte Vierbuchstabenwort wird sichtbar
    // vervollstaendigt, bevor die Antwort kommt.
    static const Dictionary& ECHOES();
    // Z. 1016 `PRINT" {13}"`: GOLD hat keine Wortergaenzung, nur das Leerzeichen,
    // das den Eingabecursor ueberdruckt.
    inline static const String GOLD_ECHO = " "_s;
    // Z. 1016 -- ohne jede Rollenunterscheidung, in allen acht Treibern gleich.
    static const TypedArray<String>& LOCATIONS_WITHOUT_GOLD();
    static const TypedArray<String>& GOLD_LINES();
    // Z. 403/413/414/421. `WIED` steht bewusst NICHT hier: es ist kein
    // Antwortwort, sondern das Gespraechsende.
    static const TypedArray<String>& KEYWORDS();
    // Feldname je Schluesselwort in der Datendatei.
    static const Dictionary& FIELD_OF_KEYWORD();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_entry(String location_id, String npc_id, String data_file_path = DATA_FILE_PATH);
    static bool has_entry(String location_id, String npc_id, String data_file_path = DATA_FILE_PATH);
    static TypedArray<String> lines_for(Dictionary entry, String field, Ref<GameFlagState> flag_state = nullptr);
    static TypedArray<String> keyword_lines(Dictionary entry, String keyword, Ref<GameFlagState> flag_state = nullptr);
    static TypedArray<String> farewell_lines(Dictionary entry, Ref<GameFlagState> flag_state = nullptr);
    static bool introduces_itself(Dictionary entry);
    static TypedArray<String> _string_array(Variant value);
};

}  // namespace ddd
