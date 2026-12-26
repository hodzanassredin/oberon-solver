#!/usr/bin/env python3
"""TASK.md 16.6 stages 1-2: typestate spec of the BlackBox framework as a patch over stubgen output.

specstubs.py GEN OUT -- copies GEN/*.def to OUT and adds to Models.def, Views.def, Stores.def:
  * per-object ghost counters: read-only fields `obvScripts-`, `obvMods-` of Models.Model and Views.View
    that exist only in the stub; BeginScript/BeginModification increment the counter of their model/view,
    EndScript/EndModification require it > 0 and decrement;
  * Stores.Reader/Writer protocol over the real exported field `rider-`: ConnectTo(f) ensures
    (rider # NIL) = (f # NIL) and requires (f = NIL) OR (rider = NIL) (the framework's ASSERT 20);
    Read*/Write*/SetPos/Pos/ReadStore/TurnIntoAlien require rider # NIL;
  * the counters are spec-only: `(*@ ghost field Model.obvScripts: spec *)` etc. (typestate.md 4.1), so foreign
    code whose contract does not name them keeps them;
  * controller fields exported read-only (`form-`, `text-`, `view-` of FormControllers/TextControllers.Controller)
    are written only by their module while a controller is initialized (InitView2, reached through
    Containers.Controller.InitView): `(*@ init field Controller.form: InitView2, InitView *)` (trusted, stage 2);
  * every stub method Internalize/Externalize(2) of every module and Views.ReadView/WriteView/ReadFont/WriteFont
    require and ensure rd.rider # NIL / wr.rider # NIL (a client override inherits it, formal-module.md 11).
  * Views.Frame lifecycle (stage 5): spec-only field `obvOpen-` (1 -- open; the framework's private `state`):
    the frame handed to View.Restore/RestoreMarks/HandleViewMsg/HandleCtrlMsg is open and stays open (overrides
    inherit it); Views procedures that ASSERT(f.state = open, 21) require it; ThisFrame/FrameAt/RootOf give an open
    frame (or NIL); RemoveFrame closes the removed frame (a RootFrame is obscured instead, still open).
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
    # spec-only fields: foreign code (stubs without contract, methods by contract) keeps them unless its
    # contract names them (typestate.md 4.1)
    s, n = re.subn(r"\n  TYPE\n", "\n  (*@ ghost field %s.obvScripts: spec *)\n  (*@ ghost field %s.obvMods: spec *)\n  TYPE\n" % (typ, typ), s, count=1)
    assert n == 1, (mod, "TYPE")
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
            # the framework's own precondition ASSERT(rd.rider = NIL, 20) for f # NIL (local CP pointers are NIL)
            out.append("    (*@ requires: (f = NIL) OR (%s.rider = NIL) *)" % v)
            out.append("    (*@ ensures: (%s.rider # NIL) = (f # NIL) *)" % v)
        elif re.match(r"(Read|Write|SetPos|Pos|TurnIntoAlien)", meth):
            out.append("    (*@ requires: %s.rider # NIL *)" % v)
            out.append("    (*@ ensures: %s.rider # NIL *)" % v)
    s = "\n".join(out)
    s = s.replace("\n  TYPE\n", "\n  " + TAG + "\n  TYPE\n", 1)
    open(p, "w").write(s)

def patch_internalize():
    """the framework hands Internalize/Externalize (and Internalize2/Externalize2) a connected reader/writer; an
    override in a client inherits the requires of the nearest imported ancestor (formal-module.md 11), so every
    such stub method of every module gets it"""
    for f in sorted(os.listdir(OUT)):
        if not f.endswith(".def"):
            continue
        p = os.path.join(OUT, f)
        lines = open(p).read().split("\n"); out = []; n = 0
        for l in lines:
            out.append(l)
            m = re.match(r"  PROCEDURE \w+_(Internalize|Externalize)2? \( \w+ : \w+ ; VAR (\w+) : (Stores \. )?(Reader|Writer) \);", l)
            if not m and f == "Views.def":	# Views.ReadView/WriteView/ReadFont/WriteFont read and write through rd/wr
                m = re.match(r"  PROCEDURE ()(?:Read|Write)(?:View|Font) \( VAR (\w+) : (Stores \. )(Reader|Writer) ;", l)
            if m and (m.group(3) or f == "Stores.def"):
                # nothing but ConnectTo changes the rider: a super call (s.Internalize^(rd)) leaves it connected
                out.append("    (*@ requires: %s.rider # NIL *)" % m.group(2))
                out.append("    (*@ ensures: %s.rider # NIL *)" % m.group(2)); n += 1
        if n:
            open(p, "w").write("\n".join(out))

def patch_init_fields(mod, fields):
    """read-only controller fields written only by initialization (ObvStubs.initFields, TASK.md 16.6)"""
    p = os.path.join(OUT, mod + ".def")
    if not os.path.exists(p):
        return
    s = open(p).read()
    ann = "".join("  (*@ init field Controller.%s: InitView2, InitView *)\n" % f for f in fields)
    s, n = re.subn(r"\n  TYPE\n", "\n" + ann + "  TYPE\n", s, count=1)
    assert n == 1, (mod, "TYPE")
    open(p, "w").write(s)

def patch_frame():
    """Views.Frame lifecycle over a spec-only field obvOpen- (docs/findings/bbfw_stores.md)"""
    p = os.path.join(OUT, "Views.def")
    s = open(p).read()
    s, n = re.subn(r"(\n    Frame = POINTER TO ABSTRACT RECORD \( Ports \. Frame \) [^\n]*?)END;", r"\1obvOpen- : INTEGER ; END; " + TAG, s)
    if n == 0:
        return
    s = re.sub(r"\n  TYPE\n", "\n  (*@ ghost field Frame.obvOpen: spec *)\n  TYPE\n", s, count=1)
    def op(v): return "((%s = NIL) OR (%s.obvOpen = 1))" % (v, v)
    def add(name, c):
        nonlocal s
        m = re.search(r"\n  PROCEDURE %s \([^\n]*\)( : \w+)?;\n" % name, s)
        if m:
            s = s[:m.end()] + c + s[m.end():]
    keep = lambda v: "    (*@ requires: %s *)\n    (*@ ensures: %s *)\n" % (op(v), op(v))
    for meth in ("View_Restore", "View_RestoreMarks", "View_HandleViewMsg", "View_HandleCtrlMsg"):
        add(meth, keep("f"))
    for name in ("RootOf", "IsPrinterFrame", "BroadcastModelMsg", "BroadcastViewMsg", "ForwardCtrlMsg"):
        add(name, keep("f"))
    for name in ("InstallFrame", "RemoveFrames"):
        add(name, keep("host"))
    for name in ("ThisFrame", "FrameAt"):
        add(name, keep("host") + "    (*@ ensures: %s *)\n" % op("result"))
    add("RootOf", "    (*@ ensures: %s *)\n" % op("result"))
    add("RemoveFrame", keep("host") + "    (*@ ensures: (f = NIL) OR (f IS RootFrame) OR (f.obvOpen = 0) *)\n")
    open(p, "w").write(s)

patch_init_fields("FormControllers", ["form", "view"])
patch_init_fields("TextControllers", ["view", "text"])
patch_counters("Models", "Model", "m", "m")
patch_counters("Views", "View", "v", "v")
patch_stores()
patch_internalize()
patch_frame()
