"""Findet Ausdruecke, bei denen die Reihenfolge der Auswertung zaehlt.

GDScript wertet Argumente und Operanden von links nach rechts aus, C++ laesst die Reihenfolge offen.
Entscheidend ist das, sobald ein Teil etwas veraendert (Zufallszahl ziehen, Feld setzen, Liste ergaenzen)
und ein anderer Teil ebenfalls ruft oder liest. Welche Funktionen etwas veraendern, wird ueber alle
Aufrufe hinweg ermittelt; im Zweifel gilt eine Funktion als veraendernd.
"""
from gdparser import N

CHANGING_UTILITY = {"randf", "randi", "randf_range", "randi_range", "randfn", "randomize", "seed", "rand_from_seed", "push_error", "push_warning", "print"}


def children(x):
    for k, v in x.__dict__.items():
        if k in ("k", "line", "end", "comments", "path"):
            continue
        stack = [v]
        while stack:
            y = stack.pop()
            if isinstance(y, N):
                yield y
            elif isinstance(y, (list, tuple)):
                stack += y


def walk(x, into_lambda=False):
    yield x
    for y in children(x):
        if y.k != "lambda" or into_lambda:
            yield from walk(y, into_lambda)


class Order:
    def __init__(self, prog):
        self.functions = {}
        for c in prog.all_classes():
            for m in c.members.values():
                if m.kind == "func":
                    self.functions.setdefault(m.node.name, []).append(m.node)
        api = prog.api
        # Methodenname -> aendert irgendeine Klasse der Laufzeit damit etwas?
        self.engine = {}
        for group in (api.classes, api.builtin):
            for c in group.values():
                for m in c.get("methods", []):
                    self.engine[m["name"]] = self.engine.get(m["name"], False) or not m.get("is_const", False) and not m.get("is_static", False)
        self.changing = {name for name, nodes in self.functions.items() if any(self.writes(n) for n in nodes)}
        while True:
            more = {name for name, nodes in self.functions.items() if name not in self.changing
                    and any(self.calls_changing(y) for n in nodes for s in n.body for y in walk(s))}
            if not more:
                break
            self.changing |= more

    @staticmethod
    def writes(function):
        """Setzt die Funktion selbst etwas ausserhalb ihrer eigenen Namen?"""
        local = {y.name for s in function.body for y in walk(s) if y.k == "local"}
        for s in function.body:
            for y in walk(s):
                if y.k == "assign" and not (y.target.k == "name" and y.target.v in local | {p.name for p in function.params}):
                    return True
                if y.k == "await":
                    return True
        return False

    def calls_changing(self, x):
        if x.k != "call":
            return False
        if x.f.k == "name":
            name = x.f.v
            return name in self.changing or name in CHANGING_UTILITY or name not in self.functions and self.engine.get(name, False)
        if x.f.k == "attr":
            name = x.f.name
            if name in self.functions:
                return name in self.changing
            return self.engine.get(name, name not in ("new",))
        return True

    def changes(self, x):
        return any(self.calls_changing(y) for y in walk(x))

    @staticmethod
    def reads(x):
        """Haengt der Wert von etwas ab, das sich aendern kann?"""
        return any(y.k in ("call", "attr", "idx") or y.k == "name" and not y.v.isupper() for y in walk(x))

    def binding(self, parts):
        """Zwei Teile, die beide etwas veraendern. Alle Stellen, an denen einer veraendert und ein anderer nur liest, wurden
        am 27.12.2026 einzeln angesehen: dort beruehrt das Veraenderte nie das Gelesene. `matters` listet sie erneut auf."""
        return sum(self.changes(p) for p in parts) > 1

    def matters(self, parts):
        changing = [self.changes(p) for p in parts]
        return any(c and any(j != i and (changing[j] or self.reads(q)) for j, q in enumerate(parts)) for i, c in enumerate(changing))
