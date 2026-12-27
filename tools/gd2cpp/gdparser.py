"""Zerlegt GDScript (Godot 4) in einen Syntaxbaum. Kommentare bleiben je Zeile erhalten."""
import re


class N:
    """Knoten: Art, Zeile und beliebige Felder."""
    def __init__(self, k, line, **f):
        self.k, self.line = k, line
        self.end = line
        self.__dict__.update(f)

    def __repr__(self):
        return f"{self.k}({', '.join(f'{a}={b!r}' for a, b in self.__dict__.items() if a not in ('k', 'line', 'end'))})"


class ParseError(Exception):
    pass


OPS = ["**=", "<<=", ">>=", "...", "->", ":=", "==", "!=", "<=", ">=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "**", "<<", ">>", "..",
       "+", "-", "*", "/", "%", "&", "|", "^", "~", "<", ">", "=", "(", ")", "[", "]", "{", "}", ",", ":", ".", ";", "$", "!", "@"]
NUM = re.compile(r"0x[0-9a-fA-F_]+|0b[01_]+|(\d[\d_]*)?\.\d[\d_]*([eE][+-]?\d+)?|\d[\d_]*\.?([eE][+-]?\d+)?")
NAME = re.compile(r"[A-Za-z_]\w*")
KEYWORDS = {"if", "elif", "else", "for", "while", "match", "when", "break", "continue", "pass", "return", "class", "class_name", "extends", "is", "in", "as",
            "self", "super", "signal", "func", "static", "const", "enum", "var", "await", "preload", "and", "or", "not", "true", "false", "null", "breakpoint", "assert"}


class Tok:
    __slots__ = ("t", "v", "line", "col", "sp")

    def __init__(self, t, v, line, col, sp=False):
        self.t, self.v, self.line, self.col, self.sp = t, v, line, col, sp

    def __repr__(self):
        return f"{self.t}:{self.v}@{self.line}"


def unescape(s):
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c != "\\":
            out.append(c); i += 1; continue
        c = s[i + 1]; i += 2
        if c == "u":
            out.append(chr(int(s[i:i + 4], 16))); i += 4
        elif c == "U":
            out.append(chr(int(s[i:i + 6], 16))); i += 6
        elif c == "\n":
            pass
        else:
            out.append({"n": "\n", "t": "\t", "r": "\r", "a": "\a", "b": "\b", "f": "\f", "v": "\v"}.get(c, c))
    return "".join(out)


