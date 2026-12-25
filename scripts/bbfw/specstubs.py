#!/usr/bin/env python3
"""TASK.md 16.6 stage 1: typestate spec of the BlackBox framework as a patch over stubgen output.

specstubs.py GEN OUT -- copies GEN/*.def to OUT and adds to Models.def, Views.def, Stores.def:
  * per-object ghost counters: read-only fields `obvScripts-`, `obvMods-` of Models.Model and Views.View
    that exist only in the stub; BeginScript/BeginModification increment the counter of their model/view,
    EndScript/EndModification require it > 0 and decrement;
  * Stores.Reader/Writer protocol over the real exported field `rider-`: ConnectTo(f) ensures
    (rider # NIL) = (f # NIL); Read*/Write*/SetPos/Pos/ReadStore/TurnIntoAlien require rider # NIL.
The layer `.ann` cannot carry this (no ghost variables, method contracts are not carried into `.def`),
see docs/findings/bbfw_typestate.md."""
import os, re, shutil, sys

GEN, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(GEN):
    if f.endswith(".def"):
        shutil.copyfile(os.path.join(GEN, f), os.path.join(OUT, f))

TAG = "(* bbfw typestate spec, scripts/bbfw/specstubs.py *)"

def patch_counters(mod, typ, sarg, marg):
    """per-object ghost counters: fields obvScripts-, obvMods- of Models.Model / Views.View (stub only;
    stub contracts can not name module variables).  sarg/marg -- parameter name of the object in
    BeginScript/EndScript and BeginModification/EndModification."""
    p = os.path.join(OUT, mod + ".def")
    s = open(p).read()
    s, n = re.subn(r"(\n    %s = POINTER TO ABSTRACT RECORD \( [^)]*\) [^\n]*?)END;" % typ,
                   r"\1obvScripts- : INTEGER ; obvMods- : INTEGER ; END; " + TAG, s)
    assert n == 1, (mod, typ)
    def add(name, c):
        nonlocal s
        m = re.search(r"\n  PROCEDURE %s \([^\n]*\);\n" % name, s)
        assert m, (mod, name)
        s = s[:m.end()] + c + s[m.end():]
    x, y = sarg, marg
    # the counter is never negative (End requires > 0), so Begin leaves it > 0
    # pure typestate: m = NIL is the framework's own trap 20, not part of the protocol
    # a stub frame `modifies: m^.obvScripts` is coarsened to the whole heap by the client, so each
    # contract also says that the other counter is unchanged
    S, M = "obvScripts", "obvMods"
    def same(v, f): return "(%s.%s = old(%s.%s))" % (v, f, v, f)
    add("BeginScript", "    (*@ ensures: (%s = NIL) OR ((%s.%s = old(%s.%s) + 1) & (%s.%s > 0) & %s) *)\n" % (x, x, S, x, S, x, S, same(x, M)))
    add("EndScript", "    (*@ requires: (%s = NIL) OR (%s.%s > 0) *)\n    (*@ ensures: (%s = NIL) OR ((%s.%s = old(%s.%s) - 1) & %s) *)\n" % (x, x, S, x, x, S, x, S, same(x, M)))
    add("BeginModification", "    (*@ ensures: (%s = NIL) OR ((%s.%s = old(%s.%s) + 1) & (%s.%s > 0) & %s) *)\n" % (y, y, M, y, M, y, M, same(y, S)))
    add("EndModification", "    (*@ requires: (%s = NIL) OR (%s.%s > 0) *)\n    (*@ ensures: (%s = NIL) OR ((%s.%s = old(%s.%s) - 1) & %s) *)\n" % (y, y, M, y, y, M, y, M, same(y, S)))
    # a string constant passed to a value parameter of type Stores.OpName (ARRAY 64 OF CHAR) is skipped
    # by the verifier ("argument type"); for the caller a value open array is the same
    s = re.sub(r"(\n  PROCEDURE \w+ \([^\n]*?)\bname : Stores \. OpName", r"\1name : ARRAY OF CHAR", s)
    open(p, "w").write(s)

def patch_stores():
    p = os.path.join(OUT, "Stores.def")
    lines = open(p).read().split("\n")
    out = []
    for l in lines:
        out.append(l)
        m = re.match(r"  PROCEDURE (Reader|Writer)_(\w+) \( VAR (\w+) :", l)
        if not m:
            continue
        kind, meth, v = m.groups()
        if meth == "ConnectTo":
            # the framework's own precondition is ASSERT(rd.rider = NIL, 20) for f # NIL, but the verifier does
            # not model that CP zeroes pointers in local variables (VAR rd: Stores.Reader), so every local
            # reader would FAIL here; the requires is left out (docs/findings/bbfw_typestate.md)
            out.append("    (*@ ensures: (%s.rider # NIL) = (f # NIL) *)" % v)
        elif re.match(r"(Read|Write|SetPos|Pos|TurnIntoAlien)", meth):
            out.append("    (*@ requires: %s.rider # NIL *)" % v)
            out.append("    (*@ ensures: %s.rider # NIL *)" % v)
    s = "\n".join(out)
    s = s.replace("\n  TYPE\n", "\n  " + TAG + "\n  TYPE\n", 1)
    open(p, "w").write(s)

patch_counters("Models", "Model", "m", "m")
patch_counters("Views", "View", "v", "v")
patch_stores()
