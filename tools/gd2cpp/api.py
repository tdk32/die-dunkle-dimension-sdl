"""Typen und Mitglieder der Godot-API, gelesen aus `extension_api.json`.

Alle Typen sind Zeichenketten in GDScript-Schreibweise: `int`, `Array[String]`, `Node`,
eigene Klassen mit ihrem C++-Namen (`CityGateService::Result`). `meta:X` steht fuer die
Klasse selbst (nicht fuer ein Exemplar), `enum:X::Kind` fuer eine Aufzaehlung.
"""
import json
import re

ALIAS = {"StringName": "String", "NodePath": "String", "GDScript": "Script", "Nil": "null",
         "PackedInt64Array": "PackedInt32Array", "PackedFloat64Array": "PackedFloat32Array"}
PACKED = {"PackedByteArray": "int", "PackedInt32Array": "int", "PackedFloat32Array": "float", "PackedStringArray": "String",
          "PackedVector2Array": "Vector2", "PackedVector3Array": "Vector3", "PackedColorArray": "Color"}
VALUES = {"Vector2", "Vector2i", "Vector3", "Vector3i", "Rect2", "Rect2i", "Color", "Quaternion", "Basis", "Transform2D", "Transform3D"}
BUILTIN = {"int", "float", "bool", "String", "Array", "Dictionary", "Callable", "Signal", "Variant", "null", "void"} | VALUES | set(PACKED)
# Eigenschaften der Engine, die in der Laufzeit keine einfachen Felder sind.
ACCESSOR = {"global_position", "size", "playing", "global_transform", "rotation_degrees", "seed",
            "offset_left", "offset_top", "offset_right", "offset_bottom"}


def norm(t):
    if t == "CanvasItemMaterial,ShaderMaterial":
        return "Material"
    t = t.split(",")[0]
    if t.startswith(("enum::", "bitfield::")):
        return "int"
    if t.startswith("typedarray::"):
        e = t[12:]
        e = e.split(":")[-1] if "/" in e else e
        return f"Array[{norm(e)}]"
    if t.startswith("typeddictionary::"):
        return "Dictionary"
    if t.endswith("*"):
        return "Variant"
    return ALIAS.get(t, t)


def elem(t):
    """Elementtyp beim Durchlaufen oder Indizieren."""
    if t in PACKED:
        return PACKED[t]
    m = re.match(r"Array\[(.*)\]$", t)
    if m:
        return m[1]
    if t == "String":
        return "String"
    if t == "int":
        return "int"
    if t in ("Vector2", "Vector3", "Color", "Quaternion"):
        return "float"
    if t in ("Vector2i", "Vector3i"):
        return "int"
    return "Variant"


def dict_types(t):
    m = re.match(r"Dictionary\[(\w+), ?(.*)\]$", t)
    return (m[1], m[2]) if m else ("Variant", "Variant")


def is_array(t):
    return t == "Array" or t.startswith("Array[")


def is_dict(t):
    return t.startswith("Dictionary")


def base(t):
    return "Array" if t.startswith("Array[") else "Dictionary" if t.startswith("Dictionary[") else t


class Method:
    def __init__(self, name, ret, params, required, static=False, vararg=False, virtual=False):
        self.name, self.ret, self.params, self.required = name, ret, params, required
        self.static, self.vararg, self.virtual = static, vararg, virtual


def method(m):
    a = m.get("arguments", [])
    r = m.get("return_type") or (m.get("return_value") or {}).get("type") or "void"
    return Method(m["name"], norm(r), [norm(x["type"]) for x in a], sum("default_value" not in x for x in a),
                  m.get("is_static", False), m.get("is_vararg", False), m.get("is_virtual", False))


class Api:
    def __init__(self, path):
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
        self.classes = {ALIAS.get(c["name"], c["name"]): c for c in d["classes"] if c["name"] != "Script"}
        self.classes["Object"]["methods"].append({"name": "free"})
        base_script = next(c for c in d["classes"] if c["name"] == "Script")
        script = self.classes["Script"]
        script["inherits"] = "Resource"
        for k in ("methods", "properties", "signals", "constants", "enums"):
            script[k] = script.get(k, []) + base_script.get(k, [])
        self.builtin = {ALIAS.get(c["name"], c["name"]): c for c in reversed(d["builtin_classes"])}
        self.singletons = {s["name"] for s in d["singletons"]}
        self.utility = {u["name"]: method(u) for u in d["utility_functions"]}
        self.constants = {}
        for e in d["global_enums"]:
            for v in e["values"]:
                self.constants[v["name"]] = v["value"]
        self.global_enums = {e["name"] for e in d["global_enums"]}
        self.cache = {}

    def is_class(self, n):
        return n in self.classes or n == "Script"

    def parent(self, n):
        return self.classes.get(n, {}).get("inherits") or None

    def chain(self, n):
        while n:
            yield n
            n = self.parent(n)

    def inherits(self, a, b):
        return b in self.chain(a)

    def find(self, cls, name):
        """-> (Art, Beschreibung) in der Klasse oder ihren Vorfahren."""
        key = (cls, name)
        if key not in self.cache:
            self.cache[key] = self._find(cls, name)
        return self.cache[key]

    def _find(self, cls, name):
        for c in self.chain(cls):
            d = self.classes.get(c)
            if d is None:
                continue
            for p in d.get("properties", []):
                if p["name"] == name:
                    return "prop", norm(p["type"]), c
            for m in d.get("methods", []):
                if m["name"] == name:
                    return "func", method(m), c
            for s in d.get("signals", []):
                if s["name"] == name:
                    return "signal", [norm(a["type"]) for a in s.get("arguments", [])], c
            for k in d.get("constants", []):
                if k["name"] == name:
                    return "const", "int", c
            for e in d.get("enums", []):
                if e["name"] == name:
                    return "enum", e, c
                for v in e["values"]:
                    if v["name"] == name:
                        return "const", "int", c
        return None

    def builtin_member(self, t, name):
        """Mitglied eines eingebauten Typs."""
        key = ("#" + t, name)
        if key not in self.cache:
            self.cache[key] = self._builtin(t, name)
        return self.cache[key]

    def _builtin(self, t, name):
        d = self.builtin.get(base(t))
        if d is None:
            return None
        for m in d.get("members") or []:
            if m["name"] == name:
                return "field", norm(m["type"])
        for m in d.get("methods") or []:
            if m["name"] == name:
                f = method(m)
                e = elem(t)
                if is_array(t) and e != "Variant":
                    if name in ("pop_front", "pop_back", "front", "back", "pick_random", "pop_at", "get", "min", "max"):
                        f = Method(name, e, f.params, f.required)
                    elif name in ("duplicate", "slice", "filter"):
                        f = Method(name, t, f.params, f.required)
                if is_dict(t) and name in ("keys", "values"):
                    k, v = dict_types(t)
                    e = k if name == "keys" else v
                    if e != "Variant":
                        f = Method(name, "Array", f.params, f.required)
                if name in ("duplicate",) and is_dict(t):
                    f = Method(name, t, f.params, f.required)
                return "func", f
        for c in d.get("constants") or []:
            if c["name"] == name:
                return "const", norm(c["type"])
        for e in d.get("enums") or []:
            for v in e["values"]:
                if v["name"] == name:
                    return "const", "int"
        return None

    def op(self, a, o, b):
        d = self.builtin.get(base(a))
        for x in (d or {}).get("operators", []):
            if x["name"] == o and norm(x.get("right_type", "")) == base(b):
                return norm(x["return_type"])
        return None
