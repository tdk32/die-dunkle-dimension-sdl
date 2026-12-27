"""Uebersetzt Ausdruecke und Anweisungen einer Funktion."""
import re

from api import ACCESSOR, ALIAS, BUILTIN, PACKED, VALUES, base, dict_types, elem, is_array, is_dict
from gdparser import N
from model import (E, P_ADD, P_ATOM, P_EQ, P_LAND, P_LOR, P_MUL, P_REL, P_SH, P_TERN, P_UN, PREC, TYPED_UTIL, UTIL_NAME, cstr, has_await, safe)


class Unsupported(Exception):
    pass


class Body:
    """Uebersetzt im Zusammenhang einer Klasse und Funktion."""

    def __init__(self, prog, cls, used, static=False, accessor_of=None):
        self.prog, self.api, self.cls, self.used = prog, prog.api, cls, used
        self.static, self.accessor_of = static, accessor_of
        self.locals = [{}]
        self.facts = []
        self.ret = "void"
        self.is_async = False
        self.func = None
        self.comments = cls.unit.node.comments
        self.done = cls.unit.__dict__.setdefault("done_comments", set())
        self.counter = 0
        self.typed_literals = False
        self.lambda_depth = 0
        self.order_depth = 0
        self.outside = False  # Code steht ausserhalb der Klasse: Namen voll ausschreiben

    # -- Hilfen ---------------------------------------------------------------
    def fail(self, n, text):
        self.prog.problems.append(f"{self.cls.unit.rel}:{n.line}: {text}")

    def use(self, t):
        """Merkt sich, dass die Klasse vollstaendig bekannt sein muss."""
        c = self.prog.classes.get(t)
        if c:
            self.used.add(c.unit)

    def type_of(self, a):
        """GDScript-Typangabe -> innerer Typ."""
        if a is None:
            return "Variant"
        if isinstance(a, tuple):
            if a[0] == "Array":
                return f"Array[{self.type_of(a[1])}]"
            return f"Dictionary[{self.type_of(a[1])}, {self.type_of(a[2])}]"
        a = ALIAS.get(a, a)
        if a in BUILTIN:
            return a
        c = self.prog.lookup_class(self.cls, a)
        if c:
            return c.cpp
        if self.api.is_class(a) or a == "McpTestSuite":
            return a
        if a in self.api.global_enums:
            return "int"
        parts = a.split(".")
        s = self.cls
        while s:
            b = s
            while b:
                m = b.members.get(parts[0])
                if m and m.kind == "enum":
                    return "int"
                if m and m.kind == "const" and len(parts) > 1:
                    return "int"
                b = b.base_cls
            s = s.outer
        if len(parts) > 1:
            c = self.prog.lookup_class(self.cls, ".".join(parts[:-1]))
            if c or self.api.is_class(parts[0]) or parts[0] in self.api.builtin:
                return "int"
        if self.api.find(self.prog.engine_base(self.cls), a):
            return "int"
        raise Unsupported(f"Typ {a}")

    def cpp(self, t):
        if t in ("Variant", "null"):
            return "Variant"
        if t == "int":
            return "Int"
        if t == "float":
            return "double"
        if t in ("bool", "void", "String", "Array", "Dictionary", "Callable", "Signal") or t in VALUES or t in PACKED:
            return t
        if is_array(t):
            e = elem(t)
            return "Array" if e == "Variant" else f"TypedArray<{self.cpp(e)}>"
        if is_dict(t):
            return "Dictionary"
        if t.startswith("meta:"):
            return "Ref<Script>"
        if t.startswith("enum:"):
            return "Dictionary"
        return f"Ref<{t}>"

    def coerce(self, e, t):
        """Bringt den Ausdruck auf den Zieltyp."""
        s = e.t
        if s.startswith("meta:") and t in ("Variant", "Script", "Resource", "RefCounted", "Object"):
            self.use(s[5:]); return E(f"class_script<{s[5:]}>()", "Script")
        if s.startswith("enum:"):
            return E(f"{s[5:]}::dictionary()", "Dictionary")
        if s == t or t == "void":
            return e
        if t == "Variant":
            if s == "null":
                return E("Variant()", t)
            return e
        if s == "null":
            if t in ("int", "float", "bool", "String") or t in VALUES:
                return e
            return E(f"{self.cpp(t)}()" if not self.prog.is_obj(t) else "nullptr", t)
        if s == "Variant":
            if t.startswith("Dictionary"):
                t2 = "Dictionary"
            else:
                t2 = t
            self.use(t)
            return E(f"{e.at(P_ATOM)}.to<{self.inner(t2)}>()", t)
        if s == "int" and t == "float":
            if re.fullmatch(r"-?\d+", e.c):
                return E(e.c + ".0", t, e.p, cx=e.cx)
            return E(f"double({e.c})", t, cx=e.cx)
        if s == "float" and t == "int":
            return E(f"Int({e.c})", t, cx=e.cx)
        if s == "bool" and t in ("int", "float"):
            return E(f"{self.cpp(t)}({e.c})", t, cx=e.cx)
        if t == "bool":
            return self.truth(e)
        if base(s) == base(t) and is_dict(t):
            return E(e.c, t, e.p, e.lv, e.cx, e.simple)
        if is_array(s) and is_array(t):
            if t == "Array":
                return e
            return E(f"{self.cpp(t)}({e.c})", t)
        if (is_array(s) and t in PACKED) or (is_array(t) and s in PACKED) or (s in VALUES and t in VALUES):
            return E(f"{self.cpp(t)}({e.c})", t, cx=e.cx and t in VALUES)
        if self.prog.is_obj(s) and self.prog.is_obj(t):
            self.use(s); self.use(t)
            if self.prog.inherits(s, t):
                return e
            return E(f"cast<{t}>({e.c})", t)
        return e

    def inner(self, t):
        """Typargument fuer Umwandlungen: Klassen ohne Ref<>."""
        return t if self.prog.is_obj(t) else self.cpp(t)

    def truth(self, e):
        t = e.t
        if t == "bool":
            return e
        if t == "int":
            return E(f"{e.at(P_EQ)} != 0", "bool", P_EQ)
        if t == "float":
            return E(f"{e.at(P_EQ)} != 0.0", "bool", P_EQ)
        if t == "String" or is_array(t) or is_dict(t) or t in PACKED:
            return E(f"!{e.at(P_UN)}.is_empty()", "bool", P_UN)
        if self.prog.is_obj(t):
            return E(f"{e.at(P_EQ)} != nullptr", "bool", P_EQ)
        if t == "Variant":
            return E(f"truthy({e.c})", "bool")
        return E(f"truthy({e.c})", "bool")

    def cond(self, n):
        return self.truth(self.expr(n))

    # -- Namen ----------------------------------------------------------------
    def is_self_or_base(self, c):
        x = None if self.outside else self.cls
        while x:
            if x is c:
                return True
            x = x.base_cls
        return False

    def find_member(self, cls, name):
        while cls:
            if name in cls.members:
                return cls.members[name]
            if name in cls.inner:
                return cls.inner[name]
            cls = cls.base_cls
        return None

    def name(self, n):
        v = n.v
        for scope in reversed(self.locals):
            if v in scope:
                code, t = scope[v]
                return E(code, t, lv=True, simple=True)
        c = self.cls
        while c:
            m = self.find_member(c, v)
            if m is not None:
                return self.member(m, None, n)
            if c is self.cls:
                r = self.engine_member(self.prog.engine_base(c), v, None, n)
                if r:
                    return r
            c = c.outer
        if v in self.prog.classes:
            self.use(v); return E(v, "meta:" + v)
        if v in self.prog.autoload:
            t = self.prog.autoload[v].cpp; self.use(t); self.used.add("autoload")
            return E(f"{v}()", t, simple=True)
        if v in ("PI", "TAU", "INF", "NAN"):
            return E(v, "float", cx=True, simple=True)
        if v in self.api.constants:
            self.prog.engine_use[("const", v)] += 1
            return E(v, "int", cx=True, simple=True)
        if v in self.api.singletons or self.api.is_class(ALIAS.get(v, v)) or v in self.api.builtin or v in ALIAS or v in BUILTIN:
            v = ALIAS.get(v, v)
            return E(v, "meta:" + v)
        if v in self.api.global_enums:
            return E(v, "enum:" + v)
        if v in self.api.utility:
            return E(f"utility_callable({cstr(v)}_s)", "Callable")
        if v == "McpTestSuite":
            return E(v, "meta:" + v)
        self.fail(n, f"unbekannter Name {v}")
        return E(v, "Variant")

    def member(self, m, recv, n):
        """Mitglied einer eigenen Klasse. recv: Code vor dem Mitglied (`x->`) oder None."""
        if not hasattr(m, "kind"):  # innere Klasse
            self.use(m.cpp); return E(m.cpp, "meta:" + m.cpp)
        owner = m.cls
        own = recv is None and self.is_self_or_base(owner)
        static_prefix = "" if own else owner.cpp + "::"
        if m.kind in ("const", "enumval"):
            self.prog.writer.ensure_const(m)
            if m.form == "meta":
                self.use(m.type[5:]); return E(m.type[5:], m.type)
            if not own:
                self.use(owner.cpp)
            c = static_prefix + m.cpp + ("()" if m.form == "accessor" else "")
            return E(c, m.type, cx=m.form == "constexpr", simple=True)
        if m.kind == "enum":
            if not own:
                self.use(owner.cpp)
            return E(static_prefix + m.cpp, "enum:" + owner.cpp + "::" + m.cpp)
        t = self.prog.writer.member_type(m)
        if m.kind == "var":
            if m.static:
                if not own:
                    self.use(owner.cpp)
                return E(f"{static_prefix}{m.cpp}()", t, lv=True, simple=True)
            pre = recv or ""
            if recv is None and not own:
                self.fail(n, f"{m.cpp} gehoert der aeusseren Klasse")
            if m.get and not (recv is None and self.accessor_of == (m, "get")):
                return E(f"{pre}{m.get}()", t, simple=True)
            return E(pre + m.cpp, t, lv=True, simple=True)
        if m.kind == "signal":
            return E((recv or "") + m.cpp, "Signal", lv=True)
        if m.kind == "func":  # Methode als Wert
            if m.static:
                self.use(owner.cpp)
                return E(f"Callable(&{owner.cpp}::{m.cpp})", "Callable")
            obj = "this" if recv is None else recv[:-2]
            self.use(owner.cpp)
            return E(f"method({obj}, &{owner.cpp}::{m.cpp}, {cstr(m.node.name)}_s)", "Callable")
        raise Unsupported(m.kind)

    def engine_member(self, cls, name, recv, n):
        r = self.api.find(cls, name)
        if r is None:
            return None
        kind, d, owner = r
        self.prog.engine_use[(owner, name)] += 1
        if kind == "prop":
            if name in ACCESSOR:
                return E(f"{recv or ''}get_{name}()", d)
            return E((recv or "") + safe(name), d, lv=True, simple=True)
        if kind == "const":
            return E(name if recv is None else f"{owner}::{name}", "int", cx=True, simple=True)
        if kind == "enum":
            return E(f"{owner}::{name}", f"enum:{owner}")
        if kind == "signal":
            return E((recv or "") + name, "Signal", lv=True)
        if kind == "func":
            obj = "this" if recv is None else recv[:-2]
            return E(f"method({obj}, &{owner}::{safe(name)}, {cstr(name)}_s)", "Callable")

    # -- Ausdruecke -----------------------------------------------------------
    def expr(self, n, want=None):
        if n.k in ("call", "bin") and not hasattr(n, "ordered"):
            parts = n.args if n.k == "call" else [n.a, n.b] if n.op not in ("and", "or") else []
            if len(parts) > 1 and self.prog.order.binding(parts):
                return self.in_order(n, parts, want)
        return getattr(self, "x_" + n.k)(n, want)

    def in_order(self, n, parts, want):
        """Mehrere Teile veraendern etwas: jeder bekommt eine eigene Zeile, denn C++ legt ihre Reihenfolge nicht fest."""
        self.order_depth += 1
        code, names = [], []
        self.locals.append({})
        for i, part in enumerate(parts):
            if not self.prog.order.changes(part) and not self.prog.order.reads(part):
                names.append(part)
                continue
            e = self.expr(part)
            if e.t.startswith(("meta:", "enum:")) or e.t == "null":
                e = self.coerce(e, "Variant")
            name = "part" + "_" * (self.order_depth - 1) + str(i + 1)
            code.append((name, e))
            names.append(N("name", part.line, v=name))
        for name, e in code:
            self.locals[-1][name] = (name, e.t)
        copy = N(n.k, n.line, **{k: v for k, v in n.__dict__.items() if k not in ("k", "line", "end")}, ordered=True)
        if n.k == "call":
            copy.args = names
        else:
            copy.a, copy.b = names
        r = self.expr(copy, want)
        self.locals.pop()
        self.order_depth -= 1
        lines = " ".join(f"const {self.cpp(e.t)} {name} = {e.c};" for name, e in code)
        return E(f"[&] {{ {lines} return {r.c}; }}()", r.t)

    def to(self, n, t):
        return self.coerce(self.expr(n, t), t)

    def x_paren(self, n, want):
        return self.expr(n.a, want)

    def x_num(self, n, want):
        v = n.v
        if v.startswith(("0x", "0b")):
            return E(v if int(v, 0) < 2 ** 31 else f"Int({v})", "int", cx=True, simple=True)
        if re.search(r"[.eE]", v):
            if v.startswith("."):
                v = "0" + v
            if v.endswith("."):
                v += "0"
            return E(v, "float", cx=True, simple=True)
        v = str(int(v))
        return E(v if int(v) < 2 ** 31 else f"Int({v})", "int", cx=True, simple=True)

    def x_str(self, n, want):
        return E(f"{cstr(n.v)}_s", "String", simple=True)

    def x_bool(self, n, want):
        return E("true" if n.v else "false", "bool", cx=True, simple=True)

    def x_null(self, n, want):
        return E("nullptr", "null", simple=True)

    def x_self(self, n, want):
        return E(f"Ref<{self.cls.cpp}>(this)", self.cls.cpp, simple=True)

    def x_name(self, n, want):
        return self.name(n)

    def items(self, n, codes, lines, end):
        """Verbindet Listeneintraege und uebernimmt Kommentare dazwischen."""
        out, prev = [], n.line
        for i, (c, (a, b)) in enumerate(zip(codes, lines)):
            for l in range(prev, a):
                self.take(l, out)
            if a > prev or (i and lines[i - 1][1] < a):
                out.append("\n")
            out.append(c + ("," if i < len(codes) - 1 else ""))
            nexta = lines[i + 1][0] if i + 1 < len(lines) else end + 1
            if nexta > b:
                self.take(b, out)
            prev = b + 1
        for l in range(prev, end):
            self.take(l, out)
        return " ".join(out)

    def take(self, l, out):
        c = self.comments.get(l)
        if c and l not in self.done:
            self.done.add(l); out.append(" " + slash(c[0]) + "\n")

    @staticmethod
    def span(*ns):
        a, b = min(x.line for x in ns), 0
        stack = list(ns)
        while stack:
            x = stack.pop()
            if isinstance(x, N):
                b = max(b, x.line, x.end); stack += [v for k, v in x.__dict__.items() if k not in ("k", "line", "end")]
            elif isinstance(x, (list, tuple)):
                stack += x
        first = a
        return first, b

    def common(self, types):
        types = set(types)
        if len(types) == 1:
            t = types.pop()
            return "Variant" if t in ("null", "void") or t.startswith(("meta:", "enum:")) else t
        if types == {"int", "float"}:
            return "float"
        return "Variant"

    def x_array(self, n, want):
        want = want or ""
        if want in PACKED:
            et = PACKED[want]
        elif is_array(want):
            et = elem(want)
        else:
            et = "Variant"
        es = [self.expr(x, et if et != "Variant" else None) for x in n.items]
        if et == "Variant" and want not in PACKED and self.typed_literals and es:
            et = self.common([e.t for e in es])
        cs = [self.coerce(e, et).c for e in es]
        body = self.items(n, cs, [self.span(x) for x in n.items], n.end)
        if want in PACKED:
            return E(f"{self.cpp(want)}::of({{{body}}})" if cs else f"{self.cpp(want)}()", want)
        if et == "Variant":
            return E(f"array({{{body}}})" if cs else "Array()", "Array")
        return E(f"array_of<{self.cpp(et)}>({{{body}}})" if cs else f"TypedArray<{self.cpp(et)}>()", f"Array[{et}]")

    def x_dict(self, n, want):
        if not n.items:
            return E("Dictionary()", want if want and is_dict(want) else "Dictionary")
        kt, vt = dict_types(want) if want else ("Variant", "Variant")
        ks = [self.expr(k) for k, v in n.items]
        vs = [self.expr(v, vt if vt != "Variant" else None) for k, v in n.items]
        t = want if want and is_dict(want) else "Dictionary"
        if self.typed_literals and vt == "Variant" and t == "Dictionary":
            k, v = self.common([e.t for e in ks]), self.common([e.t for e in vs])
            t = f"Dictionary[{k}, {v}]"; vt = v if v != "float" else vt
        body = self.items(n, [f"{{{self.coerce(k, kt).c}, {self.coerce(v, vt).c}}}" for k, v in zip(ks, vs)],
                          [self.span(k, v) for k, v in n.items], n.end)
        return E(f"dict({{{body}}})", t)

    def x_un(self, n, want):
        if n.op == "not":
            fk = len(self.facts)
            e = self.cond(n.a); del self.facts[fk:]
            return E(f"!{e.at(P_UN)}", "bool", P_UN, cx=e.cx)
        e = self.expr(n.a, want)
        if n.op == "+":
            return e
        return E(f"{n.op}{e.at(P_UN) if not e.c.startswith('-') else '(' + e.c + ')'}", e.t, P_UN, cx=e.cx)

    def x_bin(self, n, want):
        op = n.op
        if op in ("and", "or"):
            mark = len(self.facts)
            a = self.cond(n.a)
            if op == "and":
                self.learn(n.a)
            b = self.cond(n.b)
            del self.facts[mark:]
            p = PREC[op]
            # `&&` in `||` bekommt Klammern, sonst warnen die Compiler
            ac = f"({a.c})" if op == "or" and a.p == P_LAND else a.at(p)
            bc = f"({b.c})" if op == "or" and b.p == P_LAND else b.at(p + 1)
            return E(f"{ac} {'&&' if op == 'and' else '||'} {bc}", "bool", p, cx=a.cx and b.cx)
        a, b = self.expr(n.a), self.expr(n.b)
        for x in (a, b):
            if x.t.startswith(("meta:", "enum:")):
                y = self.coerce(x, "Variant"); x.c, x.t = y.c, y.t
        if op in ("==", "!="):
            return self.equal(n, a, b)
        t = self.result(a.t, op, b.t, n)
        p = PREC[op] if op in PREC else P_ATOM
        cx = a.cx and b.cx
        if op == "**":
            f = "ipow" if t == "int" else "powf"
            return E(f"{f}({self.coerce(a, t).c}, {self.coerce(b, t).c})", t, cx=cx and t == "int")
        if t == "int" and op in "/%" and not re.fullmatch(r"-?[1-9]\d*|0x[0-9a-fA-F]+", b.c):
            return E(f"{'idiv' if op == '/' else 'imod'}({a.c}, {b.c})", t, cx=cx)
        if t == "float" and op == "%":
            return E(f"fmodf({a.c}, {b.c})", t)
        if op == "<<" and re.fullmatch(r"\w+", a.c) and a.c[0].isdigit():
            a = E(f"Int({a.c})", "int", cx=True)
        if op == "*" and cx and t == "int" and a.c[0].isdigit() and b.c[0].isdigit():
            a = E(f"Int({a.c})", "int", cx=True)
        ac, bc = a.at(p), b.at(p + 1)
        # gemischte Bit- und Vergleichsausdruecke klammern
        if op in ("&", "|", "^", "<<", ">>"):
            ac = f"({a.c})" if a.p not in (P_ATOM, P_UN, p) else ac
            bc = f"({b.c})" if b.p not in (P_ATOM, P_UN) else bc
        return E(f"{ac} {op} {bc}", t, p, cx=cx and t in ("int", "float", "bool"))

    def equal(self, n, a, b):
        op = n.op
        if b.t == "null" or a.t == "null":
            x = a if b.t == "null" else b
            if x.t in ("int", "float", "bool", "String", "Callable", "Signal") or is_array(x.t) or is_dict(x.t) or x.t in VALUES or x.t in PACKED:
                if x.t == "Callable":
                    return E(f"{'' if op == '==' else '!'}{x.at(P_ATOM)}.is_null()", "bool", P_UN)
                return E("false" if op == "==" else "true", "bool")
            return E(f"{x.at(P_EQ)} {op} nullptr", "bool", P_EQ)
        for x, y in ((a, b), (b, a)):
            if x.t == "Variant" and self.prog.is_obj(y.t):
                self.use(y.t)
            if x.t == "int" and y.t == "float":
                z = self.coerce(x, "float"); x.c, x.t, x.p = z.c, z.t, z.p
        if self.prog.is_obj(a.t):
            self.use(a.t); self.use(b.t)
        return E(f"{a.at(P_REL)} {op} {b.at(P_REL)}", "bool", P_EQ, cx=a.cx and b.cx)

    def result(self, a, op, b, n):
        if op in ("<", ">", "<=", ">="):
            return "bool"
        if a == "Variant" or b == "Variant":
            if op == "%" and a == "String":
                return "String"
            return "Variant"
        if a in ("int", "float", "bool") and b in ("int", "float", "bool"):
            return "float" if "float" in (a, b) else "int"
        if a == "String" and op in "+%":
            return "String"
        if is_array(a) and is_array(b):
            return a if a == b else "Array"
        r = self.api.op(a, op, b)
        if r is None:
            self.fail(n, f"Rechnung {a} {op} {b}"); return "Variant"
        return r

    def x_tern(self, n, want):
        c = self.cond(n.c)
        mark = len(self.facts); self.learn(n.c)
        a = self.expr(n.a, want)
        del self.facts[mark:]
        b = self.expr(n.b, want)
        for x in (a, b):
            if x.t.startswith(("meta:", "enum:")):
                y = self.coerce(x, "Variant"); x.c, x.t = y.c, y.t
        t = want if want and want != "void" else None
        if t is None:
            if a.t == b.t:
                t = a.t
            elif {a.t, b.t} == {"int", "float"}:
                t = "float"
            elif a.t == "null" or b.t == "null":
                o = b.t if a.t == "null" else a.t
                t = o if self.prog.is_obj(o) else "Variant"
            elif self.prog.is_obj(a.t) and self.prog.is_obj(b.t):
                t = a.t if self.prog.inherits(b.t, a.t) else b.t if self.prog.inherits(a.t, b.t) else "Object"
            else:
                t = "Variant"
        x, y = self.coerce(a, t), self.coerce(b, t)
        ac, bc = x.at(P_TERN + 1), y.at(P_TERN)
        if t == "Variant" and x.t != "Variant" or t == "Variant" and y.t != "Variant":
            ac, bc = f"Variant({x.c})", f"Variant({y.c})"
        elif self.prog.is_obj(t):
            if x.t != y.t or "nullptr" in (ac, bc):
                ac = f"Ref<{t}>({x.c})" if x.t != t or ac == "nullptr" else ac
                bc = f"Ref<{t}>({y.c})" if y.t != t or bc == "nullptr" else bc
        elif is_array(t) and x.t != y.t:
            ac, bc = f"{self.cpp(t)}({x.c})", f"{self.cpp(t)}({y.c})"
        return E(f"{c.at(P_TERN + 1)} ? {ac} : {bc}", t, P_TERN, cx=c.cx and a.cx and b.cx)

    def x_in(self, n, want):
        b = self.unparen(n.b)
        a = self.expr(n.a)
        neg = "!" if n.neg else ""
        if b.k == "array" and b.items and a.t != "Variant" and len(b.items) < 12:
            es = [self.expr(x) for x in b.items]
            if all(e.t == a.t for e in es):
                return E(f"{neg}one_of({a.c}, {{{', '.join(e.c for e in es)}}})", "bool", P_UN if neg else P_ATOM)
        c = self.expr(n.b)
        if c.t.startswith(("meta:", "enum:")):
            c = self.coerce(c, "Variant")
        if c.t == "String":
            return E(f"{neg}{c.at(P_ATOM)}.contains({self.coerce(a, 'String').c})", "bool", P_UN if neg else P_ATOM)
        if c.t == "Variant" or self.prog.is_obj(c.t):
            return E(f"{neg}contains({c.c}, {a.c})", "bool", P_UN if neg else P_ATOM)
        if c.t in PACKED:
            a = self.coerce(a, PACKED[c.t])
        return E(f"{neg}{c.at(P_ATOM)}.has({self.coerce(a, 'Variant').c if c.t not in PACKED else a.c})", "bool", P_UN if neg else P_ATOM)

    @staticmethod
    def unparen(n):
        while n.k == "paren":
            n = n.a
        return n

    def x_is(self, n, want):
        e = self.expr(n.a); t = self.type_of(n.type); self.use(t); self.use(e.t)
        neg = "!" if n.neg else ""
        t = {"Script": "Script"}.get(t, t)
        return E(f"{neg}is<{self.inner(base(t))}>({e.c})", "bool", P_UN if neg else P_ATOM)

    def x_as(self, n, want):
        t = self.type_of(n.type)
        e = self.expr(n.a, t)
        if self.prog.is_obj(t) and e.t == "Variant":
            self.use(t); return E(f"cast<{t}>({e.c})", t)
        return self.coerce(e, t)

    def learn(self, n):
        """Merkt sich `x is T` fuer den Fall, dass die Bedingung gilt."""
        n = self.unparen(n)
        if n.k == "bin" and n.op == "and":
            self.learn(n.a); self.learn(n.b)
        elif n.k == "is" and not n.neg:
            t = self.type_of(n.type)
            self.facts.append((self.expr(n.a).c, t))
        elif n.k == "un" and n.op == "not":
            self.learn_not(n.a)

    def learn_not(self, n):
        """... fuer den Fall, dass sie nicht gilt."""
        n = self.unparen(n)
        if n.k == "bin" and n.op == "or":
            self.learn_not(n.a); self.learn_not(n.b)
        elif n.k == "is" and n.neg:
            self.facts.append((self.expr(n.a).c, self.type_of(n.type)))
        elif n.k == "un" and n.op == "not":
            self.learn(n.a)

    def narrowed(self, e):
        for c, t in reversed(self.facts):
            if c == e.c and t != e.t:
                if self.prog.is_obj(t):
                    self.use(t); return E(f"cast<{t}>({e.c})", t)
                if e.t == "Variant":
                    return self.coerce(e, t)
        return None

    def x_await(self, n, want):
        e = self.expr(n.a)
        if e.t == "Signal":
            return E(f"co_await {e.at(P_UN)}", "Variant", P_UN)
        if getattr(n.a, "async_call", False) or e.t == "Variant":
            return E(f"co_await {e.at(P_UN)}", e.t, P_UN)
        return e

    def x_getnode(self, n, want):
        return E(f"get_node({cstr(n.v)}_s)", "Node")

    def x_preload(self, n, want):
        p = n.args[0].v
        if p.endswith(".gd"):
            c = self.prog.by_path[p]; self.use(c.cpp); return E(c.cpp, "meta:" + c.cpp)
        t = {"tscn": "PackedScene", "png": "Texture2D", "gdshader": "Shader", "ogg": "AudioStream"}.get(p.rsplit(".")[-1], "Resource")
        return E(f"preload<{t}>({cstr(p)}_s)", t)

    def x_lambda(self, n, want):
        ps, scope = [], {}
        for p in n.params:
            t = self.type_of(p.type) if p.type != ":=" else self.expr(p.default).t
            scope[p.name] = (safe(p.name), t); ps.append(f"{self.cpp(t)} {safe(p.name)}")
        ret = self.type_of(n.ret) if n.ret else ("Variant" if returns_value(n.body) else "void")
        save = self.ret, self.is_async, self.facts
        self.ret, self.is_async = ret, has_await(n.body); self.facts = []
        self.locals.append(scope); self.lambda_depth += 1
        body = self.block(n.body)
        self.locals.pop(); self.lambda_depth -= 1
        rt = f"Task<{self.cpp(ret)}>" if self.is_async else self.cpp(ret)
        self.ret, self.is_async, self.facts = save
        cap = "[=]" if self.static else "[=, this]"
        head = "" if self.static else "this, "
        return E(f"lambda({head}{cap}({', '.join(ps)}) mutable -> {rt} {{\n{body}}})", "Callable")

    def x_idx(self, n, want):
        a = self.expr(n.a)
        if a.t == "Variant":
            a = self.narrowed(a) or a
        i = self.expr(n.i)
        if i.t.startswith("enum:"):
            i = self.coerce(i, "Variant")
        if a.t.startswith("enum:"):
            return E(f"{a.t[5:]}::dictionary()[{i.c}]", "int" if i.t == "String" else "Variant")
        if is_dict(a.t):
            k, v = dict_types(a.t)
            e = E(f"{a.at(P_ATOM)}[{i.c}]", "Variant")
            return self.coerce(e, v) if v != "Variant" else e
        if a.t == "Variant" or self.prog.is_obj(a.t):
            return E(f"{a.at(P_ATOM)}[{i.c}]" if a.t == "Variant" else f"prop({a.c}, {i.c})", "Variant")
        t = elem(a.t)
        return E(f"{a.at(P_ATOM)}[{self.coerce(i, 'int').c}]", t)

    def x_attr(self, n, want):
        if n.a.k == "super":
            self.fail(n, "super als Wert"); return E("", "Variant")
        a = self.expr(n.a)
        r = self.attr(a, n.name, n)
        if r is None:
            x = self.narrowed(a)
            r = x and self.attr(x, n.name, n)
        if r is None:
            if a.t == "Variant" or self.prog.is_obj(a.t):
                if a.t != "Variant":
                    self.prog.report[f"Eigenschaft {a.t}.{n.name}"] += 1
                self.prog.dynamic.add(n.name)
                return E(f"prop({a.c}, {cstr(n.name)}_s)", "Variant")
            self.fail(n, f"{a.t} hat kein {n.name}")
            return E(f"{a.c}.{n.name}", "Variant")
        return r

    def attr(self, a, name, n):
        t = a.t
        if t.startswith("meta:"):
            t = t[5:]
            c = self.prog.classes.get(t)
            if c:
                m = self.find_member(c, name)
                if m is not None:
                    return self.member(m, "", n)
                r = self.api.find(self.prog.engine_base(c), name)
                if r and r[0] in ("const", "enum"):
                    return E(f"{r[2]}::{name}", "int" if r[0] == "const" else f"enum:{r[2]}", cx=True)
                return None
            r = self.api.find(t, name)
            if r:
                self.prog.engine_use[(r[2], name)] += 1
                if r[0] == "const":
                    return E(f"{t}::{name}", "int", cx=True, simple=True)
                if r[0] == "enum":
                    return E(f"{t}::{name}", f"enum:{t}::{name}")
                if r[0] == "prop":
                    return E(f"{t}::{name}", r[1], lv=True)
                if r[0] == "func":
                    return E(f"Callable(&{t}::{name})", "Callable")
            r = self.api.builtin_member(t, name)
            if r and r[0] == "const":
                self.prog.engine_use[(t, name)] += 1
                return E(f"{t}::{name}", r[1], cx=True, simple=True)
            return None
        if t.startswith("enum:"):
            x = t[5:]
            if x in self.api.classes or x in self.api.global_enums or x.split("::")[0] in self.api.classes:
                return E(f"{x.split('::')[0]}::{name}" if x not in self.api.global_enums else name, "int", cx=True, simple=True)
            return E(f"{a.c}::{safe(name)}", "int", cx=True, simple=True)
        c = self.prog.classes.get(t)
        if c:
            self.use(t)
            m = self.find_member(c, name)
            if m is not None:
                return self.member(m, a.at(P_ATOM) + "->", n)
            return self.engine_member(self.prog.engine_base(c), name, a.at(P_ATOM) + "->", n)
        if self.api.is_class(t):
            return self.engine_member(t, name, a.at(P_ATOM) + "->", n)
        if is_dict(t):
            r = E(f"{a.at(P_ATOM)}[{cstr(name)}_s]", "Variant")
            v = dict_types(t)[1]
            return self.coerce(r, v) if v != "Variant" else r
        r = self.api.builtin_member(t, name)
        if r and r[0] == "field":
            self.prog.engine_use[(base(t), name)] += 1
            if (t, name) in (("Rect2", "end"), ("Rect2i", "end"), ("Color", "h"), ("Color", "s"), ("Color", "v"), ("Color", "r8"), ("Color", "g8"),
                             ("Color", "b8"), ("Color", "a8")):
                return E(f"{a.at(P_ATOM)}.get_{name}()", r[1])
            return E(f"{a.at(P_ATOM)}.{name}", r[1], lv=a.lv, simple=a.simple)
        return None

    # -- Aufrufe --------------------------------------------------------------
    def args(self, nodes, params, vararg=False):
        out = []
        for i, a in enumerate(nodes):
            t = params[i] if i < len(params) else "Variant"
            e = self.expr(a, t if t != "Variant" else None)
            if e.t == "void":
                self.fail(a, "void als Argument")
            out.append(self.coerce(e, t).c)
        return ", ".join(out)

    def script_params(self, m):
        return self.prog.writer.param_types(m)

    def call_member(self, m, prefix, n):
        if m.kind != "func":
            return None
        if m.is_async:
            n.async_call = True
        ps = self.script_params(m)
        if len(n.args) > len(ps):
            self.fail(n, f"zu viele Argumente fuer {m.cpp}")
        return E(f"{prefix}{m.cpp}({self.args(n.args, ps)})", self.prog.writer.member_type(m))

    def call_engine(self, f, owner, prefix, n):
        self.prog.engine_use[(owner, f.name + "()")] += 1
        return E(f"{prefix}{safe(f.name)}({self.args(n.args, f.params)})", f.ret)

    def x_call(self, n, want):
        f = n.f
        if f.k == "super":
            m = self.func
            b = self.cls.base_cls
            x = b and self.find_member(b, m.node.name)
            pre = (self.cls.base_cls.cpp if self.cls.base_cls else self.cls.base) + "::"
            if x:
                return self.call_member(x, pre, n)
            r = self.api.find(self.prog.engine_base(self.cls), m.node.name)
            return self.call_engine(r[1], r[2], pre, n) if r else E(f"{pre}{m.cpp}()", "void")
        if f.k == "name":
            return self.call_name(f, n)
        if f.k == "attr":
            return self.call_attr(f, n)
        e = self.expr(f)
        self.fail(n, "Aufruf eines Ausdrucks")
        return E(f"{e.c}({self.args(n.args, [])})", "Variant")

    def call_name(self, f, n):
        v = f.v
        c = self.cls
        while c:
            m = self.find_member(c, v)
            if m is not None and getattr(m, "kind", "") == "func":
                own = self.is_self_or_base(m.cls)
                if not own:
                    self.use(m.cls.cpp)
                return self.call_member(m, "" if own else m.cls.cpp + "::", n)
            c = c.outer
        r = self.api.find(self.prog.engine_base(self.cls), v)
        if r and r[0] == "func":
            return self.call_engine(r[1], r[2], "", n)
        if self.prog.engine_base(self.cls) and self.is_suite() and v in SUITE:
            return E(f"{v}({self.args(n.args, SUITE[v])})", "Object" if v == "track" else "void")
        if v in BUILTIN or v in ALIAS:
            return self.construct(ALIAS.get(v, v), n)
        return self.utility(v, n)

    def is_suite(self):
        c = self.cls
        while c.base_cls:
            c = c.base_cls
        return c.base == "McpTestSuite"

    def construct(self, t, n):
        a = n.args
        if not a:
            return E({"int": "0", "float": "0.0", "bool": "false"}.get(t, f"{self.cpp(t)}()"), t, cx=t in VALUES)
        if t in PACKED or t == "Array":
            x = self.unparen(a[0])
            if x.k == "array":
                return self.x_array(x, t)
            return E(f"{t}({self.expr(a[0]).c})", t)
        e = self.expr(a[0])
        if t in ("int", "float") and len(a) == 1:
            if e.t in ("Variant", "String"):
                return E(f"to_{t}({e.c})", t)
            return E(e.c, e.t, e.p, cx=e.cx) if e.t == t else E(f"{self.cpp(t)}({e.c})", t, cx=e.cx)
        if t == "bool" and len(a) == 1:
            return E(f"truthy({e.c})", "bool") if e.t == "Variant" else self.truth(e)
        if t == "String" and len(a) == 1:
            return E(e.c, "String", e.p) if e.t == "String" else E(f"to_string({e.c})", t)
        if t == "Dictionary":
            return e if is_dict(e.t) else E(f"{e.c}.to<Dictionary>()", t)
        if t in ("Vector2", "Rect2", "Color", "Vector3", "Quaternion") and len(a) > 1:
            es = [self.expr(x) for x in a]
            es = [self.coerce(x, "float") if x.t in ("int", "Variant") and not (t == "Rect2" and len(a) == 2) else x for x in es]
            return E(f"{t}({', '.join(x.c for x in es)})", t, cx=all(x.cx for x in es))
        if t in ("Vector2i", "Rect2i", "Vector3i") and len(a) > 1:
            es = [self.expr(x) for x in a]
            es = [self.coerce(x, "int") if not (t == "Rect2i" and len(a) == 2) else x for x in es]
            return E(f"{t}({', '.join(x.c for x in es)})", t, cx=all(x.cx for x in es))
        es = [self.expr(x) for x in a]
        if len(es) == 1 and es[0].t == "Variant":
            return self.coerce(es[0], t)
        return E(f"{t}({', '.join(x.c for x in es)})", t, cx=t in VALUES and all(x.cx for x in es))

    def utility(self, v, n):
        self.prog.engine_use[("utility", v + "()")] += 1
        if v == "range":
            return E(f"range({self.args(n.args, ['int'] * 3)})", "Array[int]")
        if v in ("load",):
            return E(f"load({self.args(n.args, ['String'])})", "Resource")
        if v == "len":
            return E(f"{self.expr(n.args[0]).at(P_ATOM)}.size()", "int")
        if v == "Color8":
            return E(f"Color8({self.args(n.args, ['int'] * 4)})", "Color")
        if v == "char":
            return E(f"chr({self.args(n.args, ['int'])})", "String")
        if v == "ord":
            return E(f"ord({self.args(n.args, ['String'])})", "int")
        if v in TYPED_UTIL:
            es = [self.expr(a) for a in n.args]
            ts = {e.t for e in es}
            if ts <= {"int", "float", "bool"}:
                t = "float" if "float" in ts or v == "lerp" else "int"
                f = TYPED_UTIL[v][t == "float"]
                if v in ("floor", "ceil", "round") and t == "int":
                    return es[0]
                if v in ("min", "max") and len(es) > 2:
                    r = self.coerce(es[0], t).c
                    for e in es[1:]:
                        r = f"{f}({r}, {self.coerce(e, t).c})"
                    return E(r, t)
                return E(f"{f}({', '.join(self.coerce(e, t).c for e in es)})", t)
            t = "Variant"
            if len(ts) == 1:
                t = ts.pop()
            elif v == "lerp":
                t = es[0].t
            return E(f"{v}_value({', '.join(e.c for e in es)})", t)
        u = self.api.utility.get(v)
        if u is None:
            if v == "is_instance_of":
                self.fail(n, v)
            self.fail(n, f"unbekannte Funktion {v}")
            return E(f"{v}({self.args(n.args, [])})", "Variant")
        cx = v in ("absi", "mini", "maxi", "clampi", "minf", "maxf", "clampf")
        es = [self.coerce(self.expr(a), u.params[i] if i < len(u.params) and not u.vararg else "Variant") for i, a in enumerate(n.args)]
        return E(f"{UTIL_NAME.get(v, v)}({', '.join(e.c for e in es)})", u.ret, cx=cx and all(e.cx for e in es))

    def call_attr(self, f, n):
        if f.a.k == "super":
            b = self.cls.base_cls
            m = b and self.find_member(b, f.name)
            pre = (b.cpp if b else self.cls.base) + "::"
            if m:
                return self.call_member(m, pre, n)
            r = self.api.find(self.prog.engine_base(self.cls), f.name)
            return self.call_engine(r[1], r[2], pre, n)
        a = self.expr(f.a)
        r = self.method_call(a, f.name, n)
        if r is None:
            x = self.narrowed(a)
            r = x and self.method_call(x, f.name, n)
        if r is None:
            if a.t == "Variant" or self.prog.is_obj(a.t):
                if a.t != "Variant":
                    self.prog.report[f"Methode {a.t}.{f.name}"] += 1
                else:
                    self.prog.report[f"Variant.{f.name}"] += 1
                self.prog.dynamic.add(f.name)
                x = self.args(n.args, [])
                return E(f"invoke({a.c}, {cstr(f.name)}_s{', ' + x if x else ''})", "Variant")
            self.fail(n, f"{a.t} hat keine Methode {f.name}")
            return E(f"{a.c}.{f.name}()", "Variant")
        return r

    def method_call(self, a, name, n):
        t = a.t
        if t.startswith("meta:"):
            return self.static_call(t[5:], name, n)
        if t.startswith("enum:"):
            d = E(f"{t[5:]}::dictionary()", "Dictionary[String, int]")
            return self.method_call(d, name, n)
        c = self.prog.classes.get(t)
        if c:
            self.use(t)
            m = self.find_member(c, name)
            if m is not None:
                return self.call_member(m, a.at(P_ATOM) + "->", n) if getattr(m, "kind", "") == "func" else None
            t = self.prog.engine_base(c)
            if t == "RefCounted" and self.is_suite_type(c) and name in SUITE:
                return E(f"{a.c}->{name}({self.args(n.args, SUITE[name])})", "void")
        if self.api.is_class(t):
            r = self.api.find(t, name)
            if r and r[0] == "func":
                return self.call_engine(r[1], r[2], ("" if a.c.startswith("Ref<") and a.c.endswith(">(this)") and a.t == self.cls.cpp else a.at(P_ATOM) + "->"), n)
            return None
        r = self.api.builtin_member(t, name)
        if r is None or r[0] != "func":
            return None
        m = r[1]
        self.prog.engine_use[(base(t), name + "()")] += 1
        ps = m.params
        e = elem(t)
        if is_array(t) and e != "Variant" and name in ("append", "push_back", "push_front", "fill", "insert", "has", "find", "count", "erase"):
            ps = [e if p == "Variant" else p for p in ps]
        if t in PACKED:
            ps = [PACKED[t] if p in ("int", "float") and name in ("append", "push_back", "fill", "has", "find", "count") and i == 0 else p for i, p in enumerate(ps)]
        ret = m.ret
        if ret == "Variant" and name == "get" and is_dict(t) and False:
            ret = dict_types(t)[1]
        return E(f"{a.at(P_ATOM)}.{safe(name)}({self.args(n.args, ps)})", ret)

    def is_suite_type(self, c):
        while c.base_cls:
            c = c.base_cls
        return c.base == "McpTestSuite"

    def static_call(self, t, name, n):
        c = self.prog.classes.get(t)
        if name == "new":
            if c:
                self.use(t)
                m = self.find_member(c, "_init")
                ps = self.script_params(m) if m is not None else []
                pre = "ddd::" if self.find_member(self.cls, "make") else ""
                return E(f"{pre}make<{t}>({self.args(n.args, ps)})", t)
            self.prog.engine_use[(t, "new")] += 1
            return E(f"make<{t}>()", t)
        if c:
            self.use(t)
            m = self.find_member(c, name)
            if m is not None and getattr(m, "kind", "") == "func":
                own = self.is_self_or_base(m.cls) and self.is_self_or_base(c)
                self.use(m.cls.cpp)
                return self.call_member(m, "" if own else f"{t}::", n)
            if m is not None:
                return None
            r = self.api.find("Script", name)
            if r:
                return self.call_engine(r[1], "Script", f"class_script<{t}>()->", n)
            return None
        r = self.api.find(t, name)
        if r and r[0] == "func":
            return self.call_engine(r[1], t, f"{t}::", n)
        r = self.api.builtin_member(t, name)
        if r and r[0] == "func":
            return self.call_engine(r[1], t, f"{t}::", n)
        return None

    # -- Anweisungen ----------------------------------------------------------
    def flush(self, line, out):
        """Gibt ganzzeilige Kommentare vor `line` aus."""
        for l in sorted(k for k in self.pending if k < line):
            self.pending.discard(l)
            if l not in self.done:
                self.done.add(l); out.append(slash(self.comments[l][0]))

    def prepare_comments(self, first, last):
        self.pending = {l for l, c in self.comments.items() if first <= l <= last and l not in self.done}

    def tail(self, a, b):
        """Kommentare innerhalb der Anweisung (ausser am Ende) und am Zeilenende."""
        inside, end = [], ""
        for l in range(a, b + 1):
            if l in self.pending and l not in self.done:
                self.done.add(l); self.pending.discard(l)
                if l == b:
                    end = " " + slash(self.comments[l][0])
                else:
                    inside.append(slash(self.comments[l][0]))
        return inside, end

    def block(self, body, scope=None):
        self.locals.append(scope or {})
        mark = len(self.facts)
        out = []
        for s in body:
            self.flush(s.line, out)
            out.append(self.stmt(s))
        self.locals.pop(); del self.facts[mark:]
        return "\n".join(x for x in out if x) + "\n"

    def stmt(self, s):
        if s.k in ("if", "while", "for", "match"):
            return getattr(self, "s_" + s.k)(s)
        try:
            code = getattr(self, "s_" + s.k)(s)
        except Unsupported as e:
            self.fail(s, str(e)); code = f"/* {e} */;"
        inside, end = self.tail(s.line, s.end)
        return "\n".join(inside + [code + end])

    def head_tail(self, line):
        _, end = self.tail(line, line)
        return end

    def s_pass(self, s):
        return ""

    def s_break(self, s):
        return "break;"

    def s_continue(self, s):
        return "continue;"

    def s_expr(self, s):
        e = self.expr(s.value)
        if s.value.k in ("str", "name", "num"):
            return ""
        return e.c + ";"

    def s_assert(self, s):
        return f"check({self.cond(s.args[0]).c}{', ' + self.to(s.args[1], 'String').c if len(s.args) > 1 else ''});"

    def s_return(self, s):
        word = "co_return" if self.is_async else "return"
        if s.value is None:
            return f"{word}{' Variant()' if self.ret == 'Variant' else ''};"
        if self.ret == "void":
            e = self.expr(s.value)
            return f"{e.c};\n{word};"
        e = self.expr(s.value, self.ret if self.ret != "Variant" else None)
        if e.t == "void":
            return f"{e.c};\n{word} {self.cpp(self.ret)}();"
        return f"{word} {self.coerce(e, self.ret).c};"

    def declare(self, name, t):
        self.locals[-1][name] = (safe(name), t)
        return safe(name)

    def default(self, t):
        return {"int": "0", "float": "0.0", "bool": "false"}.get(t)

    def s_local(self, s):
        if s.type is None or s.type == ":=":
            e = self.expr(s.value) if s.value is not None else None
            if s.type is None:
                t = "Variant"
            else:
                t = e.t
                if t in ("null", "void"):
                    t = "Variant"
                if t.startswith(("meta:", "enum:")):
                    e = self.coerce(e, "Variant"); t = e.t
        else:
            t = self.type_of(s.type)
            e = self.expr(s.value, t) if s.value is not None else None
        if e is not None:
            e = self.coerce(e, t)
        name = self.declare(s.name, t)
        ct = self.cpp(t)
        if e is None:
            d = self.default(t)
            return f"{ct} {name}{' = ' + d if d else ''};"
        if e.c in (f"{ct}()", "nullptr", "Variant()"):
            return f"{ct} {name};" if ct not in ("Vector2", "Vector2i") else f"{ct} {name};"
        return f"{ct} {name} = {e.c};"

    def s_assign(self, s):
        op = s.op
        if op == "=":
            t = self.target_type(s.target)
            v = self.expr(s.value, t if t != "Variant" else None)
            return self.store(s.target, v)
        a = self.expr(s.target)
        b = self.expr(s.value)
        o = op[:-1]
        simple = {"int": ("int",), "float": ("float", "int"), "String": ("String",)}
        plain = a.lv and (b.t in simple.get(a.t, ()) or a.t in VALUES and self.api.op(a.t, o, b.t) == a.t) and not (o in "/%" and a.t == "int") and o != "**"
        if plain and not self.has_setter(s.target):
            return f"{a.c} {op} {b.c};"
        n = N("bin", s.line, op=o, a=s.target, b=N("paren", s.line, a=s.value))
        return self.store(s.target, self.expr(n))

    def has_setter(self, n):
        m = self.setter_of(n)
        return m is not None

    def setter_of(self, n):
        """-> (Praefix, Setter) wenn das Ziel ueber eine Methode gesetzt wird."""
        n = self.unparen(n)
        if n.k == "name":
            if any(n.v in s for s in self.locals):
                return None
            m = self.find_member(self.cls, n.v)
            if m is not None and getattr(m, "kind", "") == "var":
                return ("", m.set) if m.set and self.accessor_of != (m, "set") else None
            r = self.api.find(self.prog.engine_base(self.cls), n.v)
            if m is None and r and r[0] == "prop" and n.v in ACCESSOR:
                return "", "set_" + n.v
        elif n.k == "attr" and n.a.k != "super":
            a = self.expr(n.a)
            for x in (a, self.narrowed(a)):
                if x is None or x.t.startswith("meta:"):
                    continue
                c = self.prog.classes.get(x.t)
                m = c and self.find_member(c, n.name)
                if m is not None and getattr(m, "kind", "") == "var":
                    return (x.at(P_ATOM) + "->", m.set) if m.set else None
                t = self.prog.engine_base(c) if c else x.t
                r = self.api.find(t, n.name) if self.api.is_class(t) else None
                if r and r[0] == "prop":
                    return (x.at(P_ATOM) + "->", "set_" + n.name) if n.name in ACCESSOR else None
        return None

    def target_type(self, n):
        n = self.unparen(n)
        if n.k == "idx":
            a = self.expr(n.a)
            if is_dict(a.t):
                return dict_types(a.t)[1]
            return elem(a.t)
        return self.expr(n).t

    def store(self, target, v):
        """Schreibt den Wert ins Ziel."""
        n = self.unparen(target)
        st = self.setter_of(n)
        if st:
            return f"{st[0]}{st[1]}({self.coerce(v, self.expr(n).t).c});"
        if n.k == "idx":
            a = self.expr(n.a)
            if a.t == "Variant":
                a = self.narrowed(a) or a
            i = self.expr(n.i)
            if is_dict(a.t):
                t = dict_types(a.t)[1]
                return f"{a.at(P_ATOM)}.set({self.coerce(i, 'Variant').c}, {self.coerce(v, t).c});"
            if a.t == "Variant":
                return f"{a.at(P_ATOM)}.set({i.c}, {self.coerce(v, 'Variant').c});"
            if a.t in VALUES:
                return f"{a.c}.set({i.c}, {self.coerce(v, elem(a.t)).c});"
            return f"{a.at(P_ATOM)}.set({self.coerce(i, 'int').c}, {self.coerce(v, elem(a.t)).c});"
        e = self.expr(n)
        if n.k == "name" and self.accessor_of and self.accessor_of[0] is self.find_member(self.cls, n.v):
            return f"{self.accessor_of[0].cpp} = {self.coerce(v, e.t).c};"  # `set`-Block schreibt das Feld selbst
        if e.lv:
            return f"{e.c} = {self.coerce(v, e.t).c};"
        if n.k == "attr":
            a = self.expr(n.a)
            if is_dict(a.t):
                return f"{a.at(P_ATOM)}.set({cstr(n.name)}_s, {self.coerce(v, dict_types(a.t)[1]).c});"
            if a.t in VALUES:
                self.counter += 1; tmp = f"copy{self.counter}"
                val = self.coerce(v, e.t).c
                code = f"{{ {self.cpp(a.t)} {tmp} = {a.c}; {tmp}.{n.name} = {val}; "
                return code + self.store(n.a, E(tmp, a.t)) + " }"
            if a.t == "Variant" or self.prog.is_obj(a.t):
                self.prog.dynamic.add(n.name)
                return f"set_prop({a.c}, {cstr(n.name)}_s, {self.coerce(v, 'Variant').c});"
        self.fail(n, f"Ziel nicht beschreibbar: {e.c}")
        return f"{e.c} = {v.c};"

    def s_if(self, s):
        out = ""
        mark = len(self.facts)
        for i, (c, body, line) in enumerate(s.branches):
            e = self.cond(c)
            inner = len(self.facts)
            self.learn(c)
            t = self.head_tail(line)
            head = f"if ({e.c}) {{{t}\n" if i == 0 else f"}} else if ({e.c}) {{{t}\n"
            out += head + self.block(body)
            del self.facts[inner:]
        if s.els is not None:
            t = self.head_tail(s.elsline)
            out += f"}} else {{{t}\n" + self.block(s.els)
        del self.facts[mark:]
        if len(s.branches) == 1 and s.els is None and leaves(s.branches[0][1]):
            self.learn_not(s.branches[0][0])
        return out + "}"

    def s_while(self, s):
        t = self.head_tail(s.line)
        return f"while ({self.cond(s.cond).c}) {{{t}\n{self.block(s.body)}}}"

    def s_for(self, s):
        it = self.unparen(s.iter); tail = self.head_tail(s.line)
        want = self.type_of(s.type) if s.type else None
        name = safe(s.var)
        changed = assigns(s.body, s.var)
        rng = None
        if it.k == "call" and it.f.k == "name" and it.f.v == "range":
            a = [self.to(x, "int") for x in it.args]
            if len(a) == 1:
                rng = E("0", "int"), a[0], E("1", "int")
            elif len(a) == 2:
                rng = a[0], a[1], E("1", "int")
            else:
                rng = a[0], a[1], a[2]
        else:
            e = self.expr(it) if it.k != "array" else self.literal_list(it, want)
            if e.t == "int":
                rng = E("0", "int"), e, E("1", "int")
            elif e.t == "float":
                rng = E("0", "int"), self.coerce(e, "int"), E("1", "int")
        if rng and re.fullmatch(r"-?\d+", rng[2].c):
            lo, hi, step = rng; st = int(step.c)
            i = name if not changed else name + "_step"
            end, decl = hi.c, ""
            if not (hi.cx and hi.simple or re.fullmatch(r"-?\d+", hi.c)):
                end = i.strip("_") + "_end"; decl = f", {end} = {hi.c}"
            inc = f"++{i}" if st == 1 else f"--{i}" if st == -1 else f"{i} += {st}" if st > 0 else f"{i} -= {-st}"
            head = f"for (Int {i} = {lo.c}{decl}; {i} {'<' if st > 0 else '>'} {end}; {inc}) {{{tail}\n"
            if changed:
                head += f"Int {name} = {i};\n"
            return head + self.block(s.body, {s.var: (name, 'int')}) + "}"
        if rng:
            e = E(f"range({rng[0].c}, {rng[1].c}, {rng[2].c})", "Array[int]")
        if e.t.startswith("enum:"):
            e = E(f"{e.t[5:]}::dictionary()", "Dictionary[String, int]")
        code = e.c; t = elem(e.t)
        if is_dict(e.t):
            t = dict_types(e.t)[0]; code = f"{e.at(P_ATOM)}.keys()"
            if t != "Variant" and not want:
                want = t
            t = "Variant"
        if want and want != t:
            code = f"each<{self.inner(want)}>({code})"; t = want; self.use(t)
        elif e.t == "Variant":
            code = f"each<Variant>({code})"
        return f"for ({self.cpp(t)} {name} : {code}) {{{tail}\n" + self.block(s.body, {s.var: (name, t)}) + "}"

    def literal_list(self, n, want):
        save = self.typed_literals; self.typed_literals = True
        e = self.x_array(n, f"Array[{want}]" if want else None)
        self.typed_literals = save
        return e

    def s_match(self, s):
        v = self.expr(s.value); tail = self.head_tail(s.line)
        if v.t.startswith("meta:"):
            v = self.coerce(v, "Variant")
        pre = ""
        pats = [[None if p.k in ("wild", "bind") else self.expr(p) for p in ps] for ps, g, b, l in s.branches]
        flat = [p for ps in pats for p in ps if p is not None]
        if v.t == "int" and all(p.cx for p in flat) and not any(g for _, g, _, _ in s.branches) and not any(p.k == "bind" for ps, *_ in s.branches for p in ps) \
                and not any(loop_break(b) for _, _, b, _ in s.branches) and len({p.c for p in flat}) == len(flat):
            out = f"switch ({v.c}) {{{tail}\n"
            for ps, (nodes, g, body, line) in zip(pats, s.branches):
                self.flush_into(line, box := [])
                out += "\n".join(box) + ("\n" if box else "")
                t = self.head_tail(line)
                out += "\n".join("default:" if p is None else f"case {p.c}:" for p in ps) + f" {{{t}\n" + self.block(body)
                out += "}\n" if leaves(body) else "break;\n}\n"
            return out + "}"
        if not (v.simple and re.fullmatch(r"\w+", v.c)):
            self.counter += 1; name = "subject" + (str(self.counter) if self.counter > 1 else "")
            pre = f"const {self.cpp(v.t)} {name} = {v.c};{tail}\n"; v = E(name, v.t, simple=True)
        out = ""
        for i, (ps, (nodes, g, body, line)) in enumerate(zip(pats, s.branches)):
            self.flush_into(line, box := [])
            scope = {}
            tests = []
            bind = ""
            for p, nd in zip(ps, nodes):
                if nd.k == "bind":
                    scope[nd.name] = (safe(nd.name), v.t); bind = f"{self.cpp(v.t)} {safe(nd.name)} = {v.c};\n"; tests = None; break
                if p is None:
                    tests = None; break
                tests.append(self.equal(N("bin", line, op="=="), E(v.c, v.t, simple=True), p).at(P_LAND) if p.t not in ("Array",) or v.t != "Variant"
                             else f"{v.c} == {p.c}")
            t = self.head_tail(line)
            if g is not None:
                self.locals.append(scope); gc = self.cond(g).c; self.locals.pop()
                tests = [f"({' || '.join(tests)}) && ({gc})"] if tests else [gc]
            notes = "".join(x + "\n" for x in box)
            code = notes + self.block(body, scope)
            if tests is None:
                out += f"{'} else ' if i else ''}{{{t}\n{bind}{code}"
            else:
                out += f"{'} else ' if i else ''}if ({' || '.join(tests)}) {{{t}\n{code}"
        return pre + out + "}"

    def flush_into(self, line, out):
        self.flush(line, out)


