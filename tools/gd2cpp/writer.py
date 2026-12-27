"""Schreibt die C++-Dateien."""
import collections
import os
import re

from api import VALUES, dict_types, elem, is_array, is_dict
from model import Cls, E, cstr, safe
from translate import SUITE, Body, Unsupported, returns_value, slash


class Writer:
    def __init__(self, prog, out):
        self.prog, self.out = prog, out
        prog.writer = self
        self.demoted = set()
        self.code = {}        # Klasse -> Liste der Definitionen
        self.ctor = {}        # Klasse -> Rumpf des Konstruktors
        self.used = {}        # Quelldatei -> verwendete Quelldateien
        self.hdr = collections.defaultdict(set)

    # -- Typen und Konstanten -------------------------------------------------
    def body(self, cls, used=None, **kw):
        return Body(self.prog, cls, used if used is not None else self.used.setdefault(cls.unit, set()), **kw)

    def member_type(self, m):
        if m.type is not None:
            return m.type
        n = m.node
        b = self.body(m.cls, set())
        if m.kind == "var":
            if m.busy:
                return "Variant"
            m.busy = True
            if n.type == ":=":
                save = set(m.cls.unit.done_comments) if hasattr(m.cls.unit, "done_comments") else set()
                t = b.expr(n.value).t
                m.cls.unit.done_comments = save
                m.type = "Variant" if t in ("null", "void") or t.startswith(("meta:", "enum:")) else t
            else:
                m.type = b.type_of(n.type)
        elif m.kind == "func":
            if n.ret is not None:
                m.type = b.type_of(n.ret)
            else:
                r = self.engine_virtual(m)
                m.type = r.ret if r else "Variant" if returns_value(n.body) else "void"
        return m.type

    def engine_virtual(self, m):
        if m.static or not m.node.name.startswith("_") or m.node.name == "_init":
            return None
        r = self.prog.api.find(self.prog.engine_base(m.cls), m.node.name)
        return r[1] if r and r[0] == "func" and r[1].virtual else None

    def param_types(self, m):
        if hasattr(m, "params"):
            return m.params
        v = self.engine_virtual(m)
        b = self.body(m.cls, set())
        out = []
        for i, p in enumerate(m.node.params):
            if v and i < len(v.params):
                out.append(v.params[i])
            elif p.type == ":=":
                t = b.expr(p.default).t
                out.append("Variant" if t == "null" else t)
            else:
                out.append(b.type_of(p.type))
        m.params = out
        return out

    def ensure_const(self, m):
        if m.form is not None:
            return
        if m.busy:
            self.prog.problems.append(f"Konstante im Kreis: {m.cls.cpp}.{m.node.name}")
            m.form, m.type, m.expr = "constexpr", "int", E("0", "int"); return
        m.busy = True
        m.used = set()
        b = self.body(m.cls, m.used, static=True)
        b.typed_literals = True
        n = m.node
        if m.kind == "enumval":
            self.enum_values(m.cls, m.enum, b)
            m.busy = False
            return
        t = None if n.type in (None, ":=") else b.type_of(n.type)
        if n.value is None:
            raise Unsupported("Konstante ohne Wert")
        e = b.expr(n.value, t)
        if e.t.startswith("meta:") and t is None:
            m.type, m.form, m.expr = e.t, "meta", e
            return
        if e.t.startswith("enum:"):
            e = b.coerce(e, "Variant")
        t = t or ("Variant" if e.t == "null" else e.t)
        e = b.coerce(e, t)
        m.type, m.expr = t, e
        if e.cx and (t in ("int", "float", "bool") or t in VALUES) and m not in self.demoted:
            m.form = "constexpr"
        elif t == "String" and re.fullmatch(r'("(\\.|[^"\\])*" ?)+_s', e.c):
            m.form = "string"
        else:
            m.form = "accessor"
        m.busy = False

    def enum_values(self, cls, enum, b):
        """Werte einer Aufzaehlung als Liste (Name, Code)."""
        if hasattr(enum, "codes"):
            return enum.codes
        enum.codes, last = [], None
        for name, v, line in enum.values:
            if v is not None:
                c = b.expr(v).c
            elif last is None:
                c = "0"
            elif re.fullmatch(r"-?\d+", last):
                c = str(int(last) + 1)
            else:
                c = f"{enum.codes[-1][0]} + 1"
            enum.codes.append((safe(name), c)); last = c
            if enum.name is None:
                m = cls.members[name]
                m.form, m.type, m.expr = "constexpr", "int", E(c, "int", cx=True)
                m.used = getattr(m, "used", set()) or set(b.used)
        return enum.codes

    def consts(self):
        """Uebersetzt alle Konstanten; bricht Kreise zwischen den Kopfdateien auf."""
        while True:
            for u in self.prog.units:
                u.done_comments = set()
            for c in self.prog.all_classes():
                for m in c.members.values():
                    if m.kind in ("const", "enumval"):
                        m.form = None; m.busy = False
                        if m.kind == "enumval" and hasattr(m.enum, "codes"):
                            del m.enum.codes
            edges = collections.defaultdict(set)
            for c in self.prog.all_classes():
                if c.base_cls and c.base_cls.unit is not c.unit:
                    edges[c.unit].add(c.base_cls.unit)
            crossing = []
            for c in self.prog.all_classes():
                for m in c.members.values():
                    if m.kind in ("const", "enumval"):
                        self.ensure_const(m)
                        if m.form == "constexpr":
                            for x in m.used - {c.unit, "autoload"}:
                                crossing.append((m, c.unit, x))
            new = 0
            for m, a, b in crossing:
                if self.reaches(edges, b, a):
                    self.demoted.add(m); new += 1
                else:
                    edges[a].add(b)
            if not new:
                return

    @staticmethod
    def reaches(edges, a, b):
        seen, stack = set(), [a]
        while stack:
            x = stack.pop()
            if x is b:
                return True
            if x not in seen:
                seen.add(x); stack += edges[x]
        return False

    # -- Funktionen -----------------------------------------------------------
    def type_units(self, cls, t, acc):
        """Kopfdateien, die eine Typangabe braucht (innere Klassen fremder Dateien), sonst Vorabmeldung."""
        if is_array(t) and t != "Array":
            return self.type_units(cls, elem(t), acc)
        c = self.prog.classes.get(t)
        if not c or c.unit is cls.unit:
            return
        if c.outer:
            acc.add(c.unit)
        else:
            self.forward[cls.unit].add(c.name)

    def signature(self, m, names=True, defaults=True):
        b = self.body(m.cls, set(), static=True)
        out = []
        for p, t in zip(m.node.params, self.param_types(m)):
            self.type_units(m.cls, t, self.hdr[m.cls.unit])
            s = f"{b.cpp(t)} {safe(p.name)}"
            if defaults and p.default is not None:
                e = b.coerce(b.expr(p.default, t), t)
                s += f" = {e.c}"
                self.hdr[m.cls.unit] |= b.used - {m.cls.unit, "autoload"}
            out.append(s)
        return ", ".join(out)

    def ret_type(self, m, asynchronous):
        b = self.body(m.cls, set())
        t = self.member_type(m)
        self.type_units(m.cls, t, self.hdr[m.cls.unit])
        return f"Task<{b.cpp(t)}>" if asynchronous else b.cpp(t)

    def function(self, m):
        """-> Definition fuer die .cpp-Datei."""
        c, n = m.cls, m.node
        b = self.body(c, static=m.static)
        b.func, b.is_async, b.ret = m, m.is_async or getattr(m, "wrapped", False), self.member_type(m)
        ps = self.param_types(m)
        scope = {p.name: (safe(p.name), t) for p, t in zip(n.params, ps)}
        b.prepare_comments(n.line, n.end)
        head = b.head_tail(n.line)
        code = b.block(n.body, scope)
        b.flush(n.end + 1, rest := [])
        if n.name == "_init" and c.base_cls and not calls_super(n.body):
            x = b.find_member(c.base_cls, "_init")
            if x is not None and not any(p.default is None for p in x.node.params):
                code = f"{x.cls.cpp}::_init();\n" + code
        name = m.cpp + ("_async" if getattr(m, "wrapped", False) else "")
        ret = self.ret_type(m, b.is_async)
        sig = self.signature(m, defaults=False)
        if b.is_async and "co_" not in code:
            code += "co_return;\n"
        return f"{ret} {c.cpp}::{name}({sig}) {{{head}\n{code}" + "".join(x + "\n" for x in rest) + "}\n"

    def accessor(self, m, a, which):
        """get:/set:-Block einer Eigenschaft."""
        c = m.cls; t = self.member_type(m)
        b = self.body(c, accessor_of=(m, which), static=m.static)
        ct = b.cpp(t)
        b.prepare_comments(a.line, a.body[-1].end if a.body else a.line)
        if which == "get":
            b.ret = t
            return f"{ct} {c.cpp}::{m.get}() {{\n{b.block(a.body)}}}\n"
        p = a.params[0].name
        return f"void {c.cpp}::{m.set}({ct} {safe(p)}) {{\n{b.block(a.body, {p: (safe(p), t)})}}}\n"

    def translate_class(self, c):
        defs, ctor, ready = [], [], []
        for m in c.members.values():
            n = m.node
            self.lead(c, m)
            try:
                if m.kind == "func":
                    m.wrapped = False
                    if m.is_async and self.engine_virtual(m):
                        m.wrapped, m.is_async = True, False
                    defs.append(m.doc + self.function(m))
                    if m.wrapped:
                        defs.append(f"void {c.cpp}::{m.cpp}({self.signature(m, defaults=False)}) {{ {m.cpp}_async({', '.join(safe(p.name) for p in n.params)}); }}\n")
                elif m.kind == "var":
                    self.variable(c, m, defs, ctor, ready)
                elif m.kind == "const" and m.form == "accessor":
                    b = self.body(c, set())
                    self.used.setdefault(c.unit, set()).update(m.used)
                    t = b.cpp(m.type)
                    defs.append(f"const {t}& {c.cpp}::{m.cpp}() {{\nstatic const {t} value = {m.expr.c};\nreturn value;\n}}\n")
                elif m.kind == "const":
                    self.used.setdefault(c.unit, set()).update(m.used)
            except Unsupported as e:
                self.prog.problems.append(f"{c.unit.rel}:{n.line}: {e}")
        self.code[c], self.ctor[c] = defs, ctor
        c.ready = ready

    def variable(self, c, m, defs, ctor, ready):
        n = m.node; t = self.member_type(m)
        used = set()
        b = self.body(c, used, static=m.static)
        ct = b.cpp(t)
        self.type_units(c, t, self.hdr[c.unit])
        m.init = {"int": "0", "float": "0.0", "bool": "false"}.get(t)
        onready = any(a[0] == "onready" for a in n.ann)
        e = b.coerce(b.expr(n.value, t), t) if n.value is not None else None
        if m.static:
            code = e.c if e else m.init or f"{ct}()"
            defs.append(f"{ct}& {c.cpp}::{m.cpp}() {{\nstatic {ct} value = {code};\nreturn value;\n}}\n")
        elif e is not None and onready:
            ready.append(f"{m.cpp} = {e.c};")
        elif e is not None and e.c not in (f"{ct}()", "nullptr", "Variant()"):
            literal = e.cx or re.fullmatch(r'"(\\.|[^"\\])*"_s', e.c)
            if literal and not used - {c.unit}:
                m.init = e.c if not e.c.startswith('""') else None
            else:
                ctor.append(f"{m.cpp} = {e.c};")
        self.used.setdefault(c.unit, set()).update(used)
        for a, w in ((n.getter, "get"), (n.setter, "set")):
            if a is not None and not isinstance(a, str):
                defs.append(self.accessor(m, a, w))

    def lead(self, c, m):
        """Kommentare direkt vor einem Mitglied."""
        cm, done = c.unit.node.comments, c.unit.done_comments
        first = getattr(m.node, "line", 0)
        l, got = first - 1, []
        src = c.unit.lines
        while l > 0 and (l in cm and cm[l][1] or src[l - 1].strip().startswith("@")):
            if l in cm and cm[l][1] and l not in done:
                got.append(l)
            l -= 1
        # abgesetzte Kommentarbloecke darueber gehoeren ebenfalls hierher
        lo = c.last_line
        extra = [k for k in cm if lo < k <= l and k not in done and cm[k][1]]
        for k in got + extra:
            done.add(k)
        text = [slash(cm[k][0]) for k in sorted(got)]
        far = [slash(cm[k][0]) for k in sorted(extra)]
        if far and m is next(iter(c.members.values())) and not c.outer:
            c.doc = far; far = []
        m.doc = "".join(x + "\n" for x in far) + ("\n" if far else "") + "".join(x + "\n" for x in text)
        m.tail = ""
        if m.kind != "func" and first in cm and not cm[first][1] and first not in done:
            done.add(first); m.tail = " " + slash(cm[first][0])
        c.last_line = max(c.last_line, m.node.end)

    # -- Dateien --------------------------------------------------------------
    def declare_class(self, c):
        """Klassendeklaration (fuer Kopfdatei oder Testdatei)."""
        prog = self.prog
        b = self.body(c, set())
        out = [x + "\n" for x in getattr(c, "doc", [])]
        out.append(f"class {c.name} : public {c.base} {{\n    DDD_CLASS({c.cpp}, {c.base})\npublic:\n")
        enums, consts, sigs, vars_, funcs = [], [], [], [], []
        seen = set()
        for m in c.members.values():
            if m.kind == "enum":
                codes = self.enum_values(c, m.node, b)
                s = m.doc + f"struct {m.cpp} {{{m.tail}\n"
                for (name, code), (_, _, line) in zip(codes, m.node.values):
                    cm = c.unit.node.comments
                    lead = []
                    k = line - 1
                    while k in cm and cm[k][1] and k not in c.unit.done_comments:
                        lead.insert(0, slash(cm[k][0]) + "\n"); c.unit.done_comments.add(k); k -= 1
                    t = " " + slash(cm[line][0]) if line in cm and line not in c.unit.done_comments else ""
                    c.unit.done_comments.add(line)
                    s += "".join(lead) + f"static constexpr Int {name} = {code};{t}\n"
                if f"{c.cpp}::{m.cpp}" in self.enum_dicts:
                    s += "static const Dictionary& dictionary();\n"
                consts.append((m, s + "};\n"))
            elif m.kind in ("const", "enumval"):
                if m.form == "meta":
                    continue
                t = b.cpp(m.type)
                self.type_units(c, m.type, self.hdr[c.unit])
                if m.form == "constexpr":
                    self.hdr[c.unit] |= m.used - {c.unit, "autoload"}
                    s = f"static constexpr {t} {m.cpp} = {m.expr.c};"
                elif m.form == "string":
                    s = f"inline static const String {m.cpp} = {m.expr.c};"
                else:
                    s = f"static const {t}& {m.cpp}();"
                consts.append((m, m.doc + s + m.tail + "\n"))
            elif m.kind == "signal":
                sigs.append(m.doc + f"Signal {m.cpp}{{this, {cstr(m.node.name)}_s}};{m.tail or ' // ' + ', '.join(p.name for p in m.node.params) if m.node.params else m.tail}\n")
            elif m.kind == "var":
                t = b.cpp(self.member_type(m))
                if m.static:
                    vars_.append(m.doc + f"static {t}& {m.cpp}();{m.tail}\n")
                else:
                    vars_.append(m.doc + f"{t} {m.cpp}{' = ' + m.init if m.init else ''};{m.tail}\n")
                st = "static " if m.static else ""
                if m.node.getter is not None and not isinstance(m.node.getter, str):
                    funcs.append(f"{st}{t} {m.get}();\n")
                if m.node.setter is not None and not isinstance(m.node.setter, str):
                    funcs.append(f"{st}void {m.set}({t} value);\n")
            elif m.kind == "func":
                v = self.engine_virtual(m) or (b.is_suite() and m.node.name in ("suite_name", "suite_setup", "setup", "teardown", "suite_teardown"))
                pre = "static " if m.static else "virtual " if m.virtual and not (v or m.override) else ""
                post = " override" if (v or m.override) and not m.static else ""
                funcs.append(f"{pre}{self.ret_type(m, m.is_async)} {m.cpp}({self.signature(m)}){post};\n")
                if m.wrapped:
                    funcs.append(f"Task<void> {m.cpp}_async({self.signature(m, defaults=False)});\n")
        names = {m.cpp: (m, s) for m, s in consts}
        def put(m, s):
            if m in seen:
                return
            seen.add(m)
            if m.kind == "enum" or m.form == "constexpr":
                text = s if m.kind == "enum" else m.expr.c
                for w in re.findall(r"(?<![:\w.])([A-Za-z_]\w*)", re.sub(r"//.*", "", text)):
                    if w in names and names[w][0] is not m:
                        put(*names[w])
            out.append(s)
        for m, s in consts:
            put(m, s)
        if consts:
            out.append("\n")
        for i in c.inner.values():
            out += [self.declare_class(i), "\n"]
        out += sigs + (["\n"] if sigs else []) + vars_ + (["\n"] if vars_ else [])
        if self.ctor[c]:
            out.append(f"{c.name}();\n")
        if c.ready:
            out.append("void _onready() override;\n")
        out += funcs
        out.append("};\n")
        return "".join(out)

    def define_class(self, c):
        out = []
        for m in c.members.values():
            if m.kind == "enum" and f"{c.cpp}::{m.cpp}" in self.enum_dicts:
                vals = ", ".join(f"{{{cstr(v[0])}_s, {safe(v[0])}}}" for v in m.node.values)
                out.append(f"const Dictionary& {c.cpp}::{m.cpp}::dictionary() {{\nstatic const Dictionary value = dict({{{vals}}});\nreturn value;\n}}\n")
        if self.ctor[c]:
            out.append(f"{c.cpp}::{c.name}() {{\n" + "\n".join(self.ctor[c]) + "\n}\n")
        if c.ready:
            out.append(f"void {c.cpp}::_onready() {{\n{c.base}::_onready();\n" + "\n".join(c.ready) + "\n}\n")
        out += self.code[c]
        out.append(self.binding(c))
        for i in c.inner.values():
            out += self.define_class(i)
        return out

    def binding(self, c):
        """Zugriff ueber Namen: Szenendateien, `get`/`set`/`call`, Testlisten."""
        b = self.body(c, set(), static=True); lines = []
        b.outside = True
        suite = b.is_suite()
        for m in c.members.values():
            name = m.node.name
            if m.kind == "func" and suite and name.startswith("test_"):
                lines.append(f"c.test({cstr(name)}, &{c.cpp}::{m.cpp});"); continue
            if m.kind == "enum":
                if f"{c.cpp}::{m.cpp}" in self.enum_dicts:
                    lines.append(f"c.constant({cstr(name)}, [] {{ return Variant({c.cpp}::{m.cpp}::dictionary()); }});")
                continue
            exported = m.kind == "var" and any(a[0].startswith("export") for a in m.node.ann)
            if suite or not (exported or name in self.prog.dynamic or name.startswith("MSG_")):
                continue
            if m.kind == "var" and not m.static:
                if m.get or m.set:
                    g = f"[](Object* o) {{ return Variant(static_cast<{c.cpp}*>(o)->{m.get + '()' if m.get else m.cpp}); }}"
                    b2 = b.coerce(E("v", "Variant"), m.type).c
                    s = f"[](Object* o, const Variant& v) {{ static_cast<{c.cpp}*>(o)->{f'{m.set}({b2})' if m.set else f'{m.cpp} = {b2}'}; }}"
                    lines.append(f"c.property({cstr(name)}, {g}, {s});")
                else:
                    lines.append(f"c.field({cstr(name)}, &{c.cpp}::{m.cpp});")
            elif m.kind == "func" and name != "_init" and not self.engine_virtual(m):
                ds = [b.coerce(b.expr(p.default, t), t).c for p, t in zip(m.node.params, self.param_types(m)) if p.default is not None]
                d = f", [] {{ return array({{{', '.join(ds)}}}); }}" if ds else ""
                lines.append(f"c.method({cstr(name)}, &{c.cpp}::{m.cpp}{d});")
            elif m.kind == "signal":
                lines.append(f"c.field({cstr(name)}, &{c.cpp}::{m.cpp});")
            elif m.kind in ("const", "enumval") and m.form != "meta":
                lines.append(f"c.constant({cstr(name)}, [] {{ return Variant({c.cpp}::{m.cpp}{'()' if m.form == 'accessor' else ''}); }});")
        self.used.setdefault(c.unit, set()).update(b.used)
        path = "res://" + c.unit.rel if not c.outer else ""
        ident = c.cpp.replace("::", "_")
        text = "\n".join(lines)
        return f"static const ClassBinder<{c.cpp}> binder_{ident}({cstr(c.cpp)}, {cstr(path)}, [](ClassInfo&{' c' if lines else ''}) {{\n{text}\n}});\n"

    @staticmethod
    def target(u):
        return "src/game/" + u.rel[len("scripts/"):-3] if not u.is_test else u.rel[:-3]

    def include(self, u):
        return f'#include "{self.target(u)[len("src/"):]}.h"'

    def write(self, path, text):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

    def run(self):
        p = self.prog
        self.forward = collections.defaultdict(set)
        for u in p.units:
            u.lines = open(u.path, encoding="utf-8-sig").read().replace("\r\n", "\n").split("\n")
        # Ueberschreibungen: ist eine Fassung nebenlaeufig, sind es alle
        for _ in range(3):
            for c in p.all_classes():
                for m in c.members.values():
                    if m.kind == "func" and m.override:
                        b = c.base_cls
                        while b:
                            x = b.members.get(m.node.name)
                            if x and x.kind == "func" and x.is_async != m.is_async:
                                x.is_async = m.is_async = True
                            b = b.base_cls
        self.consts()
        for c in p.all_classes():
            c.last_line = c.node.line if c.outer else 0
            for m in c.members.values():
                if m.kind == "func" and m.is_async and self.engine_virtual(m):
                    m.wrapped = True
        for c in p.all_classes():
            for m in c.members.values():
                if m.kind == "func" and getattr(m, "wrapped", False):
                    m.is_async = True
        for c in p.all_classes():
            self.translate_class(c)
        bindings = " ".join("\n".join(d) for d in self.code.values()) + " ".join("\n".join(d) for d in self.ctor.values())
        bindings += " ".join(m.expr.c for c in p.all_classes() for m in c.members.values() if m.expr)
        self.enum_dicts = set(re.findall(r"((?:\w+::)+\w+)::dictionary\(\)", bindings))
        for c in p.all_classes():
            for m in c.members.values():
                if m.kind == "enum":
                    if re.search(rf"(?<![\w:]){m.cpp}::dictionary\(\)", "\n".join(self.code[c]) + "\n".join(self.ctor[c])) or m.node.name in self.prog.dynamic:
                        self.enum_dicts.add(f"{c.cpp}::{m.cpp}")
        for u in p.units:
            self.unit(u)
        self.autoloads()

    def unit(self, u):
        c = u.cls
        definition = "\n".join(self.define_class(c))
        decl = self.declare_class(c)
        hdr = set(self.hdr[u])
        if c.base_cls:
            hdr.add(c.base_cls.unit)
        for i in c.inner.values():
            if i.base_cls and i.base_cls.unit is not u:
                hdr.add(i.base_cls.unit)
        hdr -= {u, "autoload"}
        used = self.used.get(u, set())
        auto = "autoload" in used
        used = {x for x in used if x != "autoload"} - {u}
        fwd = "".join(f"class {n};\n" for n in sorted(self.forward[u]))
        inc = lambda s: "".join(self.include(x) + "\n" for x in sorted(s, key=lambda x: x.rel))
        origin = f"// Uebersetzt aus {u.rel}\n"
        if u.is_test:
            text = origin + '#include "tests/suite.h"\n\n' + inc(hdr | used) + ('#include "game/autoloads.h"\n' if auto else "")
            self.write(f"{self.out}/{self.target(u)}.cpp", text + f"\nnamespace ddd {{\n\n{decl}\n{definition}\n}} // namespace ddd\n")
            return
        self.write(f"{self.out}/{self.target(u)}.h", origin + '#pragma once\n\n#include "engine/engine.h"\n' + inc(hdr) + f"\nnamespace ddd {{\n\n{fwd}\n{decl}\n}} // namespace ddd\n")
        self.write(f"{self.out}/{self.target(u)}.cpp", self.include(u) + "\n\n" + inc(used - hdr) + ('#include "game/autoloads.h"\n' if auto else "")
                   + f"\nnamespace ddd {{\n\n{definition}\n}} // namespace ddd\n")

    def autoloads(self):
        a = self.prog.autoload
        inc = "".join(self.include(c.unit) + "\n" for c in a.values())
        self.write(f"{self.out}/src/game/autoloads.h", "// Dienste, die waehrend des ganzen Programms bestehen.\n#pragma once\n\n" + inc + "\nnamespace ddd {\n\n"
                   + "".join(f"Ref<{c.cpp}>& {n}();\n" for n, c in a.items()) + "\n// Legt die Dienste an und haengt sie in den Szenenbaum.\nvoid install_autoloads();\n\n} // namespace ddd\n")
        text = '#include "game/autoloads.h"\n\nnamespace ddd {\n\n'
        for n, c in a.items():
            text += f"Ref<{c.cpp}>& {n}() {{\nstatic Ref<{c.cpp}> value;\nreturn value;\n}}\n\n"
        text += "void install_autoloads() {\nRef<Window> root = main_tree()->root;\n"
        for n, c in a.items():
            text += f"{n}() = make<{c.cpp}>();\n{n}()->name = {cstr(n)}_s;\n"
        for n in a:
            text += f"root->add_child({n}());\n"
        self.write(f"{self.out}/src/game/autoloads.cpp", text + "}\n\n} // namespace ddd\n")


def calls_super(body):
    from gdparser import N
    stack = list(body)
    while stack:
        x = stack.pop()
        if isinstance(x, N):
            if x.k == "call" and x.f.k == "super":
                return True
            stack += [v for k, v in x.__dict__.items() if k not in ("k", "line", "end")]
        elif isinstance(x, (list, tuple)):
            stack += x
    return False
