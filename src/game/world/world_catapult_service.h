// Uebersetzt aus scripts/world/world_catapult_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class MapData;
class TravelState;
class WorldCatapultResult;
class WorldMonsterState;

// Das Schiffskatapult (Original-Taste `K`, DDD-Quellcode.bas Z. 440-456,
// Herleitung in docs/ship_system_analysis.md Abschnitt 4).
//
// ```
// 449 H=892:X=0:Y=0:HQ=30
// 450 POKEH,HQ:H=H+11*(R=.)-11*(R=1)+(R=2)-(R=3):HQ=PEEK(H):POKEH,21:...
//     X=X+(R=2)-(R=3):Y=Y+(R=.)-(R=1):IFHQ>31ANDFNR(20)<=GEGOTO453
// 451 IFABS(X)=3ORABS(Y)=3ORHQ=5ORHQ=9THEN..."DANEBEN!"
// 452 GOTO450
// ```
//
// Das Geschoss wandert Feld fuer Feld durch das 11x11-Sichtfenster. Es
// traegt keinen Schaden ein: ein Treffer LEERT nur den Slot der
// Verfolgertabelle (Z. 456 "VERTRIEBEN!"), er toetet nicht und gibt keine
// Erfahrung.
//
// Reine Logik ohne Anzeige -- die Flugbahn steht als `path` im Ergebnis,
// damit der Aufrufer sie animieren kann.
class WorldCatapultService : public RefCounted {
    DDD_CLASS(WorldCatapultService, RefCounted)
public:
    // Z. 451 `ABS(X)=3ORABS(Y)=3`: drei Felder weit, das dritte eingeschlossen
    // (die Trefferpruefung in Z. 450 laeuft VOR der Reichweitenpruefung).
    static constexpr Int RANGE_IN_FIELDS = 3;
    // Z. 451 `HQ=5ORHQ=9`: Wald und Gebirge fangen das Geschoss ab. Alles
    // andere Gelaende laesst es durch -- auch Land, ueber das ein Schiff nie
    // fahren koennte.
    static const TypedArray<Int>& BLOCKING_TILE_IDS();
    // Z. 450 `FNR(20)<=GE`: der Trefferwurf haengt allein an der
    // Geschicklichkeit, nicht an Waffe, Stufe oder Entfernung.
    static constexpr Int HIT_ROLL_SIDES = 20;

    static Ref<WorldCatapultResult> fire(
        Ref<TravelState> travel_state, Ref<WorldMonsterState> monster_state, Ref<MapData> map_data, Vector2i player_position,
        Vector2i direction, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    static Int _slot_index_at(Ref<WorldMonsterState> monster_state, Vector2i offset);
    static bool _blocks(Ref<MapData> map_data, Vector2i position);
    static String _enemy_name(Int enemy_index);
};

}  // namespace ddd
