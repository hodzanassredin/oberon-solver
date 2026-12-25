#!/usr/bin/env python3
"""report.py OUT -- typestate obligations of scripts/bbfw/run.sh: every FAIL/UNKNOWN whose position is
an instrumented exit check (ASSERT 151..154) or a call of a spec'd framework procedure
(Begin/End Script/Modification, Stores.Reader/Writer methods).  Writes OUT/typestate.tsv."""
import os, re, sys
OUT = sys.argv[1]
rows = []
mods = 0; tot = [0, 0, 0]; nbal = nend = nrw = 0
procs = []  # (module, proc, status)
for l in open(os.path.join(OUT, "runs.tsv")):
    f, rc, total = (l.rstrip("\n").split("\t") + ["", ""])[:3]
    m = re.match(r"Total: (\d+) proved, (\d+) failed, (\d+) unknown", total)
    if m:
        for i in range(3): tot[i] += int(m.group(i + 1))
    key = f.replace("/", "_").replace(".", "_")
    if not total.startswith("Total:"):
        print("not checked: %s (rc %s)" % (f, rc)); continue
    mods += 1
    txt = open(os.path.join(OUT, "out", key + ".txt"), errors="replace").read().split("\n")
    src = open(os.path.join(OUT, "src", f), errors="replace").read().split("\n")
    keys = os.path.join(OUT, "out", key + ".keys")
    out_all = "\n".join(txt)
    for pn in sorted({l.split(":")[0] for l in open(keys) if l.strip() and not l.startswith("skip")} if os.path.exists(keys) else []):
        sk = re.search(r"SKIPPED (\w+_)?%s: ([^(\n]*)" % pn, out_all)
        procs.append((f, pn, "skipped: " + sk.group(2).strip() if sk else "checked"))
    whole = "\n".join(src)
    nbal += whole.count("ASSERT(~obvF")
    nend += len(re.findall(r"\b(Models|Views)\.(EndScript|EndModification)\s*\(", whole))
    rws = set(m.group(2) for m in re.finditer(r"([(;,]|VAR)\s*(\w+)\s*:\s*Stores\.(Reader|Writer)\b", whole))
    for v in rws:
        nrw += len(re.findall(r"\b%s\.(ConnectTo|SetPos|Pos|Read\w*|Write\w*|TurnIntoAlien)\s*\(" % v, whole))
    proc = ""
    for i, t in enumerate(txt):
        pm = re.match(r"  (\S+)$", t)
        if pm: proc = pm.group(1)
        mm = re.match(r"\s+(FAIL|UNKNOWN)\s+\S+?:(\d+):(\d+)\s+(.*)", t)
        if not mm: continue
        st, ln, col, what = mm.group(1), int(mm.group(2)), int(mm.group(3)), mm.group(4)
        line = src[ln - 1]; at = line[col - 1:]
        kind = None
        if what.startswith("ASSERT") :
            am = re.match(r"ASSERT\(~obvF\d+ OR \(([\w.]+) = NIL\) OR \([\w.]+\.(obv\w+) = obvK\d+\), (\d+)\)", at)
            if am: kind = "balance %s %s(%s)" % (am.group(3), am.group(2), am.group(1))
        elif what.startswith("precondition of callee"):
            fm = re.match(r"(Models|Views)\.(EndScript|EndModification)\b", at)
            if fm:
                kind = "pre %s.%s" % fm.groups()
            else:
                # receiver of a Stores.Reader/Writer method: the call starts at the receiver name
                # (the column of a method call is that of the dot after the receiver)
                if at.startswith("."):
                    rv = re.search(r"(\w+)$", line[:col - 1])
                    at = (rv.group(1) if rv else "") + at
                rm = re.match(r"(\w+)\.(ConnectTo|SetPos|Pos|Read\w*|Write\w*|TurnIntoAlien)\s*\(", at)
                # declared as Stores.Reader/Writer in this procedure (heading or VAR) -- nearest PROCEDURE above
                p0 = max(j for j in range(ln) if re.search(r"\bPROCEDURE\b", src[j]))
                decl = "\n".join(src[p0:ln])
                if rm and re.search(r"[(;,\s]%s\s*(,[^;:]*)?:\s*Stores\.(Reader|Writer)\b" % rm.group(1), decl):
                    kind = "pre Stores.%s" % rm.group(2)
        if kind:
            reason = txt[i + 1].strip() if i + 1 < len(txt) else ""
            # first-pass class; every row was then checked by hand (docs/findings/bbfw_typestate.md)
            if kind.startswith("pre Stores"):
                p0 = max(j for j in range(ln) if re.search(r"\bPROCEDURE\b", src[j]))
                head = src[p0]
                cls = "reader from caller" if re.search(r"VAR\s+\w+\s*:\s*Stores\.(Reader|Writer)", head) else "check"
            elif "over-approximation" in reason:
                cls = "frame: stub without contract"
            elif "budget" in reason:
                cls = "budget"
            elif st == "FAIL":
                cls = "frame: method call by contract"
            else:
                cls = "check"
            rows.append((f, ln, proc, st, kind, cls, reason[:160]))
with open(os.path.join(OUT, "typestate.tsv"), "w") as o:
    for r in rows: o.write("\t".join(map(str, r)) + "\n")
nf = sum(1 for r in rows if r[3] == "FAIL"); nu = len(rows) - nf
from collections import Counter
bad = {(r[0], r[2].split("_")[-1]) for r in rows}
with open(os.path.join(OUT, "procs.tsv"), "w") as o:
    for f, pn, st in procs:
        if st == "checked":
            st = "typestate FAIL/UNKNOWN" if (f, pn) in bad else "proved"
        o.write("%s\t%s\t%s\n" % (f, pn, st))
        print("  proc %s %s: %s" % (f, pn, st))
for (c, st), n in sorted(Counter((r[5], r[3]) for r in rows).items()):
    print("  %-32s %-7s %d" % (c, st, n))
print("typestate obligation sites: %d exit checks, %d End calls, %d Stores.Reader/Writer calls" % (nbal, nend, nrw))
print("modules %d; all obligations %d proved / %d failed / %d unknown; typestate FAIL %d, UNKNOWN %d"
      % (mods, tot[0], tot[1], tot[2], nf, nu))
