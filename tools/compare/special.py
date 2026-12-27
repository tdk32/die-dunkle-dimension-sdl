"""Erzeugt Skripte fuer compare.sh, die gezielt seltene Stellen anlaufen: alle Gegner, Reittiere und Schiff, Verliese, Drachenhort,
Schaedelfeste, Spielhoelle und Stadttor, Druidenhaus, Speichern und Laden.
    python tools/compare/special.py <Zufallszahl>
Gibt die Namen der Skripte aus; jedes heisst ziel_<Stelle>."""
import json
import random
import sys
from pathlib import Path

from talk import RICH, STEPS, load, stand_next_to

HERE = Path(__file__).resolve().parent
ARROWS = ["Up", "Down", "Left", "Right"]
ITEMS = ["set quest_item_state.amounts " + json.dumps(dict.fromkeys(
    ["crystal_shard", "dragon_claw", "glass_flute", "blasrohr", "elbenbogen", "eichendolch"], 1))]
STRONG = [f"set {line}" for line in RICH] + ["set character.vitality 300", "set character.owned_weapon_ids [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18]",
    "set character.owned_armor_ids [0,1,2,3,4,5,6]"]
LIGHT = ["set dungeon_runtime_state.light_source 1", "set dungeon_runtime_state.light_remaining 90"]
ARMOR = "set character.equipped_armor_id 6"
dice = random.Random(int(sys.argv[1]))


class Script:
    def __init__(self, name, rich=True):
        self.name, self.lines, self.shots = "ziel_" + name, ["wait 10", "newgame"] + (STRONG if rich else []), 0

    def add(self, *orders):
        self.lines += orders
        return self

    def shot(self, label):
        self.shots += 1
        return self.add(f"shot {self.shots:04}_{label}")

    def keys(self, *names, wait=30, shot=True):
        for name in names:
            self.add(f"key {name}", f"wait {wait}")
            if shot:
                self.shot(name)
        return self

    def word(self, text, wait=100):
        for letter in text:
            self.add(f"key {letter}", "wait 3")
        return self.add("key Enter", f"wait {wait}").shot(text)

    def dice(self, stock, count, waits=(12, 30, 60)):
        for number in range(count):
            self.add(f"key {dice.choice(stock)}", f"wait {dice.choice(waits)}")
            if number % 4 == 3:
                self.shot("zufall")
        return self

    def write(self):
        text = "\n".join(self.lines + ["wait 60", "shot ende", "save 1"]) + "\n"
        (HERE / f"{self.name}.txt").write_text(text, encoding="utf-8", newline="\n")
        print(self.name)


def fights():
    enemies = load("enemies/combat_enemy_stats.json")["enemies"]
    letters = list("ABCDEFGHIJKLMNOP")
    for first in range(0, len(enemies), 4):
        script = Script(f"kampf{first // 4:02}")
        for enemy in enemies[first:first + 4]:
            wet = enemy["index"] < 5
            script.add(*STRONG, f"set travel_state.mode {4 if wet else 1}", "fight " + json.dumps(dict(
                enemy_original_id=enemy["index"], enemy_name=enemy["name"], enemy_count=dice.randint(1, 5), terrain_id=0 if wet else dice.randint(3, 9),
                world_position=dict(x=65, y=68), player_level=5, travel_mode=4 if wet else 1, world_monster_index=enemy["index"]), ensure_ascii=False),
                "wait 120").shot(enemy["name"].replace("Ä", "AE").replace("Ö", "OE"))
            script.keys("W", dice.choice("BCDEFGHIJKLMNOPQRS"), wait=60)
            for _ in range(3):
                # Zauber mit Richtung, Angriff mit Richtung, ein Schritt
                script.add("set character.astral_energy 90")
                script.keys("Z", dice.choice(letters), wait=40).keys(dice.choice(ARROWS + ["5"]), dice.choice(["J", "Enter", "Up"]), wait=90)
                script.keys("A", dice.choice(ARROWS), wait=90).dice(ARROWS, 4)
            script.dice(ARROWS * 2 + ["A"] * 4 + ["Space"], 16)
        script.write()