def lex(src):
    src = src.lstrip("\ufeff").replace("\r\n", "\n")
    toks, comments = [], {}
    i, line, linestart = 0, 1, 0
    # Kontexte: Klammertiefe und Einrueckungen; ein mehrzeiliges Lambda oeffnet einen neuen
    ctx = [{"depth": 0, "ind": [0], "base": -1}]
    lam = []  # offene Lambda-Koepfe: (Tiefe beim func, Zustand)
    n = len(src)
    at_start = True

    def indent_of(pos):
        w = 0
        while pos < n and src[pos] in " \t":
            w += 4 if src[pos] == "\t" else 1
            pos += 1
        return w, pos

    def close_ctx():
        c = ctx.pop()
        toks.append(Tok("NEWLINE", "", line, 0))
        for _ in c["ind"][1:]:
            toks.append(Tok("DEDENT", "", line, 0))

    while i < n:
        c = ctx[-1]
        if at_start and c["depth"] == 0:
            w, p = indent_of(i)
            if p < n and src[p] == "\n":
                i = p + 1; line += 1; linestart = i; continue
            if p < n and src[p] == "#":
                e = src.find("\n", p); e = n if e < 0 else e
                comments[line] = (src[p:e], True, w)
                i = e + 1; line += 1; linestart = i; continue
            if p >= n:
                break
            if len(ctx) > 1 and w <= c["base"]:
                close_ctx()
                i = p; at_start = False
                continue
            i = p
            at_start = False
            if w > c["ind"][-1]:
                c["ind"].append(w); toks.append(Tok("INDENT", "", line, w))
            else:
                while w < c["ind"][-1]:
                    c["ind"].pop(); toks.append(Tok("DEDENT", "", line, w))
            continue
        ch = src[i]
        if ch == "\n":
            if c["depth"] == 0:
                if toks and toks[-1].t not in ("NEWLINE", "INDENT", "DEDENT"):
                    toks.append(Tok("NEWLINE", "", line, 0))
                at_start = True
            i += 1; line += 1; linestart = i; continue
        if ch in " \t":
            i += 1; continue
        if ch == "\\" and src[i + 1] == "\n":
            i += 2; line += 1; linestart = i; continue
        if ch == "#":
            e = src.find("\n", i); e = n if e < 0 else e
            full = src[linestart:i].strip() == ""
            comments[line] = (src[i:e], full, 0)
            i = e; continue
        sp = i > 0 and src[i - 1] in " \t\n"
        m = NUM.match(src, i)
        if m and (ch.isdigit() or (ch == "." and i + 1 < n and src[i + 1].isdigit() and not (toks and toks[-1].t in ("NAME",) and not sp))):
            t = m[0]
            if t.endswith(".") and i + len(t) < n and src[i + len(t)] == ".":
                t = t[:-1]
            toks.append(Tok("NUM", t.replace("_", ""), line, i - linestart, sp)); i += len(t); continue
        if ch in "\"'" or (ch in "&^r" and i + 1 < n and src[i + 1] in "\"'"):
            pre = ""
            if ch in "&^r":
                pre = ch; i += 1; ch = src[i]
            q = ch * 3 if src.startswith(ch * 3, i) else ch
            j = i + len(q)
            while not src.startswith(q, j):
                j += 2 if src[j] == "\\" else 1
            raw = src[i + len(q):j]
            toks.append(Tok("STR", raw if pre == "r" else unescape(raw), line, i - linestart, sp))
            line += raw.count("\n")
            if "\n" in raw:
                linestart = i + len(q) + raw.rfind("\n") + 1
            i = j + len(q); continue
        m = NAME.match(src, i)
        if m:
            w = m[0]
            toks.append(Tok("KW" if w in KEYWORDS else "NAME", w, line, i - linestart, sp)); i = m.end()
            if w == "func" and c["depth"] > 0:
                ind, _ = indent_of(linestart)
                lam.append([len(ctx), c["depth"], ind])
            continue
        for op in OPS:
            if src.startswith(op, i):
                break
        else:
            raise ParseError(f"Zeichen {ch!r} in Zeile {line}")
        if op in ")]}" and c["depth"] == 0 and len(ctx) > 1:
            close_ctx(); continue
        if op == "," and c["depth"] == 0 and len(ctx) > 1:
            close_ctx(); continue
        toks.append(Tok("OP", op, line, i - linestart, sp)); i += len(op)
        if op in "([{":
            c["depth"] += 1
        elif op in ")]}":
            c["depth"] -= 1
        elif op == ":" and lam and lam[-1][0] == len(ctx) and lam[-1][1] == c["depth"]:
            head = lam.pop()
            k = i
            while k < n and src[k] in " \t":
                k += 1
            if k < n and src[k] in "#\n":
                if src[k] == "#":
                    e = src.find("\n", k); comments[line] = (src[k:e], False, 0); k = e
                toks.append(Tok("NEWLINE", "", line, 0))
                i = k + 1; line += 1; linestart = i
                ctx.append({"depth": 0, "ind": [head[2]], "base": head[2]})
                at_start = True
    if toks and toks[-1].t != "NEWLINE":
        toks.append(Tok("NEWLINE", "", line, 0))
    for _ in ctx[-1]["ind"][1:]:
        toks.append(Tok("DEDENT", "", line, 0))
    toks.append(Tok("EOF", "", line, 0))
    return toks, comments


ASSIGN = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "**="}
BIN = [(["or", "||"],), (["and", "&&"],)]


