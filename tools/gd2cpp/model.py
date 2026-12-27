"""Klassen und Mitglieder des zu uebersetzenden Programms."""
import collections
import glob
import os
import re

from gdparser import N, parse
from order import Order

CPP_WORDS = set("""alignas alignof and_eq asm auto bitand bitor bool case catch char class compl const constexpr const_cast decltype default delete do double
dynamic_cast else enum explicit export extern false float for friend goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq
private protected public register reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch template this thread_local
throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while xor xor_eq
stdin stdout stderr errno near far small assert NULL EOF OVERFLOW UNDERFLOW DOMAIN concept co_await co_return co_yield Int Ref""".split())
TYPED_UTIL = {"abs": ("absi", "absf"), "min": ("mini", "minf"), "max": ("maxi", "maxf"), "clamp": ("clampi", "clampf"), "sign": ("signi", "signf"),
              "floor": ("floorf", "floorf"), "ceil": ("ceilf", "ceilf"), "round": ("roundf", "roundf"), "lerp": ("lerpf", "lerpf"),
              "snapped": ("snappedi", "snappedf"), "wrap": ("wrapi", "wrapf")}
UTIL_NAME = {"typeof": "typeof_", "floor": "floorf", "ceil": "ceilf", "round": "roundf", "char": "chr", "assert": "check", "pow": "powf", "sqrt": "sqrtf", "sin": "sinf",
             "cos": "cosf", "exp": "expf", "log": "logf", "tan": "tanf", "atan2": "atan2f", "fmod": "fmodf"}
P_ATOM, P_UN, P_MUL, P_ADD, P_SH, P_REL, P_EQ, P_AND, P_XOR, P_OR, P_LAND, P_LOR, P_TERN = 16, 15, 13, 12, 11, 9, 8, 7, 6, 5, 4, 3, 2
PREC = {"*": P_MUL, "/": P_MUL, "%": P_MUL, "+": P_ADD, "-": P_ADD, "<<": P_SH, ">>": P_SH, "<": P_REL, ">": P_REL, "<=": P_REL, ">=": P_REL,
        "==": P_EQ, "!=": P_EQ, "&": P_AND, "^": P_XOR, "|": P_OR, "and": P_LAND, "or": P_LOR}


class E:
    """Uebersetzter Ausdruck: Code, Typ, Bindung; lv = beschreibbarer Speicherplatz, cx = zur Uebersetzungszeit fest."""
    __slots__ = ("c", "t", "p", "lv", "cx", "simple")

    def __init__(self, c, t, p=P_ATOM, lv=False, cx=False, simple=False):
        self.c, self.t, self.p, self.lv, self.cx, self.simple = c, t, p, lv, cx, simple

    def at(self, p):
        return self.c if self.p >= p else f"({self.c})"


class Member:
    def __init__(self, kind, node, cls):
        self.kind, self.node, self.cls = kind, node, cls
        self.static = getattr(node, "static", False)
        self.type = None
        self.cpp = safe(node.name) if getattr(node, "name", None) else None
        self.expr = None      # const: uebersetzter Wert
        self.form = None      # const: constexpr | string | accessor | meta
        self.busy = False
        self.is_async = False
        self.virtual = False
        self.override = False
        self.get = self.set = None


class Cls:
    def __init__(self, name, node, unit, outer=None):
        self.name, self.node, self.unit, self.outer = name, node, unit, outer
        self.cpp = f"{outer.cpp}::{name}" if outer else name
        self.members = collections.OrderedDict()
        self.inner = {}
        self.base = None
        self.base_cls = None
        self.subs = []


class Unit:
    """Eine Quelldatei."""
    def __init__(self, path, rel):
        self.path, self.rel = path, rel
        self.is_test = rel.startswith("tests/")
        self.cls = None
        self.node = None
        self.used = set()


def safe(n):
    return n + "_" if n in CPP_WORDS else n


def pascal(s):
    return "".join(x[:1].upper() + x[1:] for x in s.split("_"))