def travel():
    for name, slot, spot, keys in (("pferd", 2, (65, 68), ["H", "S", "I"]), ("echse", 5, (65, 68), ["L", "L"]), ("reittier", 3, (65, 68), ["H", "S"]),
            ("schiff", 4, (51, 19), ["K"])):
        script = Script(name).add(f"set player_map_position {json.dumps(dict(x=spot[0], y=spot[1]))}",
            f"call travel_state.acquire_vehicle [{slot},{json.dumps(dict(x=spot[0], y=spot[1]))}]", "scene res://scenes/map/world_map.tscn", "wait 60")
        script.shot("start").keys("B", wait=60)
        for _ in range(6):
            for key in keys:
                script.keys(key, dice.choice(ARROWS), wait=60)
            script.dice(ARROWS, 8, (12, 30, 90))
        script.keys("L", "B", "W", "D", "R", "B", "J", "Z", "A", "I", "Space", "Q", "J", wait=60).write()


def dungeons():
    for name in ("kroloc_castle", "schatzhoehle"):
        plan = load(f"dungeons/{name}.json")
        area = 15 if name == "kroloc_castle" else 12
        for level in plan["levels"]:
            script = Script(f"{name[:6]}{level['level_index']}").add(*ITEMS, f"place {area} res://scenes/dungeon3d/{name}.tscn 0 0", "wait 200").shot("eingang")
            free = [(r, c) for r, row in enumerate(level["tiles"]) for c, tile in enumerate(row) if tile != 1]
            special = [p for p in free if level["tiles"][p[0]][p[1]] in (3, 4, 5)]
            for row, col in dice.sample(free, 3) + special[:3]:
                script.add(*STRONG, f"set dungeon_runtime_state.level_index {level['level_index']}", f"set dungeon_runtime_state.row {row}",
                    f"set dungeon_runtime_state.col {col}", *LIGHT, ARMOR,
                    f"place {area} res://scenes/dungeon3d/{name}.tscn 0 0", "wait 120").shot(f"feld{row}_{col}")
                script.keys("E", "Up", "Left", "Up", "Right", "Up", "S", "K", "J", wait=70)
                script.keys("Z", dice.choice("ABCDEFGHIJKLMNOP"), "J", "J", wait=60).keys("A", "A", "W", "F", "A", "R", "C", "A", wait=60)
                script.keys("B", wait=30).word(dice.choice(["KRAL", "FLOE", "KRIS", "ABCD"]), 300).dice(ARROWS * 2 + ["A"] * 4 + ["Down", "Space", "K"], 12)
            script.write()


def crypt():
    plan = load("dungeons/kroloc_castle.json")
    for number, ending in enumerate((["B"], ["A"] * 12, ["Z", "B", "J"] * 4)):
        script = Script(f"gruft{number}").add(*ITEMS, "place 15 res://scenes/dungeon3d/kroloc_castle.tscn 0 0", "wait 120", *STRONG,
            "set dungeon_runtime_state.level_index 3", "set dungeon_runtime_state.row 1", "set dungeon_runtime_state.col 14", "set dungeon_runtime_state.facing 1", *LIGHT, ARMOR,
            "place 15 res://scenes/dungeon3d/kroloc_castle.tscn 0 0", "wait 120").keys("E", "Up", wait=200)
        for _ in range(6):
            script.keys("S", wait=300)
        script.keys("Up", "Space", "Space", "Space", "Space", wait=250)
        if ending == ["B"]:
            script.keys("B", wait=60).word("EICH", 400).keys("Space", "Space", "Space", "Space", wait=300)
        else:
            script.keys(*ending, wait=120)
        script.write()


def shard():
    """Der verschlossene Raum der Schatzhoehle: Drachenkralle, Glasfloete, Kristallsplitter."""
    script = Script("splitter").add(ITEMS[0].replace('"crystal_shard": 1', '"crystal_shard": 0'), "place 12 res://scenes/dungeon3d/schatzhoehle.tscn 0 0",
        "wait 120", "set dungeon_runtime_state.level_index 8", "set dungeon_runtime_state.row 1", "set dungeon_runtime_state.col 1",
        "set dungeon_runtime_state.facing 3", *LIGHT, ARMOR, "place 12 res://scenes/dungeon3d/schatzhoehle.tscn 0 0", "wait 120").shot("start")
    script.keys("Up", "B", wait=60).word("FLOE", 100).keys("B", wait=60).word("KRAL", 200).keys("Up", wait=200).keys("Space", "Space", wait=200)
    script.keys("B", wait=60).word("FLOE", 60)
    for _ in range(30):
        script.add("wait 30").shot("splitter")
    script.keys("Space", "Space", "B", wait=200).word("KRAL", 200).keys("Down", "Up", wait=100).write()


