"""Erzeugt Skripte fuer compare.sh, in denen eine wohlhabende Figur jeden Bewohner jedes Ortes anspricht und ihm Stichworte nennt.
    python tools/compare/talk.py <Zufallszahl> [Bewohner je Skript]
Jedes Skript heisst wort_<Ort><Nummer>."""
import collections
import json
import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
DATA = HERE.parents[1] / "res/data"
PLACES = {**{c: (f"cities/{c}.json", f"cities/{c}") for c in ("trisdic", "worthal", "gaht", "ackbah", "damraskan", "muspel", "mubrak", "castle")},
    "white_circle": ("magic_orders/white_circle.json", "magic_orders/white_circle_temple"),
    "black_tower": ("magic_orders/black_tower.json", "magic_orders/black_circle_tower"),
    "fire_castle": ("locations/fire_castle.json", "locations/fire_castle"), "skull_keep": ("skull_keep/skull_keep.json", "locations/skull_keep")}
RICH = ["character.gold 20000", "character.food 40", "character.vitality 60", "character.vitality_max 300", "character.astral_energy 90",
    "character.astral_energy_max 99", "character.strength 16", "character.dexterity 16", "character.intelligence 17", "character.charisma 9",
    "character.attack 14", "character.defense 14", "character.poison_level 2", "character.pending_combat_training_points 6",
    "character.pending_attribute_training_points 6", "character.owned_weapon_ids [0,2,5,9]", "character.owned_armor_ids [0,2,4]",
    "character.owned_shield_ids [0,1]", "character.known_spell_ids [1,2,3,5,6,7,8,9,10,11,12,13,14,15,16]",
    "character.ingredient_quantities [30,30,30,30,30,30,30,30]", "character.experience 9000"]
STEPS = {"Up": (0, -1), "Down": (0, 1), "Left": (-1, 0), "Right": (1, 0)}


def load(name):
    return json.loads((DATA / name).read_text(encoding="utf-8"))


def keywords():
    """Stichworte je Bewohner aus allen Tabellen, die ein `npc_id` und Woerter mit vier Buchstaben nennen."""
    words = {k["id"]: k["input_text"] for k in load("quests/keywords.json")["keywords"]}
    found = collections.defaultdict(set)
    for b in load("quests/npc_keyword_bindings.json")["bindings"]:
        found[b["npc_id"]].add(words.get(b["keyword_id"], "NAME"))
    for path in DATA.rglob("*.json"):
        stack = [json.loads(path.read_text(encoding="utf-8"))]
        while stack:
            at = stack.pop()
            if isinstance(at, list):
                stack += at
            elif isinstance(at, dict):
                stack += at.values()
                if at.get("npc_id"):
                    own = [at.get("keyword"), at.get("input_text"), at.get("selection_keyword"), *(at.get("dialogue_keys") or [])]
                    found[at["npc_id"]] |= {w for w in own if isinstance(w, str) and len(w) == 4 and w.isalpha() and w.isupper()}
    return found


def stand_next_to(place, spot):
    """Freies Nachbarfeld und die Richtung von dort zum Bewohner."""
    taken = {(n["local_position"]["x"], n["local_position"]["y"]) for n in place["npc_spawns"]}
    width, rows = place["width"], place["tiles"]
    flat = [t for row in rows for t in (row if isinstance(row, list) else [row])]
    free = []
    for name, (dx, dy) in STEPS.items():
        x, y = spot[0] - dx, spot[1] - dy
        if 0 <= x < width and 0 <= y < place["height"] and (x, y) not in taken:
            free.append((flat[y * width + x] not in place["walkable_tile_values"], name, x, y))
    return min(free)[1:] if free else None


def main():
    dice = random.Random(int(sys.argv[1]))
    size = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    known = keywords()
    for name, (path, scene) in PLACES.items():
        place = load(path)
        people = [n for n in place["npc_spawns"] if n.get("local_position")]
        for number in range(0, len(people), size):
            lines = ["wait 10", "newgame", f"set current_area_id {place['area_id']}"]
            for person in people[number:number + size]:
                spot = stand_next_to(place, (person["local_position"]["x"], person["local_position"]["y"]))
                if not spot:
                    continue
                way, x, y = spot
                words = sorted(known[person["npc_id"]] - {"WIED"})
                words = dice.sample(words, min(5, len(words))) + dice.sample(["NAME", "BERU", "GESU", "GOLD", "ARSC", "HILF", "WAFF", "RUES", "TRIN", "SPIE", "ZAUB"], 3)
                for word in words:
                    # Fuer jedes Stichwort neu ansprechen: viele wenden sich nach einer Antwort ab
                    lines += ["set " + r for r in RICH]
                    lines += [f"place {place['area_id']} res://scenes/{scene}.tscn {x} {y}", "wait 20", "key K", "wait 12", f"key {way}", "wait 90"]
                    for letter in word:
                        lines += [f"key {letter}", "wait 2"]
                    lines += ["key Enter", "wait 100", f"shot {len(lines):05}_{word}"]
                    for _ in range(4):
                        lines += [f"key {dice.choice(['J', 'J', 'J', 'N', 'Space', 'Space', '1', '2', 'A', 'B', 'Enter'])}", f"wait {dice.choice([20, 60, 120])}"]
                    lines += [f"shot {len(lines):05}_antwort"]
                for letter in "WIED":
                    lines += [f"key {letter}", "wait 2"]
                lines += ["key Enter", "wait 60", f"shot {len(lines):05}_wied"]
            lines += ["save 1"]
            (HERE / f"wort_{name}{number // size}.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
            print(f"wort_{name}{number // size}")


if __name__ == "__main__":
    main()
