#!/usr/bin/env python3
"""LEGACY (ADR 0011, ADR 0012 п. 21): порт на CP — `bin/obv stubgen ROOT OUTDIR Module...` (bb/Obv/Mod/StubGen.cp),
вывод байт в байт тот же (сверено на всех 1277 модулях active_bb); скрипт оставлен как эталон.

Заглушки DEFINITION из исходников Component Pascal (active_bb), docs/findings/active_bb.md.

  python3 -I scripts/cp_stubgen.py ROOT OUTDIR Module...   # и всё, что они импортируют (транзитивно)

ROOT — дерево BlackBox (только чтение). Модуль ищется по правилу BlackBox: первое слово имени —
подсистема (TextModels -> Text/Mod/Models.cp), имя из одного слова — System; варианты Mod64, затем Mod
(ModActive/Mod64Active — если в Mod нет). Заглушка: CONST (все, и TRUE/FALSE модуля), TYPE (все — на закрытые
ссылаются экспортные заголовки; поля записей без метки экспорта выброшены; флаг [union] остаётся — ADR 0012
п. 34), экспортные VAR, заголовки процедур (без методов, [code] и опережающих объявлений).
Контрактов нет: вызов такой процедуры — без предусловий, с хавоком (ObvVc.HavocImportedState в CP).
Скрипт — инструмент разработчика; гейт читает только готовые .def (без Python).

РАСХОЖДЕНИЕ (ADR 0012 п. 58): порт на CP теперь переносит контракты из исходника ((*@ *) и ASSERT 20..59/60..99,
заголовок заглушки тогда другой), ищет сначала ROOT/M.cp и понимает --imports-of=FILE; здесь этого нет. На
исходниках без контрактов вывод по-прежнему байт в байт тот же.
"""
import os
import re
import sys

VARIANTS = ["Mod64", "Mod", "Mod64Active", "ModActive"]


def find_source(root, name):
    words = re.findall(r"[A-Z][a-z0-9_]*|[A-Z]+(?![a-z])", name)
    cands = []
    for k in range(1, len(words)):
        sub = "".join(words[:k])
        rest = name[len(sub):]
        cands.append((sub, rest))
    cands.append(("System", name))
    for sub, rest in cands:
        for v in VARIANTS:
            p = os.path.join(root, sub, v, rest + ".cp")
            if os.path.isfile(p):
                return p
    return None


TOK = re.compile(r"""\s+|(\(\*)|("[^"]*"|'[^']*')|([A-Za-z_][A-Za-z0-9_]*)|([0-9][0-9A-Fa-f]*(?:\.(?!\.)[0-9]*(?:[EeDd][+-]?[0-9]+)?|[HXLR])?)|(:=|<=|>=|\.\.|[^\sA-Za-z0-9_])""")


def tokenize(text):
    toks = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith("(*", i):
            depth, i = 1, i + 2
            while i < n and depth > 0:
                if text.startswith("(*", i):
                    depth += 1; i += 2
                elif text.startswith("*)", i):
                    depth -= 1; i += 2
                else:
                    i += 1
            continue
        m = TOK.match(text, i)
        if not m:
            toks.append(text[i]); i += 1; continue
        s = m.group(0)
        i = m.end()
        if s.strip():
            toks.append(s)
    return toks


class P:
    def __init__(self, toks):
        self.t = toks; self.i = 0

    def peek(self, k=0):
        j = self.i + k
        return self.t[j] if j < len(self.t) else ""

    def next(self):
        s = self.peek(); self.i += 1; return s


def until_semicolon(p):
    """лексемы до ';' на нулевой глубине (RECORD..END, скобки)"""
    out, depth = [], 0
    while p.peek() != "":
        s = p.peek()
        if depth == 0 and s == ";":
            p.next(); return out
        if s in ("(", "[", "{") or s == "RECORD":
            depth += 1
        elif s in (")", "]", "}") or s == "END":
            depth -= 1
        out.append(p.next())
    return out