SUITE = {"assert_true": ["bool", "String"], "assert_false": ["bool", "String"], "assert_eq": ["Variant", "Variant", "String"],
         "assert_ne": ["Variant", "Variant", "String"], "assert_gt": ["Variant", "Variant", "String"], "assert_has_key": ["Variant", "String", "String"],
         "assert_contains": ["Variant", "Variant", "String"], "assert_is_error": ["Dictionary", "String", "String"], "skip": ["String"],
         "skip_suite": ["String"], "fail_setup": ["String"], "track": ["Object"], "expect_script_error_containing": ["String"],
         "skip_on_godot_lt": ["String", "String"]}


def slash(c):
    return "//" + c.lstrip("#")


def returns_value(body):
    stack = list(body)
    while stack:
        x = stack.pop()
        if isinstance(x, N):
            if x.k == "lambda":
                continue
            if x.k == "return" and x.value is not None:
                return True
            stack += [v for k, v in x.__dict__.items() if k not in ("k", "line", "end")]
        elif isinstance(x, (list, tuple)):
            stack += x
    return False


def leaves(body):
    return bool(body) and body[-1].k in ("return", "continue")


def loop_break(body):
    """Enthaelt der Block ein `break`, das eine aeussere Schleife meint?"""
    for s in body:
        if s.k == "break":
            return True
        if s.k == "if" and (any(loop_break(b) for _, b, _ in s.branches) or s.els and loop_break(s.els)):
            return True
        if s.k == "match" and any(loop_break(b) for _, _, b, _ in s.branches):
            return True
    return False


def assigns(body, name):
    stack = list(body)
    while stack:
        x = stack.pop()
        if isinstance(x, N):
            if x.k == "assign":
                t = x.target
                while t.k in ("attr", "idx", "paren"):
                    t = t.a
                if t.k == "name" and t.v == name and (x.target.k == "name"):
                    return True
            stack += [v for k, v in x.__dict__.items() if k not in ("k", "line", "end")]
        elif isinstance(x, (list, tuple)):
            stack += x
    return False
