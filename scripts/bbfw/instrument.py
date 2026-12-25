#!/usr/bin/env python3
"""TASK.md 16.6 stage 1: balance check of scripts/modifications in client copies.

instrument.py SRC DST -- copies the CP module SRC to DST.  In every procedure whose own body calls
Models./Views. BeginScript or BeginModification on a simple designator E (identifiers and dots), the
per-object ghost counter of the spec stubs (scripts/bbfw/specstubs.py: E.obvScripts / E.obvMods) is
saved right before the first Begin on E (locals obvK<i>, flag obvF<i>) and checked before each RETURN
of the body and before its final END:
    ASSERT(~obvF<i> OR (E = NIL) OR (E.obvScripts = obvK<i>), 151)   Models scripts
    152 Models modifications, 153 Views scripts, 154 Views modifications.
Specs can not name imported variables and stub contracts can not name stub module variables
(`unknown identifier`), hence the per-object field and the exit condition written as code.  All
insertions are on the same line, so line numbers in FAILs are those of the original.
Prints "Proc:E:kind" for each instrumented key and "skip Proc:expr" for Begin on a non-designator."""
import re, sys

src, dst = sys.argv[1], sys.argv[2]
s = open(src, encoding="utf-8").read()

def mask(t):
    """same length, comments (nested) and strings replaced by spaces (newlines kept)"""
    out = list(t); i = 0; n = len(t); depth = 0
    while i < n:
        if t.startswith("(*", i):
            depth += 1; out[i] = out[i+1] = " "; i += 2; continue
        if depth and t.startswith("*)", i):
            depth -= 1; out[i] = out[i+1] = " "; i += 2; continue
        if depth:
            if t[i] != "\n": out[i] = " "
            i += 1; continue
        if t[i] in "\"'":
            q = t[i]; j = t.index(q, i + 1)
            for k in range(i, j + 1): out[k] = " "
            i = j + 1; continue
        i += 1
    return "".join(out)

# text after `END Module.` is free (Std/Cmds.cp has notes with apostrophes there): mask only up to it
mn = re.search(r"\bMODULE\s+(\w+)", s).group(1)
ends = [x.end() for x in re.finditer(r"\bEND\s+%s\s*\." % mn, s)]
cut = ends[-1] if ends else len(s)
m = mask(s[:cut]) + "".join(c if c == "\n" else " " for c in s[cut:])
imp = re.search(r"\bIMPORT\b([^;]*);", m).group(1)
mods = [x.strip() for x in imp.split(",")]
names = [x.split(":=")[0].strip() for x in mods]
reals = [x.split(":=")[-1].strip() for x in mods]
if "Models" not in reals and "Views" not in reals:
    open(dst, "w", encoding="utf-8").write(s); sys.exit(0)
aliases = sorted(names[reals.index(l)] for l in ("Models", "Views") if l in reals)
libof = {names[reals.index(l)]: l for l in ("Models", "Views") if l in reals}
call = re.compile(r"\b(%s)\s*\.\s*(BeginScript|BeginModification)\s*\(" % "|".join(aliases))
CODE = {("Models", "BeginScript"): 151, ("Models", "BeginModification"): 152,
        ("Views", "BeginScript"): 153, ("Views", "BeginModification"): 154}
FIELD = {"BeginScript": "obvScripts", "BeginModification": "obvMods"}

def args_at(t, i):
    """t[i] = '(' -> list of top-level argument strings (masked text)"""
    d = 0; out = []; st = i + 1
    for k in range(i, len(t)):
        c = t[k]
        if c == "(": d += 1
        elif c == ")":
            d -= 1
            if d == 0:
                out.append(t[st:k]); return out
        elif c == "," and d == 1:
            out.append(t[st:k]); st = k + 1

edits = []
report = []
for pm in re.finditer(r"\bPROCEDURE\b(\s*\^)?", m):
    if pm.group(1):
        continue
    k = pm.end()
    while m[k].isspace(): k += 1
    if m[k] == "(":
        k = m.index(")", k) + 1
    nm = re.compile(r"\s*([A-Za-z]\w*)").match(m, k)
    if not nm:
        continue
    name = nm.group(1)
    d = 0; h = nm.end()
    while True:
        c = m[h]
        if c == "(": d += 1
        elif c == ")": d -= 1
        elif c == ";" and d == 0: break
        h += 1
    if re.search(r"\b(ABSTRACT|EMPTY)\b", m[pm.start():h]):
        continue
    endm = re.compile(r"\bEND\s+%s\s*;" % re.escape(name)).search(m, h)
    if not endm:
        continue
    seg = m[h:endm.start()]
    bs = [x.start() for x in re.finditer(r"\bBEGIN\b", seg)]
    if not bs:
        continue
    body0 = h + bs[-1]
    keys = []
    for c in call.finditer(m, body0, endm.start()):
        lib = libof[c.group(1)]; op = c.group(2)
        a = args_at(m, c.end() - 1)
        e = (a[0] if op == "BeginScript" else a[1]).strip()
        e = re.sub(r"\s+", "", e)
        if not re.fullmatch(r"[A-Za-z]\w*(\.[A-Za-z]\w*)*", e):
            report.append("skip %s:%s" % (name, e)); continue
        key = (lib, op, e)
        if key not in keys:
            keys.append(key)
        i = keys.index(key)
        edits.append((c.start(), "IF ~obvF%d & (%s # NIL) THEN obvK%d := %s.%s; obvF%d := TRUE END; "
                      % (i, e, i, e, FIELD[op], i)))
    if not keys:
        continue
    n = len(keys)
    decl = " VAR %s: INTEGER; %s: BOOLEAN;" % (", ".join("obvK%d" % i for i in range(n)),
                                              ", ".join("obvF%d" % i for i in range(n)))
    snap = " " + " ".join("obvF%d := FALSE;" % i for i in range(n))
    chk = " ".join("ASSERT(~obvF%d OR (%s = NIL) OR (%s.%s = obvK%d), %d);"
                   % (i, e, e, FIELD[op], i, CODE[(lib, op)]) for i, (lib, op, e) in enumerate(keys)) + " "
    edits.append((h + 1, decl))
    edits.append((body0 + len("BEGIN"), snap))
    for r in re.finditer(r"\bRETURN\b", m[body0:endm.start()]):
        edits.append((body0 + r.start(), chk))
    edits.append((endm.start(), "; " + chk))
    report += ["%s:%s:%s.%s" % (name, e, lib, op) for lib, op, e in keys]

for pos, txt in sorted(edits, key=lambda e: -e[0]):
    s = s[:pos] + txt + s[pos:]
open(dst, "w", encoding="utf-8").write(s)
print("\n".join(report))