def cstr(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\r":
            out.append("\\r")
        elif o < 32 or o == 127:
            out.append(f"\\{o:03o}")
        else:
            out.append(ch)
    r = "".join(out)
    if len(r.encode("utf-8")) > 15000:
        parts, cur = [], ""
        for tok in re.findall(r"\\[0-7]{3}|\\.|[^\\]", r):
            cur += tok
            if len(cur) > 5000:
                parts.append(cur); cur = ""
        parts.append(cur)
        return " ".join(f'"{x}"' for x in parts)
    return f'"{r}"'


class Program:
    def __init__(self, root, api):
        self.root, self.api = root.replace("\\", "/"), api
        self.classes, self.by_path, self.units = {}, {}, []
        self.autoload = {}
        self.dynamic = set()
        self.report = collections.Counter()
        self.engine_use = collections.Counter()
        self.problems = []

    def load(self):
        files = sorted(glob.glob(self.root + "/scripts/**/*.gd", recursive=True)) + sorted(glob.glob(self.root + "/tests/*.gd"))
        for f in files:
            f = f.replace("\\", "/")
            u = Unit(f, f[len(self.root) + 1:]); u.node = parse(f); self.units.append(u)
            name = u.node.name or pascal(os.path.basename(f)[:-3])
            assert name not in self.classes, name
            u.cls = Cls(name, u.node, u)
            self.classes[name] = u.cls
            self.by_path["res://" + u.rel] = u.cls
            self.declare(u.cls)
        for m in re.finditer(r'^(\w+)="\*?res://(\S+)"', open(self.root + "/project.godot", encoding="utf-8").read(), re.M):
            if "res://" + m[2] in self.by_path:
                self.autoload[m[1]] = self.by_path["res://" + m[2]]
        for c in self.all_classes():
            self.resolve_base(c)
        for c in self.all_classes():
            self.mark_overrides(c)
        self.collect_names()
        self.order = Order(self)

    def all_classes(self):
        for u in self.units:
            stack = [u.cls]
            while stack:
                c = stack.pop(); yield c; stack += c.inner.values()

    def declare(self, c):
        for m in c.node.members:
            if m.k == "class":
                i = Cls(m.name, m, c.unit, c); c.inner[m.name] = i; self.classes[i.cpp] = i; self.declare(i); continue
            if m.k == "enum" and m.name is None:
                for vn, v, l in m.values:
                    x = Member("enumval", N("const", l, name=vn, value=v, type="int"), c); x.enum = m; c.members[vn] = x
                continue
            c.members[m.name] = Member({"var": "var", "const": "const", "func": "func", "signal": "signal", "enum": "enum"}[m.k], m, c)
        for m in list(c.members.values()):
            if m.kind == "var" and (m.node.getter or m.node.setter):
                m.get = self.accessor_name(c, m.node.getter, "get_" + m.node.name)
                m.set = self.accessor_name(c, m.node.setter, "set_" + m.node.name)

    @staticmethod
    def accessor_name(c, a, name):
        if a is None:
            return None
        if isinstance(a, str):
            return safe(a)
        return name if name not in c.members else name + "_value"

    def resolve_base(self, c):
        e = c.node.extends or "RefCounted"
        if e.startswith("res://"):
            b = self.by_path[e]
        else:
            b = self.lookup_class(c, e)
        if b:
            c.base_cls = b; c.base = b.cpp; b.subs.append(c)
        else:
            if not self.api.is_class(e) and e != "McpTestSuite":
                raise Exception(f"Basisklasse {e} von {c.name} unbekannt")
            c.base = e

    def lookup_class(self, c, name):
        parts = name.split(".")
        s = c; r = None
        while s:
            b = s
            while b:
                if parts[0] in b.inner:
                    r = b.inner[parts[0]]; break
                m = b.members.get(parts[0])
                if m and m.kind == "const" and m.node.value.k == "preload" and m.node.value.args[0].v.endswith(".gd"):
                    r = self.by_path[m.node.value.args[0].v]; break
                b = b.base_cls
            if r:
                break
            s = s.outer
        r = r or self.classes.get(parts[0])
        for p in parts[1:]:
            r = r and r.inner.get(p)
        return r

    def mark_overrides(self, c):
        for m in c.members.values():
            if m.kind != "func":
                continue
            m.is_async = has_await(m.node.body)
        for m in c.members.values():
            if m.kind == "func" and not m.static and m.node.name != "_init":
                b = c.base_cls
                while b:
                    x = b.members.get(m.node.name)
                    if x and x.kind == "func":
                        x.virtual = True; m.override = True
                    b = b.base_cls

    def collect_names(self):
        """Namen, auf die zur Laufzeit ueber Zeichenketten zugegriffen werden kann."""
        for u in self.units:
            stack = [u.node]
            while stack:
                x = stack.pop()
                if isinstance(x, N):
                    if x.k == "str" and re.fullmatch(r"[A-Za-z_]\w*", x.v):
                        self.dynamic.add(x.v)
                    stack += [v for k, v in x.__dict__.items() if k not in ("comments", "path")]
                elif isinstance(x, (list, tuple)):
                    stack += x
        for f in glob.glob(self.root + "/tools/port_probe/*.gd"):
            src = open(f, encoding="utf-8").read()
            self.dynamic |= set(re.findall(r'"(\w+)"', src))

    def engine_base(self, c):
        while c.base_cls:
            c = c.base_cls
        return c.base if c.base != "McpTestSuite" else "RefCounted"

    def inherits(self, a, b):
        if a == b:
            return True
        c = self.classes.get(a)
        while c:
            if c.cpp == b or c.base == b:
                return True
            if not c.base_cls:
                return self.api.inherits(self.engine_base(c), b)
            c = c.base_cls
        return self.api.inherits(a, b)

    def is_obj(self, t):
        return t in self.classes or self.api.is_class(t) or t == "McpTestSuite"


def has_await(body):
    stack = list(body)
    while stack:
        x = stack.pop()
        if isinstance(x, N):
            if x.k == "await":
                return True
            if x.k == "lambda":
                continue
            stack += [v for k, v in x.__dict__.items() if k not in ("k", "line", "end")]
        elif isinstance(x, (list, tuple)):
            stack += x
    return False
