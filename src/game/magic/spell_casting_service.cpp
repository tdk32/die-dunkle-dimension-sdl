#include "game/magic/spell_casting_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/magic/astral_result.h"
#include "game/magic/astral_service.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/combat_spell_targeting_service.h"
#include "game/magic/ingredient_catalog.h"
#include "game/magic/ingredient_service.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_effect_registry.h"
#include "game/magic/spell_target_result.h"
#include "game/magic/spell_target_type.h"
#include "game/magic/wunderheilung_effect_service.h"

namespace ddd {

const TypedArray<Int>& SpellCastingService::DUNGEON_BLOCKED_SPELL_IDS() {
    static const TypedArray<Int> value = array_of<Int>({5, 8, 12, 13, 16});
    return value;
}

const TypedArray<String>& SpellCastingService::WORLD_CAST_SOUND_EVENTS() {
    static const TypedArray<String> value = array_of<String>({
        ""_s,  // J=1  -> Z. 302 "WOZU JETZT?"

        "world_spell_gift_neutral"_s,  // J=2  -> Z. 307, Klang in Z. 309

        "world_spell_schutzschild"_s,  // J=3  -> Z. 321, Klang in Z. 325

        "world_spell_wunderheilung"_s,  // J=4  -> Z. 312, Klang in Z. 319

        ""_s,  // J=5  -> Z. 302 "WOZU JETZT?"

        "world_spell_lichtschild"_s,  // J=6  -> Z. 337, Klang in Z. 341

        "world_spell_gewandtheit"_s,  // J=7  -> Z. 342, Klang in Z. 345

        "world_spell_totenbann"_s,  // J=8  -> Z. 326, Klang in Z. 329

        "world_spell_donnerkeil"_s,  // J=9  -> Z. 346, Klang in Z. 349

        "world_spell_gift_und_galle"_s,  // J=10 -> Z. 353, Klang in Z. 356

        "world_spell_feuerball"_s,  // J=11 -> Z. 357, Klang in Z. 360

        "world_spell_flammenspur"_s,  // J=12 -> Z. 366, Klang in Z. 369

        "world_spell_furchtfluch"_s,  // J=13 -> Z. 361, Klang in Z. 364

        "world_spell_zeit_gefrier"_s,  // J=14 -> Z. 370, Klang in Z. 373

        "world_spell_todesblitz"_s,  // J=15 -> Z. 374, Klang in Z. 377

        "world_spell_mag_bombe"_s  // J=16 -> Z. 378, Klang in Z. 381
    });
    return value;
}

const TypedArray<String>& SpellCastingService::DUNGEON_CAST_SOUND_EVENTS() {
    static const TypedArray<String> value = array_of<String>({
        "dungeon_spell_mag_licht"_s,  // J=1  -> Z. 4120, Klang in Z. 4126

        "dungeon_spell_gift_neutral"_s,  // J=2  -> Z. 4150, Klang in Z. 4160

        "dungeon_spell_schutzschild"_s,  // J=3  -> Z. 4250, Klang in Z. 4254

        "dungeon_spell_wunderheilung"_s,  // J=4  -> Z. 4200, Klang in Z. 4214

        ""_s,  // J=5  -> Z. 4060 "WOZU JETZT?"

        "dungeon_spell_lichtschild"_s,  // J=6  -> Z. 4350, Klang in Z. 4354

        "dungeon_spell_gewandtheit"_s,  // J=7  -> Z. 4400, Klang in Z. 4404

        ""_s,  // J=8  -> Z. 4060 (Z. 4041 sperrt)

        "dungeon_spell_donnerkeil"_s,  // J=9  -> Z. 4500, Klang in Z. 4504

        "dungeon_spell_gift_und_galle"_s,  // J=10 -> Z. 4550, Klang in Z. 4554

        "dungeon_spell_feuerball"_s,  // J=11 -> Z. 4600, Klang in Z. 4604

        ""_s,  // J=12 -> Z. 4060 (Z. 4041 sperrt)

        ""_s,  // J=13 -> Z. 4060 (Z. 4041 sperrt)

        "dungeon_spell_zeit_gefrier"_s,  // J=14 -> Z. 4750, Klang in Z. 4754

        "dungeon_spell_todesblitz"_s,  // J=15 -> Z. 4800, Klang in Z. 4804

        ""_s  // J=16 -> Z. 4060 (Z. 4041 sperrt)
    });
    return value;
}

const TypedArray<String>& SpellCastingService::CONCENTRATION_MESSAGES() {
    static const TypedArray<String> value = array_of<String>({"DU KONZENTRIERST"_s, "DICH..."_s});
    return value;
}

const Dictionary& SpellCastingService::MAGIC_ORDER_BLOCK_MESSAGES() {
    static const Dictionary value = dict(
        {{"spell_not_known"_s, array_of<String>({"DU KANNST DEN"_s, "SPRUCH NICHT!"_s})},
         {"insufficient_ingredients"_s, array_of<String>({"ZU WENIG ZUTATEN"_s})},
         {"insufficient_astral"_s, array_of<String>({"ZU WENIG"_s, "ASTRALENERGIE!"_s})}});
    return value;
}

// **Abweichung Nr. 304 -- die Leerzeile vor der Haelfte der Ausgaenge.**
//
// Im allgemeinen Zaubermenue steht vor `WOZU JETZT?`, `NICHT GENUG`,
// `GELINGT NICHT!` und `ES GELINGT!` eine Leerzeile, vor
// `KANNST DU NICHT!` und `ZU WENIG` nicht. Der Unterschied ist ein
// fuehrendes `SYS5681` (Z. 302/303/304/306 gegen Z. 296/298, im Dungeon
// Z. 4060/4085/4090/4110 gegen Z. 4042/4045).
//
// Am Sonderort des Magierordens gibt es sie NICHT: `twnk` Z. 3018 und
// Z. 3020 drucken `GELINGT NICHT!` und `ES GELINGT!` ohne fuehrendes
// `SYS5681`, die drei Abweisungen Z. 3006/3008/3010 ebenso. Der Sonderort
// ist dort ueberhaupt anders gebaut -- er zieht Astral und Zutaten ab,
// BEVOR er die Konzentrationsmeldung druckt (Z. 3012/3014 vor Z. 3016).
//
// Am laufenden Original gemessen (2026-09-15): zwoelf Messungen, sechs auf
// der Weltkarte (`twna`) und sechs im Dungeon (`twnm`), beide Seiten
// gleich.
bool SpellCastingService::_blank_line_before_late_exit(String usage_context) {
    return usage_context != CONTEXT_MAGIC_ORDER;
}

const TypedArray<String>& SpellCastingService::EARLY_BLOCK_REASONS() {
    static const TypedArray<String> value = array_of<String>(
        {"request_missing"_s, "cancelled"_s, "unknown_spell"_s, "unknown_effect_id"_s, "invalid_context"_s, "spell_not_known"_s,
         "insufficient_ingredients"_s});
    return value;
}

// Die Klaenge eines gelungenen Zaubers im Dungeon, in der Reihenfolge des
// Originals -- leer, wo der Ort den Zauber mit "WOZU JETZT?" abweist.
TypedArray<String> SpellCastingService::dungeon_cast_sound_events(Int spell_id) {
    Int index = spell_id - 1;
    if (index < 0 || index >= DUNGEON_CAST_SOUND_EVENTS().size()) {
        return TypedArray<String>();
    }
    String event_id = DUNGEON_CAST_SOUND_EVENTS()[index];
    if (event_id.is_empty()) {
        return TypedArray<String>();
    }
    TypedArray<String> events;
    Int repeats = event_id == "dungeon_spell_mag_licht"_s ? DUNGEON_MAG_LICHT_SOUND_REPEATS : 1;
    for (Int repeat = 0, repeat_end = repeats; repeat < repeat_end; ++repeat) {
        events.append(event_id);
    }
    return events;
}

// Klang eines gelungenen Zaubers auf der Weltkarte, "" wenn dort stumm.
// Ein Index ausserhalb der Liste liefert ebenfalls "" statt zu klemmen --
// er waere ein Zeichen dafuer, dass jemand eine 17. Zauber-ID eingefuehrt
// hat, ohne die Sprungtabelle nachzuziehen.
// Der Klang des BANNBRECHERS an einem Sonderort.
//
// Es gibt genau zwei, und sie sind NICHT dieselbe Zeile -- auch wenn beide
// 3022 heissen:
//
//   twnk/twnl 3022  Magierorden: `NEXT:POKE53281,14:SYS6041:...`, danach
//                   rampt Z. 3024 mit `FORI=5TO50STEP5:FORJ=ITOI+10`
//   twnq 3022       Schaedelfeste: die Fuellschleife davor arbeitet mit
//                   `H=5934+35*Y+X` um den Spieler herum und endet auf
//                   `NEXTJ,I` statt `NEXT`
//
// Im Magierorden ist der Bannbrecher der EINZIGE ausloesbare Zauber
// ("DER EINZIGE ZAUBER, DER HIER AUSGELOEST WERDEN KANN, IST DER
// BANNBRECHER", twnk Z. 3000-3002), deshalb braucht es hier keine
// Zauber-ID -- der Ort allein entscheidet.
//
// Der Fehlschlag ist STUMM: `twnk` Z. 3018 lautet
// `IFRND(TI)*20+1>CHTHENPRINT"GELINGT NICHT!":GOTO100` und fasst den SID
// nicht an. Anders als auf der Weltkarte, wo `twna` Z. 304 auch beim
// Misslingen klingt.
String SpellCastingService::bannbrecher_sound_event(String special_location_id) {
    if (special_location_id == BannbrecherEffectService::LOCATION_SKULL_KEEP) {
        return "skull_keep_bannbrecher"_s;
    }
    if (special_location_id.is_empty()) {
        return ""_s;
    }
    return "magic_order_bannbrecher"_s;
}

String SpellCastingService::world_cast_sound_event(Int spell_id) {
    Int index = spell_id - 1;
    if (index < 0 || index >= WORLD_CAST_SOUND_EVENTS().size()) {
        return ""_s;
    }
    return WORLD_CAST_SOUND_EVENTS()[index];
}

Ref<SpellCastQuote> SpellCastingService::quote(Ref<SpellCastRequest> request, Ref<CharacterData> character) {
    Ref<SpellCastQuote> quote_result = make<SpellCastQuote>();
    if (request == nullptr) {
        return quote_result->block("request_missing"_s);
    }
    if (request->spell_id <= 0) {
        return quote_result->block("cancelled"_s, array_of<String>({"KEINER"_s}));
    }
    Ref<SpellData> spell = SpellCatalog::get_spell(request->spell_id);
    quote_result->spell = spell;
    if (spell == nullptr || spell->caster_type != "player"_s) {
        // Nr. 304: dieselbe Zeile wie `invalid_context`. Im Original gibt es
        // diesen Fall gar nicht -- jeder Buchstabe A-P ist ein Zauber --, und
        // ohne Zaubernamen bleibt die Leerzeile ohnehin aus.
        return quote_result->block(
            "unknown_spell"_s, array_of<String>({"WOZU JETZT?"_s}), _blank_line_before_late_exit(request->usage_context));
    }
    // Z. 295 `PRINTU$;:SYS5681:J=ASC(U$)-64:PRINTZ$(J-1);:SYS5681` bzw.
    // Z. 4040, wortgleich: der Zaubername steht auf einer eigenen Zeile,
    // direkt hinter dem gedrueckten Buchstaben und VOR jeder Pruefung. Auch
    // ein abgewiesener Zauber nennt also erst seinen Namen.
    //
    // Die 16 Namen sind in beiden Treibern byte-identisch (`twna` Z. 595/596
    // gegen `twnm` Z. 60200-60202) und stimmen mit
    // data/spells/combat_spells.json ueberein -- die offene Frage 9 der
    // Dungeonanalyse ist damit beantwortet.
    if (request->usage_context != CONTEXT_MAGIC_ORDER) {
        quote_result->spell_name_message = spell->display_name;
    }
    quote_result->astral_cost = _astral_cost_for_request(spell, request);
    quote_result->variable_amount = request->variable_amount;
    quote_result->expected_effect = spell->effect_type;
    quote_result->target_required = _is_target_required(spell);
    TypedArray<String> registry_errors = SpellEffectRegistry::validate_spell(spell);
    if (!registry_errors.is_empty()) {
        return quote_result->block("unknown_effect_id"_s, registry_errors);
    }
    quote_result->context_valid = _is_context_valid(spell, request->usage_context);
    String late_context_block = _late_context_block(spell, request);
    if (!quote_result->context_valid && late_context_block.is_empty()) {
        // Z. 302/4060 `SYS5681:PRINT"WOZU JETZT?"` -- Leerzeile davor (Nr. 304).
        return quote_result->block(
            "invalid_context"_s, array_of<String>({"WOZU JETZT?"_s}), _blank_line_before_late_exit(request->usage_context));
    }
    TypedArray<Int> known_ids = request->known_spell_ids;
    if (character != nullptr) {
        known_ids = character->known_spell_ids;
    }
    quote_result->spell_known = known_ids.has(spell->id);
    if (!quote_result->spell_known) {
        // Z. 296/4042 `PRINT"KANNST DU NICHT!"` -- OHNE fuehrendes `SYS5681`,
        // also keine Leerzeile (Nr. 304).
        return quote_result->block(
            "spell_not_known"_s, _block_messages(request, "spell_not_known"_s, array_of<String>({"KANNST DU NICHT!"_s})));
    }
    quote_result->ingredients_required = IngredientService::required_for_spell(spell->id);
    quote_result->ingredients_sufficient = character == nullptr || character->has_ingredients(quote_result->ingredients_required);
    Int astral_value = request->astral_before;
    if (character != nullptr) {
        astral_value = character->astral_energy;
    }
    quote_result->astral_sufficient = astral_value >= quote_result->astral_cost;
    // Die Reihenfolge der beiden Pruefungen ist ORTSABHAENGIG: das allgemeine
    // Zaubermenue prueft die Zutaten zuerst (Z. 297/4044 vor Z. 303/4085), der
    // Bannbrecher am Sonderort das Astral (Z. 3008 vor Z. 3010).
    if (request->usage_context == CONTEXT_MAGIC_ORDER) {
        if (!quote_result->astral_sufficient) {
            return quote_result->block("insufficient_astral"_s, _block_messages(request, "insufficient_astral"_s, TypedArray<String>()));
        }
        if (!quote_result->ingredients_sufficient) {
            return quote_result->block(
                "insufficient_ingredients"_s, _block_messages(request, "insufficient_ingredients"_s, TypedArray<String>()));
        }
    } else {
        // Z. 298/4045 ohne, Z. 303/4085 mit fuehrendem `SYS5681` (Nr. 304).
        if (!quote_result->ingredients_sufficient) {
            return quote_result->block("insufficient_ingredients"_s, array_of<String>({"ZU WENIG"_s, "INGREDENZIEN!"_s}));
        }
        if (!quote_result->astral_sufficient) {
            return quote_result->block(
                "insufficient_astral"_s, array_of<String>({"NICHT GENUG"_s, "ASTRALENERGIE!"_s}),
                _blank_line_before_late_exit(request->usage_context));
        }
    }
    if (!late_context_block.is_empty()) {
        return quote_result->block(late_context_block, array_of<String>({"WOZU JETZT?"_s}), true);
    }
    if (spell->id == 4 && request->variable_amount >= 0 && character != nullptr) {
        quote_result->expected_healing =
            mini(clampi(request->variable_amount, 0, 999), maxi(character->vitality_max - character->vitality, 0));
    }
    // Die Schutzschild/Lichtschild-Ausschlusspruefung steht im Dungeon
    // wortgleich da (Z. 4252 `IFPEEK(49285)GOTO4090`, Z. 4352
    // `IFPEEK(49284)GOTO4090`) und gilt deshalb fuer BEIDE Kampfkontexte.
    // Die Zielaufloesung dagegen NICHT: im Dungeonkampf gibt es genau einen
    // Gegner und keine `-RICHTUNG?`-Abfrage (Analyse Abschnitt 8).
    if (one_of(request->usage_context, {CONTEXT_COMBAT, CONTEXT_DUNGEON_COMBAT})) {
        String precondition = _combat_precondition_block(spell, character);
        if (precondition != ""_s) {
            String message = precondition == "minimum_vitality"_s ? "WOZU JETZT?"_s : "GELINGT NICHT!"_s;
            // Beide Ziele liegen hinter der Konzentrationsmeldung (Z. 4121 ->
            // 4060, Z. 4252/4352 -> 4090) und tragen dort das fuehrende
            // `SYS5681` (Nr. 304).
            return quote_result->block(precondition, array_of<String>({message}), _blank_line_before_late_exit(request->usage_context));
        }
        if (request->usage_context == CONTEXT_COMBAT && _requires_combat_target_resolution(spell)) {
            if (request->combat_context == nullptr || request->combat_context->player_actor == nullptr) {
                return quote_result->block("missing_combat_context"_s);
            }
            Ref<SpellTargetResult> target_result = CombatSpellTargetingService::resolve(
                request->combat_context, spell, request->combat_context->player_actor, request->direction);
            quote_result->target_result = target_result;
            quote_result->target_valid = target_result->valid;
            quote_result->range_valid = target_result->in_range;
            quote_result->line_of_sight_valid = target_result->line_of_sight_clear;
            if (!target_result->valid) {
                quote_result->blocked_reason = target_result->blocked_reason;
            }
        } else {
            quote_result->target_valid = true;
            quote_result->range_valid = true;
            quote_result->line_of_sight_valid = true;
        }
    } else {
        quote_result->target_valid = true;
        quote_result->range_valid = true;
        quote_result->line_of_sight_valid = true;
    }
    quote_result->applicable = true;
    return quote_result;
}

Ref<SpellCastResult> SpellCastingService::begin_cast(
    Ref<SpellCastRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<SpellCastResult> result = make<SpellCastResult>();
    if (request == nullptr) {
        result->blocked_reason = "request_missing"_s;
        result->errors.append("request_missing"_s);
        return result;
    }
    result->spell_id = request->spell_id;
    result->caster_id = request->caster_id;
    result->astral_before = character != nullptr ? character->astral_energy : request->astral_before;
    Ref<SpellCastQuote> quote_result = quote(request, character);
    // Bis hierher entscheidet das Original, OB ueberhaupt gezaubert wird
    // (Z. 293-298 bzw. Z. 4020-4045). Ein Abbruch kostet nichts.
    // Am Sonderort ist JEDER Abbruch frei: Z. 3012/3014 ziehen erst ab,
    // nachdem beide Pruefungen bestanden sind.
    bool blocks_before_any_cost = request->usage_context == CONTEXT_MAGIC_ORDER || EARLY_BLOCK_REASONS().has(quote_result->blocked_reason);
    if (!quote_result->applicable && blocks_before_any_cost) {
        result->blocked_reason = quote_result->blocked_reason;
        result->messages = quote_result->messages;
        result->cancelled = quote_result->blocked_reason == "cancelled"_s;
        result->astral_after = character != nullptr ? character->astral_energy : result->astral_before;
        return result;
    }
    result->effect_id = quote_result->expected_effect;
    if (quote_result->target_result != nullptr) {
        result->target_ids = quote_result->target_result->selected_actor_ids;
    }
    // KORRIGIERTE REIHENFOLGE (2026-08-11): Z. 4046/299 druckt die
    // Konzentrationsmeldung und Z. 4047/299 verbraucht die Zutaten, BEVOR die
    // Sprungtabelle ueberhaupt erreicht wird. Erst dort stehen die
    // Astralpruefung (Z. 4085/303), die Kampfsperre `IFKP=.` und die
    // Schild-Ausschlusspruefung (Z. 4252/4352).
    //
    // Vorher hat dieser Port all das in `quote()` abgewiesen und die Zutaten
    // behalten. Das war eine echte Abweichung: im Original ist der Zauber ab
    // der Konzentrationsmeldung bezahlt, egal was danach kommt.
    result->messages = _spell_prologue(quote_result);
    // Nr. 304: alles, was ab hier gedruckt wird, steht im Original hinter
    // einem zweiten `SYS5681` -- ausser am Sonderort des Magierordens.
    bool blank_before_exit = _blank_line_before_late_exit(request->usage_context);
    if (!quote_result->ingredients_required.is_empty()) {
        Dictionary before_quantities = _ingredient_snapshot(character, quote_result->ingredients_required);
        if (!IngredientService::consume_required(character, request->spell_id)) {
            result->blocked_reason = "insufficient_ingredients"_s;
            // Die EINZIGE Stelle hinter dem Vorspann ohne Leerzeile: sie
            // entspricht Z. 298/4045, und die steht im Original VOR der
            // Konzentrationsmeldung. Hier ist sie ein Verteidigungspfad --
            // `quote()` hat die Zutaten schon geprueft, `consume_required()`
            // duerfte gar nicht mehr scheitern.
            result->messages = _with_prologue(quote_result, array_of<String>({"ZU WENIG"_s, "INGREDENZIEN!"_s}), false);
            result->astral_after = character != nullptr ? character->astral_energy : result->astral_before;
            return result;
        }
        result->ingredient_results = _ingredient_delta(before_quantities, character, quote_result->ingredients_required);
    }
    // Alles, was `quote()` NACH der Zutatenpruefung abgewiesen hat, wird erst
    // jetzt wirksam -- die Zutaten sind zu diesem Zeitpunkt schon weg.
    if (!quote_result->applicable) {
        result->blocked_reason = quote_result->blocked_reason;
        result->messages = _with_prologue(quote_result, quote_result->block_messages, quote_result->blank_line_before_block);
        result->astral_after = character != nullptr ? character->astral_energy : result->astral_before;
        return result;
    }
    Ref<AstralResult> astral_result = AstralService::check_and_consume(character, quote_result->astral_cost);
    result->astral_after = character != nullptr ? character->astral_energy : result->astral_before;
    result->astral_spent = maxi(result->astral_before - result->astral_after, 0);
    if (!astral_result->valid) {
        result->blocked_reason = "insufficient_astral"_s;
        result->messages = _with_prologue(quote_result, astral_result->messages, blank_before_exit);
        return result;
    }
    // `FNR(20)>CH` ueberall, nur der BANNBRECHER vergleicht den ungerundeten
    // Wurf (`RND(TI)*20+1>CH`, `twnk`/`twnl`/`twnq` Z. 3018): dort misslingt
    // auch die Zahl, die CHARME genau trifft (Nr. 527).
    Int success_roll = rng != nullptr ? rng->randi_range(1, 20) : 20;
    result->rng_values.append(success_roll);
    Int highest_success = character != nullptr ? character->charisma - (request->spell_id == 5 ? 1 : 0) : 20;
    if (success_roll > highest_success) {
        result->failed = true;
        // Z. 304/4090 `SYS5681:SYS6041:PRINT"GELINGT NICHT!"` (Nr. 304).
        result->messages = _with_prologue(quote_result, array_of<String>({"GELINGT NICHT!"_s}), blank_before_exit);
        if (one_of(request->usage_context, {CONTEXT_WORLD, CONTEXT_COMBAT})) {
            result->sound_event_id = WORLD_CAST_FAILED_SOUND_EVENT;
        } else if (one_of(request->usage_context, {CONTEXT_DUNGEON, CONTEXT_DUNGEON_COMBAT})) {
            // Z. 4090/4091: eigener Fehlschlagklang, gleiche Bauform. Erkundung
            // und Kampf landen im Original auf DERSELBEN Zeile.
            result->sound_event_id = DUNGEON_CAST_FAILED_SOUND_EVENT;
        }
        result->astral_after = character->astral_energy;
        result->astral_spent = maxi(result->astral_before - result->astral_after, 0);
        return result;
    }
    result->success = true;
    result->variable_amount = request->variable_amount;
    // Z. 306/4110 `SYS5681:PRINT"ES GELINGT!"` (Nr. 304).
    result->messages = _with_prologue(quote_result, array_of<String>({"ES GELINGT!"_s}), blank_before_exit);
    // Weltkarte und Dungeon haben je eine EIGENE Sprungtabelle (siehe
    // WORLD_CAST_SOUND_EVENTS und DUNGEON_CAST_SOUND_EVENTS); die Stadt
    // kennt die Taste `Z` im Original ueberhaupt nicht (siehe CONTEXT_CITY
    // oben) und bleibt deshalb stumm.
    if (one_of(request->usage_context, {CONTEXT_WORLD, CONTEXT_COMBAT})) {
        result->sound_event_id = world_cast_sound_event(request->spell_id);
    } else if (one_of(request->usage_context, {CONTEXT_DUNGEON, CONTEXT_DUNGEON_COMBAT})) {
        // EINE Sprungtabelle fuer beide Dungeonkontexte -- Z. 4050/4052 kennt
        // keine Kampfunterscheidung, die steht erst in den Zweigen selbst.
        result->sound_event_ids = dungeon_cast_sound_events(request->spell_id);
    } else if (request->usage_context == CONTEXT_MAGIC_ORDER) {
        result->sound_event_id = bannbrecher_sound_event(request->special_location_id);
    }
    result->astral_after = character != nullptr ? character->astral_energy : result->astral_after;
    result->astral_spent = maxi(result->astral_before - result->astral_after, 0);
    return result;
}

// Der Vorspann jedes tatsaechlich begonnenen Zaubers: Zaubername (Z. 295 /
// 4040) und die zwei Konzentrationszeilen (Z. 299 / 4046). Ab hier ist der
// Zauber im Original bezahlt.
// Die Sperrmeldung eines Ortes. Der Bannbrecher am Sonderort hat eigene
// Worte (siehe MAGIC_ORDER_BLOCK_MESSAGES), ueberall sonst gilt `fallback`.
TypedArray<String> SpellCastingService::_block_messages(Ref<SpellCastRequest> request, String reason, TypedArray<String> fallback) {
    if (request->usage_context != CONTEXT_MAGIC_ORDER) {
        return fallback;
    }
    Array special = MAGIC_ORDER_BLOCK_MESSAGES().get(reason, Array()).to<Array>();
    TypedArray<String> lines;
    for (Variant entry : special) {
        lines.append(to_string(entry));
    }
    return !lines.is_empty() ? lines : fallback;
}

TypedArray<String> SpellCastingService::_spell_prologue(Ref<SpellCastQuote> quote_result) {
    TypedArray<String> lines;
    if (!quote_result->spell_name_message.is_empty()) {
        lines.append(quote_result->spell_name_message);
    }
    lines.append_array(CONCENTRATION_MESSAGES());
    return lines;
}

// Vorspann plus Ergebniszeilen. `tail` darf den Namen NICHT selbst schon
// enthalten -- dafuer gibt es `SpellCastQuote.block_messages`.
//
// `blank_line` ist die Leerzeile aus Abweichung Nr. 304. Z. 299/4046 endet
// auf `SYS5681`, der Cursor steht also schon auf einer frischen Zeile; ein
// zweites `SYS5681` am Anfang des Ausgangs laesst sie leer stehen. Alle
// spaeten Ausgaenge des allgemeinen Zaubermenues haben es, der Sonderort
// des Magierordens hat es an keiner Stelle.
TypedArray<String> SpellCastingService::_with_prologue(Ref<SpellCastQuote> quote_result, TypedArray<String> tail, bool blank_line) {
    TypedArray<String> lines = _spell_prologue(quote_result);
    if (blank_line && !tail.is_empty()) {
        lines.append(""_s);
    }
    lines.append_array(tail);
    return lines;
}

// Die SPAETE Ortssperre (Abweichung Nr. 384). Nur fuenf Zauber im Dungeon
// (Z. 4041) und zwei auf der Weltkarte (Z. 295 `IFJ=1ORJ=5GOTO302`) weist
// das Original sofort ab. Alle anderen laufen erst durch Kenntnis-, Zutaten-
// und Astralpruefung und scheitern dann in ihrer eigenen Zeile:
//
//   4250 Z=10:IFAS<ZGOTO4085      321 Z=10:IFAS<ZGOTO303
//   4251 IFKP=.GOTO4060           322 IFKP=.GOTO302
//   4120 Z=2:IFAS<ZGOTO4085
//   4121 IFH=1GOTO4060            (MAG. LICHT in der Dungeon-Kampfschleife)
//
// Da ist "DU KONZENTRIERST DICH..." schon gedruckt und die Zutaten sind weg.
// Liefert den Sperrgrund oder "".
String SpellCastingService::_late_context_block(Ref<SpellData> spell, Ref<SpellCastRequest> request) {
    String context = request->usage_context;
    if (spell->id == 1 && (context == CONTEXT_DUNGEON_COMBAT || (context == CONTEXT_DUNGEON && request->in_dungeon_combat))) {
        return LATE_BLOCK_LIGHT_IN_COMBAT;
    }
    if (spell->context != "combat_only"_s) {
        return ""_s;
    }
    if (context == CONTEXT_DUNGEON) {
        return DUNGEON_BLOCKED_SPELL_IDS().has(spell->id) ? ""_s : LATE_BLOCK_OUTSIDE_COMBAT;
    }
    return one_of(context, {CONTEXT_WORLD, CONTEXT_CITY}) ? LATE_BLOCK_OUTSIDE_COMBAT : ""_s;
}

bool SpellCastingService::_is_context_valid(Ref<SpellData> spell, String usage_context) {
    if (usage_context == CONTEXT_DUNGEON_COMBAT) {
        // Z. 4041 steht VOR der Sprungtabelle und damit vor jeder
        // Kampf-/Erkundungsunterscheidung -- die Ortssperre gewinnt.
        if (DUNGEON_BLOCKED_SPELL_IDS().has(spell->id)) {
            return false;
        }
        return spell->context == "combat_only"_s || spell->context == "both"_s;
    }
    if (usage_context == CONTEXT_COMBAT) {
        return spell->context == "combat_only"_s || spell->context == "both"_s;
    }
    if (one_of(usage_context, {CONTEXT_WORLD, CONTEXT_CITY, CONTEXT_DUNGEON, CONTEXT_MAGIC_ORDER})) {
        return spell->context == "non_combat_only"_s || spell->context == "both"_s;
    }
    return false;
}

Int SpellCastingService::_astral_cost_for_request(Ref<SpellData> spell, Ref<SpellCastRequest> request) {
    if (spell == nullptr) {
        return 0;
    }
    if (spell->id == 4) {
        return WunderheilungEffectService::BASE_ASTRAL_COST;
    }
    return spell->astral_cost;
}

Dictionary SpellCastingService::_ingredient_snapshot(Ref<CharacterData> character, TypedArray<Int> ingredient_ids) {
    Dictionary snapshot;
    if (character == nullptr) {
        return snapshot;
    }
    for (Int ingredient_id : ingredient_ids) {
        snapshot.set(ingredient_id, character->get_ingredient_quantity(ingredient_id));
    }
    return snapshot;
}

TypedArray<Dictionary> SpellCastingService::_ingredient_delta(
    Dictionary before, Ref<CharacterData> character, TypedArray<Int> ingredient_ids) {
    TypedArray<Dictionary> result;
    if (character == nullptr) {
        return result;
    }
    for (Int ingredient_id : ingredient_ids) {
        result.append(dict(
            {{"ingredient_id"_s, ingredient_id},
             {"name"_s, IngredientCatalog::get_ingredient_name(ingredient_id)},
             {"before"_s, to_int(before.get(ingredient_id, 0))},
             {"after"_s, character->get_ingredient_quantity(ingredient_id)}}));
    }
    return result;
}

bool SpellCastingService::_is_target_required(Ref<SpellData> spell) {
    return spell != nullptr
           && one_of(spell->target_type, {SpellTargetType::Type::DIRECTION_FIRST_ENEMY, SpellTargetType::Type::DIRECTION_ALL_IN_LINE});
}

bool SpellCastingService::_requires_combat_target_resolution(Ref<SpellData> spell) {
    return spell != nullptr
           && one_of(
               spell->target_type, {SpellTargetType::Type::DIRECTION_FIRST_ENEMY, SpellTargetType::Type::DIRECTION_ALL_IN_LINE,
                                    SpellTargetType::Type::ALL_MATCHING_ENEMIES, SpellTargetType::Type::ALL_ENEMIES_AND_SELF});
}

String SpellCastingService::_combat_precondition_block(Ref<SpellData> spell, Ref<CharacterData> character) {
    if (spell == nullptr || character == nullptr) {
        return "missing_character"_s;
    }
    switch (spell->id) {
        case 3: {
            if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD)) {
                return "mutually_exclusive_effect_active"_s;
            }
            break;
        }
        case 6: {
            if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_SHIELD)) {
                return "mutually_exclusive_effect_active"_s;
            }
            break;
        }
        case 16: {
            if (character->vitality < 21) {
                return "minimum_vitality"_s;
            }
            break;
        }
    }
    return ""_s;
}

static const ClassBinder<SpellCastingService> binder_SpellCastingService(
    "SpellCastingService", "res://scripts/magic/spell_casting_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