def lair():
    for number in range(3):
        script = Script(f"drachenhort{number}")
        if number < 2:
            script.add("set character.attack 18", "set character.strength 18")
        if number:
            script.add(ARMOR)
        script.add("place 13 res://scenes/dragon_lair/dragon_lair.tscn 0 0", "wait 200").shot("start").keys(*["Space"] * 5, wait=250)
        script.keys("W", "R", "W", "J", "Z", "B", wait=90)
        for _ in range(12):
            script.keys("Up", dice.choice(ARROWS), "A", "A", wait=90)
            script.add("set character.vitality 300")
        script.keys(*["Space"] * 24, wait=240).write()


def skull():
    # Waechter und Hallen
    script = Script("schaedel0").add(*ITEMS, "place 16 res://scenes/locations/skull_keep.tscn 17 36", "wait 60").shot("start")
    script.keys("Z", "J", wait=300).keys("Up", "Up", "K", "Up", "R", "I", "Space", "W", "F", "X", wait=60)
    for _ in range(14):
        script.dice(ARROWS + ["Up"] * 3, 4).keys("A", dice.choice(ARROWS), "Z", dice.choice(ARROWS), wait=60)
        script.add("set character.vitality 300", "set character.astral_energy 90")
    script.write()
    # Kristall: Sieg, falsches Wort, falscher Ort; danach Abspann oder Untergang
    for number, (word, x, y) in enumerate((("HINFORT", 18, 4), ("TROFNIH", 18, 4), ("ABCD", 17, 4), ("HINFORT", 5, 20))):
        for item in ("KRIS", "SPLI") if number == 0 else ("KRIS",):
            script = Script(f"kristall{number}{item[0].lower()}").add(*ITEMS, f"place 16 res://scenes/locations/skull_keep.tscn {x} {y}", "wait 170").shot("start")
            script.keys("B", wait=40).word(item, 200)
            for _ in range(4):
                script.keys("Space", "Space", wait=200)
            script.word(word, 300)
            for _ in range(40):
                script.keys("Space", wait=200)
            script.write()
    # Erzdaemon
    script = Script("daemon").add("place 16 res://scenes/locations/skull_keep.tscn 2 3", "wait 60").shot("start").keys("Space", wait=200)
    script.keys(*["Up", "Space"] * 10, wait=200).write()


def mubrak():
    for number in range(3):
        script = Script(f"spiel{number}")
        for _ in range(3):
            script.add("set character.gold 20000", "place 9 res://scenes/cities/mubrak.tscn 5 11", "wait 30")
            script.keys("K", "Left", wait=90)
            script.word("SPIE", 120)
            for _ in range(6):
                script.keys("J", wait=60).keys(dice.choice("123456789"), dice.choice("0123456789"), "Enter", wait=60).keys("J", "Space", "Space", wait=240)
        script.write()
    script = Script("stadttor").add("place 9 res://scenes/cities/mubrak.tscn 16 34", "wait 30").keys("K", "Down", wait=90).word("STAD", 200)
    script.keys("J", wait=300).keys("Down", "Down", "Down", "Up", wait=60).write()


def druid():
    topics = ["NAME", "BERU", "DRUI", "HILF", "HELF", "SEHE", "GESU", "GOLD", "WIED"]
    script = Script("druide").add("set character.vitality 5", "place 1 res://scenes/locations/druid_cottage.tscn 0 0", "wait 120").shot("start")
    for topic in topics:
        script.word(topic, 200).keys("Space", "J", wait=100)
    script.write()


def saves():
    script = Script("speichern").add("scene res://scenes/map/world_map.tscn", "wait 40")
    script.keys("Q", "3", "J", wait=100).keys("Q", "N", wait=60)
    for slot, x in ("0", 84), ("7", 86):
        script.add(f"set player_map_position {json.dumps(dict(x=x, y=57))}", "scene res://scenes/map/world_map.tscn", "wait 40")
        script.keys("Right", "Q", slot, "J", "J", wait=100)
    for slot in "3", "7", "5", "0":
        script.add("set character.gold 1", "scene res://scenes/boot/boot.tscn", "wait 60").keys("Space", "Space", wait=90)
        script.keys("L", slot, "J", wait=150).keys("Right", "I", "Space", wait=60)
    script.write()