def filter_type(toks):
    """поля записей без метки экспорта выбрасываются"""
    out, i = [], 0
    while i < len(toks):
        s = toks[i]
        if s == "RECORD":
            out.append(s); i += 1
            if i < len(toks) and toks[i] == "[":  # флаг записи [untagged], [union], ["{GUID}"]
                while toks[i] != "]":
                    out.append(toks[i]); i += 1
                out.append(toks[i]); i += 1
            if i < len(toks) and toks[i] == "(":
                while toks[i] != ")":
                    out.append(toks[i]); i += 1
                out.append(toks[i]); i += 1
            # поля до END этой записи
            while i < len(toks) and toks[i] != "END":
                if toks[i] == ";":
                    i += 1; continue
                names = []
                while toks[i] != ":":
                    if re.match(r"[A-Za-z_]", toks[i]):
                        exp = i + 1 < len(toks) and toks[i + 1] in ("*", "-")
                        if exp:
                            names.append(toks[i] + toks[i + 1])
                    i += 1
                i += 1
                ft, depth = [], 0
                while i < len(toks) and not (depth == 0 and toks[i] in (";", "END")):
                    if toks[i] in ("(", "[") or toks[i] == "RECORD":
                        depth += 1
                    elif toks[i] in (")", "]") or toks[i] == "END":
                        depth -= 1
                    ft.append(toks[i]); i += 1
                if names:
                    out += [", ".join(names), ":"] + filter_type(ft) + [";"]
            out.append("END"); i += 1
        else:
            out.append(s); i += 1
    return out


def noflags(toks):
    """системные флаги [ccall], [nil], [untagged], ["имя"] выбрасываются"""
    out, i = [], 0
    while i < len(toks):
        if toks[i] == "[" and i + 2 < len(toks) and toks[i + 2] == "]" and not re.match(r"^[0-9]", toks[i + 1]) \
                and toks[i + 1] != "union":  # [union] остаётся: перекрытие полей, запись без полей (ObvO7Parse)
            i += 3; continue
        out.append(toks[i]); i += 1
    return out


def skip_body(p, name):
    while p.peek() != "":
        if p.peek() == "END" and p.peek(1) == name and p.peek(2) == ";":
            p.i += 3; return
        p.next()