class Parser:
    def __init__(self, src, path=""):
        self.path = path
        self.toks, self.comments = lex(src)
        self.p = 0

    # -- Hilfen
    @property
    def t(self):
        return self.toks[self.p]

    def at(self, *vs):
        return self.t.t in ("OP", "KW") and self.t.v in vs

    def nxt(self):
        t = self.toks[self.p]; self.p += 1; return t

    def eat(self, v):
        if self.at(v):
            return self.nxt()
        return None

    def need(self, v):
        if not self.at(v):
            raise ParseError(f"{self.path}:{self.t.line}: {v!r} erwartet, {self.t.v!r} ({self.t.t}) gefunden")
        return self.nxt()

    def name(self):
        if self.t.t == "NAME" or (self.t.t == "KW"):
            return self.nxt().v
        raise ParseError(f"{self.path}:{self.t.line}: Name erwartet, {self.t.v!r}")

    def newline(self):
        if self.t.t == "NEWLINE":
            self.nxt(); return
        if self.eat(";"):
            if self.t.t == "NEWLINE":
                self.nxt()
            return
        if self.p and self.toks[self.p - 1].t in ("DEDENT", "NEWLINE"):
            return  # der Block eines Lambdas am Zeilenende hat es schon verbraucht
        raise ParseError(f"{self.path}:{self.t.line}: Zeilenende erwartet, {self.t.v!r}")

    # -- Typen
    def type_(self):
        n = self.name()
        while self.eat("."):
            n += "." + self.name()
        if self.at("["):
            self.nxt(); a = [self.type_()]
            while self.eat(","):
                a.append(self.type_())
            self.need("]")
            return (n, *a)
        return n

    # -- Klassen
    def file(self):
        c = N("class", 1, name=None, extends=None, members=[], tool=False)
        self.members(c, "EOF")
        return c

    def members(self, c, stop):
        ann = []
        while self.t.t != stop:
            line = self.t.line
            if self.t.t == "NEWLINE":
                self.nxt(); continue
            if self.eat("@"):
                n = self.name(); a = []
                if self.at("("):
                    a = self.args()
                if n == "tool":
                    c.tool = True
                elif n not in ("warning_ignore", "warning_ignore_start", "warning_ignore_restore", "icon"):
                    ann.append((n, a))
                continue
            if self.eat("class_name"):
                c.name = self.name()
                if self.eat("extends"):
                    c.extends = self.ext()
                self.newline(); continue
            if self.eat("extends"):
                c.extends = self.ext(); self.newline(); continue
            if self.eat("pass"):
                self.newline(); continue
            if self.eat("signal"):
                n = self.name(); ps = self.params() if self.at("(") else []
                c.members.append(N("signal", line, name=n, params=ps)); self.newline(); continue
            if self.eat("enum"):
                n = None if self.at("{") else self.name()
                self.need("{"); vals = []
                while not self.at("}"):
                    l = self.t.line; vn = self.name(); v = None
                    if self.eat("="):
                        v = self.expr()
                    vals.append((vn, v, l))
                    if not self.eat(","):
                        break
                self.need("}"); m = N("enum", line, name=n, values=vals); m.end = self.toks[self.p - 1].line
                c.members.append(m); self.newline(); continue
            if self.eat("class"):
                n = self.name(); s = N("class", line, name=n, extends=None, members=[], tool=False)
                if self.eat("extends"):
                    s.extends = self.ext()
                self.need(":"); self.need_nl(); self.indent()
                self.members(s, "DEDENT"); s.end = self.toks[self.p - 1].line; self.nxt()
                c.members.append(s); continue
            static = bool(self.eat("static"))
            if self.eat("const"):
                n = self.name(); ty = None; v = None
                if self.eat(":="):
                    ty = ":="
                elif self.eat(":"):
                    ty = self.type_(); self.need("=")
                else:
                    self.need("=")
                v = self.expr(); m = N("const", line, name=n, type=ty, value=v); m.end = self.toks[self.p - 1].line
                c.members.append(m); self.newline(); continue
            if self.eat("var"):
                m = self.var(line); m.static = static; m.ann = ann; ann = []
                m.getter = m.setter = None
                if self.eat(":"):
                    self.accessors(m)
                else:
                    m.end = self.toks[self.p - 1].line
                    self.newline()
                c.members.append(m); continue
            if self.eat("func"):
                f = self.func(line); f.static = static; f.ann = ann; ann = []
                c.members.append(f); continue
            raise ParseError(f"{self.path}:{self.t.line}: unerwartet {self.t!r}")

    def ext(self):
        if self.t.t == "STR":
            return self.nxt().v
        n = self.name()
        while self.eat("."):
            n += "." + self.name()
        return n

    def accessors(self, m):
        self.need_nl(); self.indent()
        while self.t.t != "DEDENT":
            if self.t.t == "NEWLINE":
                self.nxt(); continue
            l = self.t.line; n = self.name()
            if n == "get":
                if self.eat("="):
                    m.getter = self.name(); self.eat(","); self.newline(); continue
                if self.at("("):
                    self.nxt(); self.need(")")
                m.getter = N("func", l, name="get", params=[], ret=None, body=self.block(), static=False)
            elif n == "set":
                if self.eat("="):
                    m.setter = self.name(); self.eat(","); self.newline(); continue
                self.need("("); pn = self.name()
                if self.eat(":"):
                    self.type_()
                self.need(")")
                m.setter = N("func", l, name="set", params=[N("param", l, name=pn, type=None, default=None)], ret=None, body=self.block(), static=False)
            else:
                raise ParseError(f"{self.path}:{l}: get/set erwartet")
        self.nxt()

    def need_nl(self):
        if self.t.t != "NEWLINE":
            raise ParseError(f"{self.path}:{self.t.line}: Zeilenende erwartet, {self.t.v!r}")
        self.nxt()

    def indent(self):
        if self.t.t != "INDENT":
            raise ParseError(f"{self.path}:{self.t.line}: Einrueckung erwartet, {self.t!r}")
        self.nxt()

    def var(self, line):
        n = self.name(); ty = None; v = None
        if self.eat(":="):
            ty = ":="; v = self.expr()
        else:
            if self.at(":") and self.toks[self.p + 1].t != "NEWLINE":
                self.nxt(); ty = self.type_()
            if self.eat("="):
                v = self.expr()
        return N("var", line, name=n, type=ty, value=v)

    def params(self):
        self.need("("); ps = []
        while not self.at(")"):
            l = self.t.line; n = self.name(); ty = None; d = None
            if self.eat(":="):
                ty = ":="; d = self.expr()
            else:
                if self.eat(":"):
                    ty = self.type_()
                if self.eat("="):
                    d = self.expr()
            ps.append(N("param", l, name=n, type=ty, default=d))
            if not self.eat(","):
                break
        self.need(")")
        return ps

    def func(self, line):
        n = self.name(); ps = self.params(); r = None
        if self.eat("->"):
            r = self.type_()
        b = self.block()
        f = N("func", line, name=n, params=ps, ret=r, body=b)
        k = self.p - 1
        while self.toks[k].t in ("NEWLINE", "DEDENT", "INDENT"):
            k -= 1
        f.end = self.toks[k].line
        return f

    def block(self):
        self.need(":")
        if self.t.t != "NEWLINE":
            out = [self.stmt_inline()]
            while self.eat(";"):
                if self.t.t == "NEWLINE":
                    break
                out.append(self.stmt_inline())
            if self.t.t == "NEWLINE":
                self.nxt()
            return out
        self.nxt(); self.indent(); out = []
        while self.t.t != "DEDENT":
            if self.t.t == "NEWLINE":
                self.nxt(); continue
            s = self.stmt()
            if s is not None:
                out.append(s)
        self.nxt()
        return out

    # -- Anweisungen
    def stmt_inline(self):
        """Anweisung ohne Zeilenende (nach `:` in derselben Zeile)."""
        return self.simple()

    def stmt(self):
        line = self.t.line
        if self.eat("@"):
            self.name()
            if self.at("("):
                self.args()
            if self.t.t == "NEWLINE":
                self.nxt()
            return None
        if self.eat("if"):
            br = [(self.expr(), self.block(), line)]; els = None; el = 0
            while True:
                if self.at("elif"):
                    l = self.nxt().line; br.append((self.expr(), self.block(), l))
                elif self.at("else"):
                    el = self.nxt().line; els = self.block(); break
                else:
                    break
            return N("if", line, branches=br, els=els, elsline=el)
        if self.eat("while"):
            c = self.expr(); return N("while", line, cond=c, body=self.block())
        if self.eat("for"):
            n = self.name(); ty = None
            if self.eat(":"):
                ty = self.type_()
            self.need("in"); it = self.expr()
            return N("for", line, var=n, type=ty, iter=it, body=self.block())
        if self.eat("match"):
            v = self.expr(); self.need(":"); self.need_nl(); self.indent(); br = []
            while self.t.t != "DEDENT":
                if self.t.t == "NEWLINE":
                    self.nxt(); continue
                l = self.t.line; ps = [self.pattern()]
                while self.eat(","):
                    ps.append(self.pattern())
                g = self.expr() if self.eat("when") else None
                br.append((ps, g, self.block(), l))
            self.nxt()
            return N("match", line, value=v, branches=br)
        s = self.simple()
        s.end = self.toks[self.p - 1].line
        self.newline()
        return s

    def pattern(self):
        l = self.t.line
        if self.eat("var"):
            return N("bind", l, name=self.name())
        if self.t.t == "NAME" and self.t.v == "_" and self.toks[self.p + 1].v in (":", ",", "when"):
            self.nxt(); return N("wild", l)
        return self.expr()

    def simple(self):
        line = self.t.line
        if self.eat("pass") or self.eat("breakpoint"):
            return N("pass", line)
        if self.eat("break"):
            return N("break", line)
        if self.eat("continue"):
            return N("continue", line)
        if self.eat("return"):
            v = None if self.t.t in ("NEWLINE", "DEDENT", "EOF") or self.at(";", ")", ",") else self.expr()
            return N("return", line, value=v)
        if self.eat("assert"):
            return N("assert", line, args=self.args())
        if self.eat("var"):
            m = self.var(line); m.k = "local"; return m
        if self.eat("const"):
            n = self.name(); ty = None
            if self.eat(":="):
                ty = ":="
            elif self.eat(":"):
                ty = self.type_(); self.need("=")
            else:
                self.need("="); ty = ":="
            return N("local", line, name=n, type=ty, value=self.expr())
        e = self.expr()
        if self.t.t == "OP" and self.t.v in ASSIGN:
            op = self.nxt().v
            return N("assign", line, target=e, op=op, value=self.expr())
        return N("expr", line, value=e)

    # -- Ausdruecke, schwaechste Bindung zuerst
    def expr(self):
        v = self.or_()
        if self.at("if"):
            l = self.nxt().line; c = self.or_(); self.need("else"); return N("tern", l, a=v, c=c, b=self.expr())
        return v

    def or_(self):
        v = self.and_()
        while self.at("or", "||"):
            l = self.nxt().line; v = N("bin", l, op="or", a=v, b=self.and_())
        return v

    def and_(self):
        v = self.not_()
        while self.at("and", "&&"):
            l = self.nxt().line; v = N("bin", l, op="and", a=v, b=self.not_())
        return v

    def not_(self):
        if self.at("not", "!"):
            l = self.nxt().line; return N("un", l, op="not", a=self.not_())
        return self.in_()

    def in_(self):
        v = self.cmp()
        while True:
            if self.at("in"):
                l = self.nxt().line; v = N("in", l, a=v, b=self.cmp(), neg=False)
            elif self.at("not") and self.toks[self.p + 1].v == "in":
                l = self.nxt().line; self.nxt(); v = N("in", l, a=v, b=self.cmp(), neg=True)
            else:
                return v

    def cmp(self):
        v = self.bitor()
        while self.at("==", "!=", "<", ">", "<=", ">="):
            o = self.nxt(); v = N("bin", o.line, op=o.v, a=v, b=self.bitor())
        return v

    def _left(ops, sub):
        def f(self):
            v = getattr(self, sub)()
            while self.at(*ops):
                o = self.nxt(); v = N("bin", o.line, op=o.v, a=v, b=getattr(self, sub)())
            return v
        return f

    bitor = _left(("|",), "bitxor")
    bitxor = _left(("^",), "bitand")
    bitand = _left(("&",), "shift")
    shift = _left(("<<", ">>"), "add")
    add = _left(("+", "-"), "mul")
    mul = _left(("*", "/", "%"), "unary")

    def unary(self):
        if self.at("-", "+", "~"):
            o = self.nxt(); return N("un", o.line, op=o.v, a=self.unary())
        return self.pow_()

    def pow_(self):
        v = self.is_as()
        if self.at("**"):
            l = self.nxt().line; return N("bin", l, op="**", a=v, b=self.unary())
        return v

    def is_as(self):
        v = self.await_()
        while True:
            if self.at("is"):
                l = self.nxt().line; neg = bool(self.eat("not")); v = N("is", l, a=v, type=self.type_(), neg=neg)
            elif self.at("as"):
                l = self.nxt().line; v = N("as", l, a=v, type=self.type_())
            else:
                return v

    def await_(self):
        if self.at("await"):
            l = self.nxt().line; return N("await", l, a=self.await_())
        return self.postfix()

    def args(self):
        self.need("("); a = []
        while not self.at(")"):
            a.append(self.expr())
            if not self.eat(","):
                break
        self.need(")")
        return a

    def postfix(self):
        v = self.atom()
        while True:
            if self.at("."):
                l = self.nxt().line; v = N("attr", l, a=v, name=self.name())
            elif self.at("("):
                l = self.t.line; v = N("call", l, f=v, args=self.args())
            elif self.at("["):
                l = self.nxt().line; i = self.expr(); self.need("]"); v = N("idx", l, a=v, i=i)
            else:
                return v

    def atom(self):
        t = self.t
        if t.t == "NUM":
            self.nxt(); return N("num", t.line, v=t.v)
        if t.t == "STR":
            self.nxt(); return N("str", t.line, v=t.v)
        if t.t == "NAME":
            self.nxt(); return N("name", t.line, v=t.v)
        if self.eat("true"):
            return N("bool", t.line, v=True)
        if self.eat("false"):
            return N("bool", t.line, v=False)
        if self.eat("null"):
            return N("null", t.line)
        if self.eat("self"):
            return N("self", t.line)
        if self.eat("super"):
            return N("super", t.line)
        if self.eat("preload"):
            return N("preload", t.line, args=self.args())
        if self.eat("("):
            e = self.expr(); self.need(")"); return N("paren", t.line, a=e)
        if self.eat("["):
            a = []
            while not self.at("]"):
                a.append(self.expr())
                if not self.eat(","):
                    break
            self.need("]"); n = N("array", t.line, items=a); n.end = self.toks[self.p - 1].line; return n
        if self.eat("{"):
            a = []
            while not self.at("}"):
                k = self.expr()
                if self.eat("="):
                    k = N("str", k.line, v=k.v)
                else:
                    self.need(":")
                a.append((k, self.expr()))
                if not self.eat(","):
                    break
            self.need("}"); n = N("dict", t.line, items=a); n.end = self.toks[self.p - 1].line; return n
        if self.eat("func"):
            if self.t.t == "NAME":
                self.nxt()
            ps = self.params(); r = None
            if self.eat("->"):
                r = self.type_()
            return N("lambda", t.line, params=ps, ret=r, body=self.block())
        if self.eat("$"):
            if self.t.t == "STR":
                return N("getnode", t.line, v=self.nxt().v)
            p = self.name()
            while self.eat("/"):
                p += "/" + self.name()
            return N("getnode", t.line, v=p)
        raise ParseError(f"{self.path}:{t.line}: Ausdruck erwartet, {t!r}")


def parse(path):
    with open(path, encoding="utf-8-sig") as f:
        p = Parser(f.read(), path)
    c = p.file(); c.comments = p.comments; c.path = path
    return c


if __name__ == "__main__":
    import glob, sys, collections
    sys.stdout.reconfigure(encoding="utf-8")
    bad = 0; kinds = collections.Counter()
    for f in sorted(g for a in sys.argv[1:] for g in glob.glob(a, recursive=True)):
        try:
            c = parse(f)
        except (ParseError, IndexError, ValueError) as e:
            bad += 1; print("FEHLER", f, e); continue
        stack = [c]
        while stack:
            x = stack.pop()
            if isinstance(x, N):
                kinds[x.k] += 1; stack += [v for a, v in x.__dict__.items() if a != "comments"]
            elif isinstance(x, (list, tuple)):
                stack += x
    print("Fehler:", bad, dict(kinds))