def meet(script, city, npc, word, answers, extra=()):
    """Bewohner ansprechen, ein Stichwort nennen und die Fragen der Reihe nach beantworten."""
    place = load(f"cities/{city}.json")
    at = next(n["local_position"] for n in place["npc_spawns"] if n["npc_id"] == npc)
    way, x, y = stand_next_to(place, (at["x"], at["y"]))
    script.add(*STRONG, *extra, f"place {place['area_id']} res://scenes/cities/{city}.tscn {x} {y}", "wait 20").keys("K", way, wait=90).word(word, 150)
    for answer in answers:
        script.keys(answer, wait=100) if len(answer) == 1 or answer in ("Space", "Enter", "Backspace") else script.word(answer)
    script.word("WIED", 60)


def trade():
    for city, smith, armorer in (("trisdic", "trisdic_weaponsmith", "trisdic_armorer"), ("worthal", "worthal_weaponsmith_01", "worthal_armorer_01"),
            ("gaht", "gaht_weaponsmith_01", "gaht_armorer_01"), ("ackbah", "ackbah_weaponsmith_01", "ackbah_armorer_01"),
            ("damraskan", "damraskan_weaponsmith_01", "damraskan_armorer_01"), ("muspel", "muspel_weaponsmith_01", "muspel_armorer_01"),
            ("mubrak", "mubrak_weaponsmith_01", "mubrak_armorer_01")):
        script = Script("handel_" + city)
        few = ["set character.owned_weapon_ids [0]", "set character.owned_armor_ids [0]", "set character.owned_shield_ids []"]
        poor = few + ["set character.gold 3"]
        for npc, word in ((smith, "WAFF"), (armorer, "RUES")):
            for letter in dice.sample("BCDEFGH", 3):
                meet(script, city, npc, word, ["Space", "K", letter, "J", "Space", "Space"], few)
            meet(script, city, npc, word, ["K", "B", "J", "Space"], poor)
            meet(script, city, npc, word, ["K", "C", "N", "Space"], few)
            meet(script, city, npc, word, ["K", "Z", "Backspace", "Space"], few)
            for letter in dice.sample("ABCDEF", 3):
                meet(script, city, npc, word, ["Space", "V", letter, "J", "Space", "Space"])
            meet(script, city, npc, word, ["V", "G", "J", "Space"], few)
            meet(script, city, npc, word, ["N", "Space", "Space"])
        script.write()


def people():
    script = Script("seebaer")
    for answers in (["J", "N", "J", "J", "J", "J"], ["N"], ["J", "J"], ["J", "N", "N"], ["J", "N", "J", "N"], ["J", "N", "J", "J", "N"], ["J", "N", "J", "J", "J", "N"]):
        meet(script, "worthal", "worthal_old_sailor_01", "SEEM", answers + ["NAME", "BERU", "GESU", "ABCD"], ["set quest_item_state.amounts {}"])
    meet(script, "worthal", "worthal_old_sailor_01", "SEEM", ["J", "N", "J", "J", "J", "J"], ["set character.gold 2"])
    script.keys("P", wait=60).add("scene res://scenes/map/world_map.tscn", "wait 60").keys("P", "P", wait=60).write()
    script = Script("kraeuter")
    for city, npc in (("trisdic", "trisdic_herbalist_01"), ("gaht", "gaht_herbalist_01"), ("ackbah", "ackbah_herbalist_01"), ("damraskan", "damraskan_herbalist_01"),
            ("muspel", "muspel_herbalist_01"), ("mubrak", "mubrak_herbalist_01")):
        meet(script, city, npc, "KRAE", ["J", "A", "J", "C", "J", "Z", "N", "Space"], ["set character.ingredient_quantities [1,1,1,1,1,1,1,1]"])
        meet(script, city, npc, "KRAE", ["N", "Space"])
        meet(script, city, npc, "KRAE", ["J", "B", "J", "Space"], ["set character.gold 1"])
        meet(script, city, npc, "GIFT", ["Space", "Space", "J", "GESU", "BERU"])
        for answers in (["J", "J"], ["J", "N"], ["N"]):
            meet(script, city, npc, "DOMI", answers + ["Space"])
    script.write()
    script = Script("koenig")
    for word in "KOEN", "LAND", "TOCH", "ABKO", "GESU", "GOLD", "NAME", "ABCD":
        meet(script, "castle", "castle_king_01", word, ["Space", "Space", "J", "Space"])
    for letters in "ABCD", "GHIJ", "EFGH":
        meet(script, "castle", "castle_king_01", "MUBR", ["J", *letters, "Space", "Space"])
    meet(script, "castle", "castle_king_01", "MUBR", ["N", "Space"])
    meet(script, "castle", "castle_king_01", "KOEN", ["Space", "Space", "Space"], ["set character.experience 60000"])
    script.write()
    script = Script("tor")
    for answers, extra in ((["J", "J"], ()), (["J", "N"], ()), (["N"], ()), (["J", "J"], ["set character.gold 4"]), (["Backspace", "J"], ())):
        meet(script, "mubrak", "mubrak_guard_09", "STAD", answers, extra)
        script.keys("Down", "Down", "Right", wait=60)
    script.write()