def gen(path):
    toks = tokenize(open(path, encoding="utf-8", errors="replace").read())
    p = P(toks)
    assert p.next() == "MODULE"
    name = p.next()
    foreign = p.peek() == "["
    while p.next() != ";":
        pass
    imports, consts, types, vars_, procs = [], [], [], [], []
    if p.peek() == "IMPORT":
        p.next()
        imp = until_semicolon(p)
        cur = []
        for s in imp + [","]:
            if s == ",":
                if cur:
                    imports.append(cur)
                cur = []
            else:
                cur.append(s)
    section = None
    while p.peek() not in ("", "BEGIN", "CLOSE") and not (p.peek() == "END" and p.peek(1) == name):
        s = p.peek()
        if s in ("CONST", "TYPE", "VAR"):
            section = p.next(); continue
        if s == "PROCEDURE":
            p.next(); section = None
            flags = []
            while p.peek() == "[":
                while True:
                    x = p.next(); flags.append(x)
                    if x == "]":
                        break
            fwd = p.peek() == "^"
            if fwd:
                p.next()
            method = p.peek() == "("
            recv = []
            if method:
                depth = 0
                while True:
                    x = p.next(); recv.append(x)
                    if x == "(":
                        depth += 1
                    elif x == ")":
                        depth -= 1
                        if depth == 0:
                            break
            pname = p.next()
            exported = p.peek() in ("*", "-")
            if exported:
                p.next()
            hdr = until_semicolon(p)
            # атрибуты: , NEW, ABSTRACT, EMPTY, EXTENSIBLE
            attrs = set()
            while len(hdr) >= 2 and hdr[-2] == "," and hdr[-1] in ("NEW", "ABSTRACT", "EMPTY", "EXTENSIBLE"):
                attrs.add(hdr[-1]); hdr = hdr[:-2]
            code = "code" in flags
            nobody = fwd or "ABSTRACT" in attrs or "EMPTY" in attrs or foreign or code
            if not nobody:
                skip_body(p, pname)
            if exported and not method and not fwd and not code:
                procs.append("PROCEDURE " + pname + " " + " ".join(noflags(hdr)) + ";")
            elif exported and method and not fwd:
                # метод T.M — псевдопроцедура T_M(приёмник; …): тип результата для ObvVc.MethodResultType
                inner = recv[1:-1]
                tname = inner[-1]
                h = noflags(hdr)
                if h and h[0] == "(":
                    if h[1] == ")":
                        h = ["("] + inner + h[1:]
                    else:
                        h = ["("] + inner + [";"] + h[1:]
                else:
                    h = ["("] + inner + [")"] + h
                procs.append("PROCEDURE " + tname + "_" + pname + " " + " ".join(h) + ";")
            continue
        if section is None:
            p.next(); continue
        if section == "CONST":
            n = p.next(); exp = p.peek() == "*"
            if p.peek() in ("*", "-"):
                p.next()
            body = until_semicolon(p)
            consts.append(n + " " + " ".join(body) + ";")	# и закрытые: на них ссылаются экспортные типы; TRUE/FALSE тоже (WinApi.TRUE = 1)
        elif section == "TYPE":
            n = p.next(); exp = p.peek() in ("*", "-")
            if exp:
                p.next()
            body = until_semicolon(p)
            # и закрытые: на них ссылаются экспортные типы и заголовки (WString в GLib.g_utf16_to_utf8)
            types.append(n + " " + " ".join(noflags(filter_type(body))) + ";")
        else:
            names = []
            while p.peek() != ":":
                x = p.next()
                if re.match(r"[A-Za-z_]", x) and p.peek() in ("*", "-"):
                    names.append(x)
                if x == "[":
                    while p.next() != "]":
                        pass
            p.next()
            body = until_semicolon(p)
            if names:
                vars_.append(", ".join(names) + ": " + " ".join(noflags(filter_type(body))) + ";")
    real = []
    for imp in imports:
        real.append(imp[-1])
    out = ["DEFINITION " + name + ";",
           "  (* сгенерировано scripts/cp_stubgen.py из active_bb " + os.path.relpath(path, ROOT) +
           "; без контрактов *)"]
    if imports:
        out.append("  IMPORT " + ", ".join(" ".join(i) for i in imports) + ";")
    if consts:
        out.append("  CONST"); out += ["    " + c for c in consts]
    if types:
        out.append("  TYPE"); out += ["    " + c for c in types]
    if vars_:
        out.append("  VAR"); out += ["    " + c for c in vars_]
    out += ["  " + c for c in procs]
    out.append("END " + name + ".")
    return name, "\n".join(out) + "\n", real


if __name__ == "__main__":
    ROOT, OUT = sys.argv[1], sys.argv[2]
    todo = list(sys.argv[3:]); done = set(); missing = []
    while todo:
        m = todo.pop()
        if m in done or m == "SYSTEM":
            continue
        done.add(m)
        src = find_source(ROOT, m)
        if src is None:
            missing.append(m); continue
        try:
            name, text, deps = gen(src)
        except Exception as e:  # noqa
            print("stubgen: %s: %s" % (m, e), file=sys.stderr); continue
        dst = os.path.join(OUT, m + ".def")
        if not os.path.exists(dst) or "cp_stubgen.py" in open(dst, encoding="utf-8").read():
            with open(dst, "w", encoding="utf-8") as f:
                f.write(text)
        todo += deps
    if missing:
        print("stubgen: no source: " + " ".join(sorted(missing)), file=sys.stderr)