def fire():
    script = Script("feuerechse").add(*ITEMS, "place 14 res://scenes/locations/fire_castle.tscn 29 29", "wait 60").shot("start").keys("K", "Up", "Up", wait=60)
    for _ in range(40):
        script.add("wait 12").shot("flug")
    script.keys("Up", "L", "Up", "Left", "L", "Down", "B", wait=60)
    script.add("place 14 res://scenes/locations/fire_castle.tscn 17 36", "wait 60").keys("Down", "J", "Down", wait=90).write()


def cottage():
    script = Script("cerfax")
    for word in ("NAME", "BERU", "DRUI", "HILF", "HELF", "SEHE", "GESU", "GOLD", "HEIL", "MAGI", "ABCD", "WIED"):
        for answer in "J", "N":
            script.add("set character.vitality 5", "set character.poison_level 2", "place 1 res://scenes/locations/druid_cottage.tscn 5 5", "wait 60")
            script.keys("K", "Up", wait=90).word(word, 200).keys("Space", answer, "Space", wait=150)
    script.keys("K", "Space", "K", "Left", "Up", "B", wait=60).write()


def triumph():
    """Der Riesenlindwurm faellt, Prinzessin Sheila wird befreit."""
    for number in range(2):
        script = Script(f"drachensieg{number}").add(ARMOR, "place 13 res://scenes/dragon_lair/dragon_lair.tscn 0 0", "wait 200").keys(*["Space"] * 6, wait=200)
        script.keys("W", dice.choice("GHIJK"), wait=90).keys("Up", "Up", wait=60)
        # je ein Kopf links, in der Mitte und rechts; dazwischen liegt ein Feld ohne Kopf
        for sides in (["Left"], ["Left", "Left"], ["Right"] * 4):
            script.keys(*sides, "Up", wait=60)
            for blow in range(70):
                script.add("set character.vitality 300", "set character.attack 95", "key A", "wait 70")
                if blow % 5 == 4:
                    script.shot("hieb")
        for _ in range(70):
            script.keys("Space", wait=150)
        script.write()


def guardians():
    for number in range(2):
        script = Script(f"waechter{number}").add(*ITEMS)
        for x, y in dice.sample([(1, 9), (2, 9), (5, 9), (7, 9), (9, 9)], 4):
            script.add(*STRONG, "set character.attack 60", "set character.strength 40" if number else "set character.strength 16",
                f"place 16 res://scenes/locations/skull_keep.tscn {x} {y}", "wait 60")
            script.keys("W", wait=60).dice(["Left", "Right", "Space"], 24, (40, 60))
            for _ in range(6):
                script.keys("A", dice.choice(ARROWS), wait=60).dice(ARROWS, 2).keys("Z", dice.choice(ARROWS), wait=60)
                script.add("set character.vitality 300")
        script.write()


for part in (fights, travel, dungeons, crypt, shard, lair, skull, mubrak, druid, saves, trade, people, fire, cottage, triumph, guardians):
    part()
