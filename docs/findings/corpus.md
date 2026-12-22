# Safety run over a real-code corpus

This note covers the language-coverage work (SET, REAL, nested procedures,
imports with stubs, POINTER TO RECORD) and its first run on real modules,
and the second round: module invariants with an external annotation layer,
procedure types with contracts, and string constants (see "Second round"
below for what changed).  The third round added arrays of records, type
tests on VAR record parameters, handwritten interfaces for system modules,
and fixed the performance problems of the safety runs (see "Third round").
The fourth round added an inlining budget, a shared Z3 session per thread
and parallel solving (see "Fourth round: inlining budget and Z3 sessions").
The corpus has three parts:

* **po**: Project Oberon 2013 `Sources/` and `Lola/Sources`.
* **obnc**: `lib/obnc` and `lib/obnc/ext` of OBNC 0.17.2.
* **oberonc**: `src/` and `examples/` of the oberonc compiler (Oberon-07 to
  JVM).

The sources were downloaded into a scratch directory and only read. Single
modules were copied out and checked there. No third-party build script was
run, and nothing from the corpus is committed. The excerpts below are short
quotations.

## Coverage

`scripts/corpus_census.py` measures coverage with the real front end. For
every top-level procedure it parses the module, resolves its declarations
(imports come from the corpus directory and the `--stubs` directories, with
bodies skipped), and builds all safety obligations by symbolic execution (Z3
is not called). A procedure is *analysable* when none of these steps reports
an unsupported construct. Each procedure gets 20 s.

```
python3 -I scripts/corpus_census.py --stub-tree corpus_layer/stubs FILE...      # 95 modules
python3 -I scripts/corpus_safety.py --stub-tree corpus_layer/stubs --annotations corpus_layer FILE   # safety, per procedure
```

`--stub-tree corpus_layer/stubs` adds the handwritten interfaces of the
corpus a file belongs to (`corpus_layer/stubs/po`, `corpus_layer/stubs/oberonc`,
chosen by a path component), so that same-named modules of different corpora
(`Files`, `Input`) do not shadow each other.

| corpus  | modules | procedures | analysable (1st) | analysable (2nd) | analysable (3rd) | analysable (4th, now) | lines  | lines (1st) | lines (2nd) | lines (3rd) | lines (4th, now) |
|---------|--------:|-----------:|------:|------:|------:|------:|-------:|------:|------:|------:|------:|
| po      | 48      | 623        | 278   | 305   | 449   | 456   | 8054   | 2662  | 2949  | 4984  | 5323  |
| obnc    | 28      | 138        | 136   | 137   | 138   | 138   | 1037   | 1001  | 1004  | 1037  | 1037  |
| oberonc | 19      | 270        | 87    | 98    | 244   | 252   | 4951   | 1021  | 1257  | 3990  | 4536  |
| **all** | 95      | 1031       | **501 (48.6%)** | **540 (52.4%)** | **831 (80.6%)** | **846 (82.1%)** | 14042 | **4684 (33.4%)** | **5210 (37.1%)** | **10011 (71.3%)** | **10896 (77.6%)** |

The fourth round gained 15 procedures and lost none (same files, same 20 s
per procedure): the recursive-descent core of the two compilers (ORP and OJP
`term`, `SimpleExpression`, `expression0`, `StatSequence`, `ProcedureDecl`,
`Module`, `Compile`: 7 + 7) and OJG `For2`. They were all symbolic-execution
timeouts. The census has 1 timeout left (Stars `Restore`; it was 16), and the
full census takes 1.6 minutes (it was 9.4).

The third round gained 291 procedures and lost none (same files, 20 s per
procedure).  By the blocker each procedure had before: 134 the `ClassFormat`
interface (oberonc's code generator OJG; it also needed `SYSTEM.VAL` with
`REAL` and the NIL-argument fix below), 118 the Display/Viewers/Input
interfaces (TextFrames 38, Sierpinski 16, Hilbert 12, Oberon 12,
MenuViewers 11, Viewers 11, System 8, Stars 6, Checkers 2, Edit 2), 17 that
timed out before, 11 calls through procedure variables inside loops (ORP,
OJP, LSC: these crashed the loop-effect analysis), 4 arrays of records
(ORS `keyTab`, OJS `EnterKW`), 3 `SYSTEM.VAL(REAL, ...)`, and 4 other
(`LONGINT`/`SET`/`REAL` names in `SYSTEM.VAL`, a record type test).

The second round gained 39 procedures and lost none. The census used the
same files, no stubs, and 20 s per procedure. 36 of the gains come from
procedure types. In the compilers these are the forward procedure variables
of ORP, OJP and LSC (`expression`, `Type`, `FormalType`, `EqualSignatures`)
and the procedures that use them (11 in OJP, 5 in ORP, 4 in LSC). Then
there are `notify` in Texts (6), the cursor and marker handlers (`Fade`,
`Draw`) and the task handlers in Oberon (9), and a trap handler in the OBNC
extensions (1). The other 3 come from assigning an open array to a fixed array:
`Oberon.SetUser`, `ORB.enter` and `LSB.Register`.

The earlier scout estimate was 187 of 1285 procedures (14.6%), or 798 of
17162 lines (4.6%). That estimate came from a token-level feature count
(`scout/tools/analyze.py`). It also counted nested procedures and DEFINITION
modules, so the two denominators differ. The census excludes DEFINITION
files: they are interfaces, used as stubs. Most obnc library modules are
implemented in C, and their `.obn` bodies are short or empty. That is why the
obnc share is so high.

Remaining blockers after the fourth round are those of the third round
(first error per procedure, from the census output), except the timeouts:
the row "symbolic execution over 20 s" is down from 16 to 1 (Stars
`Restore`).  Third-round table:

| count | blocker |
|------:|---------|
| 30  | `SYSTEM.BIT`, `SYSTEM.H`, `SYSTEM.REG` (Kernel, RS232, PCLink1, SCC, System) |
| 25  | unknown types of modules that still have no interface: Graphics/GraphicFrames (Curves, Draw, MacroTool; their sources do not parse: inline `$...$` data and an anonymous procedure type in a parameter list), `Texts.Writer`/`Texts.Pos` in Lola (LSC/LSP/LSS import Texts, whose source is in `po/Sources`, not on their stub path; a run that adds it with `--stubs` would analyse them) |
| 16  | symbolic execution over 20 s: ORP and OJP `term`, `SimpleExpression`, `expression0`, `StatSequence`, `ProcedureDecl`, `Module`, `Compile` (the recursive-descent core, reachable now that procedure-variable calls in loops work), Stars `Restore`, OJG `For2` |
| 14  | undefined procedures: oberonc built-ins `AND`/`BOR`/`NOT`, PO `LED` |
| 13  | `module variable W` of type `Texts.Writer` (Lola, same cause) |
| 9   | calls through procedure *fields* (`F.handle(F, M)`), not variables |
| 9   | `Kernel.GetSector(…, DirPage)`: a record passed for a fixed `ARRAY 1024 OF BYTE` sector (PO's compiler allows it, Oberon-07 does not) |
| 9   | aliasing VAR arguments (TextFrames) |
| rest | knock-on skips and single cases (BOOLEAN `CASE`, `ORD` of a REAL, a VAR argument that is not a designator) |

Second-round blockers, for comparison:

| count | blocker |
|------:|---------|
| 296 | declarations from modules without a usable interface. Examples: Display/Viewers/Oberon (SYSTEM-heavy, cannot be stubbed automatically), oberonc `ClassFormat` (char literal `7FFX`, i.e. Unicode CHAR), ORG's `Item` (so ORP's `expression: PROCEDURE (VAR x: ORG.Item)` stays unresolved). Records extending such types (`Frame`, `Viewer`) and constants such as `Display.white` are unresolved. |
| 123 | knock-on: the procedure calls one that was itself skipped (`calls X, which was skipped: ...`) |
| 35  | `SYSTEM.BIT`, `SYSTEM.H` and other low-level SYSTEM features (Kernel, RS232, SCC, Files) |
| 18  | symbolic execution over 20 s (large recursive-descent procedures that procedure types made reachable: ORP/OJP `Type0`, `FormalType0`, `ProcedureDecl`) |
| 7   | arrays of records (`keyTab`, `DirPage`, OJP `CasePart`) |
| 12  | other: records or smaller arrays passed where a fixed `ARRAY 1024 OF INTEGER` sector is expected (`Kernel.GetSector(…, DirPage)`, 7), `SYSTEM.VAL` results assigned without conversion in Modules (2), a VAR argument that is not a designator, `ORD` of a REAL bit pattern, a type test on a VAR record parameter |

Procedure types are no longer a blocker by themselves (the first round had
70). Assignment of string constants to longer `ARRAY OF CHAR`, and of an
open array to a fixed one (`User := name` in Oberon, `obj.name := name` in
ORB), are supported now.

## Safety runs

Each run used `--safety --keep-going`. Parameters and module variables are
unconstrained, and loops are unrolled 3 times. OBNC confirmation needs a
self-contained module: the generated driver must compile against OBNC's own
library. That holds for the two `Strings` modules. OJS, OJB and Texts import
oberonc's or Project Oberon's own `Files`/`Fonts`/`Strings`, so their findings
were classified by reading the code (`--no-confirm`). Texts and OJB were run
one procedure at a time, with a 90 s limit per procedure.

| module                    | procs analysed / total | proved | failed | unknown | confirmation |
|---------------------------|-----------------------:|-------:|-------:|--------:|--------------|
| obnc `Strings`            | 9 / 9   | 78  | 26 | 19  | 26/26 FAIL CONFIRMED by OBNC |
| oberonc `Strings` (raw)   | 15 / 15 | 105 | 14 | 122 | 14/14 FAIL CONFIRMED by OBNC |
| oberonc `OJS` (scanner)   | 7 / 19  | 9   | 8  | 8   | by reading the code |
| oberonc `OJB` (symbol table, pointers) | 21 / 25 | 119 | 20 | 30 | by reading the code |
| oberonc `OJB` + layer `corpus_layer/OJB.ann` (2nd round) | 21 / 25 | 136 | 15 | 31 | by reading the code |
| PO `Texts` (pointers, imports) | 19 / 34 (8 timeouts) | 114 | 57 | 38 | by reading the code |
| PO `Texts` (2nd round, procedure types) | 22 / 34 (12 timeouts) | 167 | 93 | 49 | by reading the code |
| obnc `Strings` (3rd round) | 9 / 9   | 78  | 26 | 19  | 26/26 FAIL CONFIRMED by OBNC (unchanged) |
| oberonc `Strings` (3rd round) | 15 / 15 | 105 | 14 | 122 | 14/14 FAIL CONFIRMED by OBNC (unchanged) |
| oberonc `OJS` (3rd round, arrays of records) | 10 / 20 | 45 | 10 | 8 | by reading the code |
| oberonc `OJB` + layer (3rd round, ClassFormat stub) | 23 / 26, body included (3 timeouts) | 358 | 15 | 53 | by reading the code |
| PO `Texts` (3rd round) | 33 / 35, body included (1 timeout) | 496 | 163 | 257 | by reading the code |
| obnc `Strings` (4th round) | 9 / 9   | 78  | 26 | 19  | 26/26 FAIL CONFIRMED by OBNC (unchanged) |
| oberonc `Strings` (4th round) | 15 / 15 | 105 | 14 | 122 | 14/14 FAIL CONFIRMED by OBNC (unchanged) |
| oberonc `OJB` + layer (4th round, budget + Z3 sessions) | **26 / 26**, body included (0 timeouts) | 1045 | 15 | 291 | by reading the code; the same 15 FAILs |
| PO `Texts` (4th round) | 33 / 35, body included (1 timeout) | 496 | 163 | 257 | unchanged |

Second-round runs use `scripts/corpus_safety.py` (one procedure at a time,
90 s each, `--stubs` as before, PO sources as stubs for Texts). The obnc and
oberonc `Strings` and `OJS` results did not change (same counts, same
confirmations). OJS is still 8 of 20 (counting the module body): `keyTab`
is an array of records, and `read` uses oberonc's built-in `AND`.

Third-round runs add `--stub-tree corpus_layer/stubs` (OJB and OJS also
`--stubs` with oberonc's `Files`/`Out`/`Strings` interfaces, as before).
Totals count every per-procedure check, so they grew with the number of
analysed procedures; the distinct findings are in the table below.

* **OJB**: the module body is analysed now (20 s instead of more than
  20 minutes) and proves that it establishes the module invariant
  `topScope # NIL & universe # NIL` (2 obligations, 157 distinct checks,
  0 failed).  A scratch copy with `universe := NIL` instead of
  `universe := topScope` makes the obligation fail to prove, so the proof is
  not vacuous (it is UNKNOWN rather than FAIL because every path goes
  through the uncontracted `Strings.Copy` stub).  `Export` is analysed (it
  needed the `ClassFormat` interface).  `Import`, `InType` and `OutType` are
  analysed too but exceed 90 s: their symbolic execution takes 2-4 s, and the
  rest is Z3 on 4000-8000 obligations, one process each.  The distinct
  FAILs are the same as in round 2 (rows 7-10 and 17).
* **OJS**: `keyTab` (an array of records) is supported, so `EnterKW` and
  the module body (34 inlined `EnterKW` calls) are analysed.  The body
  proves all 36 checks (row 18).  `read` and its 9 callers still use
  oberonc's built-in `AND`.
* **Texts**: 11 procedures that timed out are analysed now (`Load`, `Open`,
  `Store`, `Close`, `Save`, `Delete`, `ChangeLooks`, `Scan`, `WriteInt`,
  `WriteHex`, `WriteRealFix`).  Only `WriteClock` exceeds 90 s (Z3; its
  symbolic execution takes 4 s).  The new FAILs are rows 15-16.

The oberonc `Strings` count now includes `Match`. `Match` has a nested
procedure `M`, which the verifier can now analyse; its checks are all
UNKNOWN (recursive search over loops). The `Strings` results agree with
[strings.md](strings.md).

### Findings

Classification:

* **CONFIRMED bug**: OBNC traps on the reported input, and the input is one
  that a caller may reasonably pass.
* **missing precondition**: the trap needs an argument that the procedure
  implicitly forbids.
* **missing invariant**: the trap needs a module or data-structure state
  that the module never creates (for example, before `Init` or with a broken
  list).
* **false alarm**: the tool is wrong, or too imprecise to say.

| # | module / procedure | check | class | reason |
|---|--------------------|-------|-------|--------|
| 1 | oberonc `Strings.WriteChar` (l.103) | overflow | **CONFIRMED bug** | The guard `(at >= 0) & (at+1 < LEN(dest))` overflows itself when `at = MAX(INTEGER)`. OBNC `-ftrapv` aborts. On oberonc's JVM target the sum wraps, so the guard passes and `dest[at]` raises an index exception. |
| 2 | oberonc `Strings.WriteInt` (l.125-131), `AppendInt` (l.146) | overflow | **CONFIRMED bug** (same pattern) | `DEC(n)` with `n = MIN(INTEGER)`, and `tot := at + i + neg` / `tot + (n - i)`: the length computation that is meant to guard the write overflows for extreme `at`/`n`. Confirmed by OBNC. |
| 3 | oberonc `Strings.Delete/Insert/Replace/Extract` (l.197-260) | bounds/overflow | CONFIRMED, missing precondition | As in strings.md: negative `pos`/`n`, or a destination shorter than the documented use. |
| 4 | obnc `Strings.*` (26 findings) | bounds/ASSERT | CONFIRMED, missing precondition | As in strings.md: unterminated strings and `ASSERT` preconditions (the library checks them deliberately). |
| 5 | `OJS.ExtractChar` (l.98), `ExtractStr` (l.120) | bounds | missing precondition | The guard is `a < maxStrx` with no `a >= 0`; a negative index traps. Callers pass positions they got from `InsertStr`. |
| 6 | `OJS.InsertChar` (l.106-107), `InsertStr` (l.131-132) | overflow/bounds | missing invariant / precondition | `strx + len - 1 < maxStrx` overflows only if `strx` is near `MAX(INTEGER)`, which cannot happen because `strx` only grows from 0 while staying `< maxStrx`. `in[i]` with `len > LEN(in)` is a real missing precondition. |
| 7 | `OJB.InsertObj/thisObj/CloseScope/CheckUnused...` (11 NIL) | nil | missing invariant, **resolved in round 2** | `topScope`/`universe` are non-NIL after `Init` and `OpenScope`. With the module invariant `topScope # NIL & universe # NIL` from `corpus_layer/OJB.ann` the NIL FAILs at `InsertObj` l.97, `thisObj` l.128, `FindObj` l.165 and l.168 (inlined `thisObj`), `CheckUnused` l.182 and `CloseScope` l.198 are gone (`InsertObj` l.97 is now UNKNOWN: the scope walk is a loop that is abstracted after 3 iterations). In exchange `CloseScope` FAILs the invariant: `topScope := topScope.dsc` pops the universe scope when called once too often (missing precondition; the compiler balances Open/Close). |
| 8 | `OJB.CheckUnused` (l.185) | nil | missing precondition | `WHILE i < parsNum DO x := x.next ...` assumes the scope holds at least `parsNum` objects. |
| 9 | `OJB.thisObj` (l.131) | set_range | missing invariant | `x.class IN {...}`: `class` is always a small constant. OBNC would not trap anyway (`IN` is not range-checked). |
| 10 | `OJB.GetModFrom` (l.88-90), `OutMod` (l.438), `type` (l.605) | overflow/bounds | missing invariant / precondition | `-obj.lev` needs `lev > MIN(INTEGER)`; `LTyptab[ref]` needs `ref` in range. Both are guaranteed by the symbol-file reader. |
| 11 | `Texts.FindPiece` (l.176-180) and its callers `OpenReader/Attributes/OpenScanner/Pos` | nil/overflow | missing invariant | The piece list is a cyclic doubly linked list with a sentinel `trailer`. The tool sees an arbitrary heap, so `p.next`/`p.prev` may be NIL. |
| 12 | `Texts.OpenBuf` (l.170), `Copy` (l.221-225), `Write` (l.422) and its callers | nil | missing precondition | `B`/`W.buf` must be allocated, by `NEW` or `OpenWriter`, before use. |
| 13 | `Texts.SplitPiece` (l.190-195) | nil/overflow | missing invariant | Same piece-list invariant as row 11. |
| 14 | `Texts.Insert` (l.243) and its caller `Append` (round 2); `Delete` (l.264), `ChangeLooks` (l.280) (round 3) | nil (call through NIL procedure variable) | missing precondition | `T.notify(T, insert, pos, end)` is called without a NIL test, and so are `Delete` and `ChangeLooks`; the third round analyses those two and reports the same FAIL there. `Texts.Open` does not set `notify`, and `Store` (l.158) does test `T.notify # NIL`. Clients set `T.notify` right after `NEW(T)` (TextFrames l.827, Graphics l.676), so this is a convention: a text that is opened with `Texts.Open` and then changed before a notifier is installed traps. |
| 15 | `Texts.Delete` (l.253-263), `ChangeLooks` (l.270-278), `Save` (l.204-216) (round 3) | nil/overflow | missing invariant / precondition | Same causes as rows 11-13: `FindPiece`/`SplitPiece` walk the piece list (`pb.prev.len`, `per.prev`, `p.next`), the buffer `B` must be opened (`B.header`, `B.last`), and `T.len - B.len`, `beg - orgb`, `org + p.len` overflow only for positions far outside `0..T.len`, which the piece-list invariant rules out. |
| 16 | `Texts.Scan` (l.342), `WriteInt` (l.448) (round 3) | overflow | missing invariant / precondition | `INC(S.line)` needs more than `MAX(INTEGER)` lines in one text.  In `WriteInt` the `x = MIN(INTEGER)` case is handled by the `ROR(x, 31) = 1` test, so the FAIL is `DEC(n)` with a field width `n = MIN(INTEGER)`: a missing precondition (`n` is a small column width). |
| 17 | `OJB.InsertImport` (l.234-245), `InsertMod` (l.253), `OutMod` (l.436), `thisfield` (l.156) (rounds 2 and 3, not listed before) | nil | missing invariant / precondition | `InsertImport` gets `mod` from `InsertMod`, which returns a new object or a `GModtab` entry.  `OutMod` gets `GModtab[...]` entries.  `thisfield` is called (OJP l.200) with the type of a designator already checked to be a record.  The NIL cases need `GModtab[i] # NIL` for `i < nofGMods`, an array-contents invariant (see Gaps), or a non-NIL argument. |
| 18 | `OJS.EnterKW` (l.466) (round 3) | bounds/array_copy | missing precondition | `keyTab[k]` needs `k < NKW` and `name` must fit `id`.  The only caller is the module body, which makes exactly 34 = `NKW` calls with keywords of at most 9 characters; the run proves every check of the body with `EnterKW` inlined. |
| 19 | `OJB.CloseScope` (l.198) (round 2, analysed in round 3) | module invariant | **missing precondition, not reachable** | `topScope := topScope.dsc` breaks `topScope # NIL` only when `topScope` is the universe scope (its `dsc` is NIL: the body runs `topScope := NIL; OpenScope`).  All five `OJB.CloseScope` calls in OJP (l.1140, 1215, 1384, 1393, 1465) follow an `OJB.OpenScope` in the same procedure on every path (`OJS.Mark` reports errors and returns), and `Module` starts with `OJB.Init` (`topScope := universe`) followed by `OJB.OpenScope`, so the scopes are balanced and CloseScope never pops the universe.  Machine check: with `(*@ requires: topScope.dsc # NIL *)` added to a scratch copy of CloseScope, the invariant obligation is proved (without it, it FAILs). |

New bugs: only rows 1-2 are confirmed bugs, and they are low severity.
The third round found no new bug: its new findings (rows 15-19) are missing
preconditions or invariants. Both
are the same defect: a bounds check written as `at + k < LEN(...)` overflows
before it can protect anything. There were no false alarms in the sense of a
wrong FAIL: every exact FAIL that could be replayed was reproduced. All other
pointer findings come from missing structural invariants. Expressing those
would need module invariants and heap predicates (a list segment, a
non-NIL scope chain). The tool does not have those yet.

## Second round: what changed

* **Module invariants** (`(*@ module invariant: P *)`, or an external layer
  `--annotations DIR` with `<Module>.ann` so third-party sources stay
  untouched). Exported and escaping procedures assume `P` and must
  re-establish it; the module body must establish it. Assumptions: no
  reentrancy, no writes to our variables from other modules. The OJB layer
  removed 6 NIL FAILs (row 7). The OJB module body (45 inlined `enter` calls
  that allocate and link objects) exceeds 20 minutes in safety mode, so the
  run does not check that the body establishes the invariant. By reading
  the code it does: `topScope := NIL; OpenScope; ...; universe := topScope`.
  Later statements do not assign either variable.
* **Procedure types** with contracts. They unlock 36 procedures in the
  census, and the `notify` finding in Texts (row 14).
* **String constants** and assignment of open arrays to fixed arrays (OBNC
  semantics, trap "destination array too short", confirmed by a driver).

## Third round: what changed

* **Arrays of records** (`ARRAY n OF R`, `ARRAY OF R`, record fields and
  heap fields of such types).  The verifier stores them column-wise, as one
  array per record field, recursively.  `a[i]` is the record of the `i`-th
  elements, so the encoding is exact.  Reads and writes of `a[i].f`,
  `r := a[i]`, `a[i] := r`, and `a[i]` as a VAR argument work in contract
  and safety mode.  Element types with a type invariant are rejected,
  because elements are not walked for invariants.  OBNC drivers do not
  rebuild such inputs, so these findings stay unconfirmed.
* **Type tests and guards on VAR record parameters** (`m IS T`,
  `m(T).f := x`).  The procedure was already verified once per dynamic type
  of the parameter (closed world over this module's record types).  In each
  variant the test is a constant, and a failing guard is a `type_guard`
  obligation.  `p^` passed as a VAR record is rejected, because its dynamic
  type is unknown.
* **Handwritten interfaces** in `corpus_layer/stubs/<corpus>/`:
  `po/Display.def`, `po/Input.def` and `oberonc/ClassFormat.def`.  Display
  and Input contain inline `$...$` data, and ClassFormat contains the
  16-bit character literal `7FFX`, so the stub reader cannot parse them.
  The other modules on the list need no handwritten interface: Viewers,
  Oberon, TextFrames and MenuViewers failed only through Display, and they
  load from their sources now.  Kernel, Fonts, Files, FileDir and ORG (with
  `Item`) load from their sources as they are.  Contracts are given only
  where they are obvious: `Input.Available` returns `ORD(Recd)` in `0..1`,
  and `ClassFormat.NewCF`/`NewMI` return a new object.  Everything else is
  an unknown (havoc) call, so dependent checks are UNKNOWN.  ORP's
  `expression` problem was not ORG: see the next point.
* **Calls through procedure variables inside loops**.  The analysis of
  loop effects resolved every called name as a procedure.  For a statement
  call through a procedure variable (ORP's `expression(x)`), it raised
  "undefined procedure", which blocked 11 procedures.  For a *function*
  call through a procedure variable inside a loop, it ignored the effects
  of the call, so the loop havoc missed the module variables, heap and VAR
  arguments that the call may change.  That was a soundness hole.  Both
  cases now use the effects that `exec_indirect_call` assumes: escaping
  module variables, imported variables, the heap and VAR arguments.  A
  regression test covers both.
* **Smaller language fixes** found on the corpus.  `SYSTEM.VAL` with
  `REAL`/`LONGREAL`/`SET`/`CHAR`/`LONGINT` type names: REAL bit patterns
  are opaque values tied to the REAL abstraction, so they give UNKNOWN,
  never FAIL.  An inlined procedure's pointer parameter keeps the formal's
  static type when NIL is passed (OJG's `Constructor(NIL)`).  An inlined
  open-array parameter stays open, so `keyTab[k].id := name` is an
  open-array copy with an `array_copy` check.
* **Performance.**  Profiling showed that none of the timeouts were
  solver time:
  * **OJB module body (over 20 minutes).**  Building the query took 97% of
    the time.  `SMTBuilder.used_names` ran one regex search per declared
    constant over the whole query text, which is quadratic: 126,000
    searches for 138 queries.  Z3 took 2.4 s in total.  The fix tokenises
    the text once and intersects the tokens with the declarations.  This is
    exactly equivalent, because declared names consist only of word
    characters, and a randomised test checks it against the regex.
  * **Census and Texts timeouts.**  `relevant_facts` re-tokenised every
    path assumption for every obligation, which is again quadratic in the
    path length.  Path-assumption lists only grow by appending, and copies
    (state clones, joins, inlined calls, `&`/`OR` short-circuit lists)
    record their parent.  The scan is now incremental per list.  Facts are
    recorded when their constant is declared; if a late fact shows up, the
    memo is cleared.  A missed fact could only weaken the assumptions, never
    turn a check into PROVED.
  * **Path explosion.**  Safety mode joined paths after loops and inlined
    calls, but not after `IF`/`CASE`, so sequential conditionals multiplied
    the paths.  They are now joined with the existing exact `merge_states`:
    fresh constants for the values that differ, and a disjunction of the
    path conditions.  No path is added or lost.  Contract mode keeps its
    paths separate.
  * **Results.**  The OJB body takes 20 s (from over 20 minutes).  Of the 18
    census timeouts, 17 finish now: ORB `Import`/`InType`/`OutType`/`Export`
    take 0.3-3.5 s, ORP/OJP `Type0`/`RecordType`/`FormalType0`/
    `ProcedureType` take 0.3-1 s, and ORG `Unpk`, LSC `VarList`/`ParamList`
    and Texts `WriteClock` finish too.  Only ORP `ProcedureDecl` still
    times out.  The census now has 16 timeouts in total, because 15
    procedures that used to stop at an earlier error (the procedure-variable
    bug above) now reach symbolic execution: the ORP/OJP recursive-descent
    core and Stars `Restore`, OJG `For2`.  Texts went from 12 timeouts to 1.
    The full census takes 9.4 minutes (8.7 before) while analysing 291 more
    procedures.
  * **Soundness.**  The obnc and oberonc `Strings` runs give the same
    counts as before, and every FAIL is still confirmed by OBNC (26/26 and
    14/14).

## Fourth round: inlining budget and Z3 sessions

Two of the gaps of the third round (below) were performance problems.

* **Inlining budget** (`ProcedureVerifier.INLINE_BUDGET`,
  `MAX_INLINED_CALLEE_SIZE` in `verifier.py`).  Safety mode inlines
  callees up to 8 levels deep.  Now each analysed procedure may inline at
  most 1000 statements of callee bodies in total.  Below the outermost
  level, a callee larger than 300 statements is not inlined.  A call over
  either limit goes to `abstract_call`, the havoc abstraction that
  recursion already used.  It havocs the module variables, heap, memory
  and `VAR` arguments that the callee may change, and gives a fresh
  result, all guarded by an abstraction selector.  A check that depends
  on such a call is UNKNOWN ("call of X at line N not inlined (inlining
  budget ...)"), never an exact FAIL, and a PROVED check stays sound,
  because the havoc over-approximates the callee.  Two soundness details:
  * `abstract_call` now checks the callee's annotated `requires` at the
    call.  Before, it did not, and recursive calls in safety mode skipped
    them.
  * Nested procedures are never abstracted by the budget: safety mode
    checks them only where they are inlined, so abstracting them would
    lose their checks.

  The checks inside an abstracted top-level callee are reported by that
  callee's own run, which uses unconstrained inputs.
  `tests/test_budget.py` covers all of this: an abstracted call makes an
  out-of-bounds index UNKNOWN instead of FAIL, an in-bounds one UNKNOWN
  instead of PROVED, and the precondition is still checked.
* **Z3 session** (`Z3Session` in `smt.py`).  One `z3 -in` process per
  thread replaces a process per query.  `(reset)` runs before each query,
  so every query sees only its own script.  After `sat`, the model is
  read in the same session (`(get-model)`), and after `unknown` the
  reason is read the same way.  Before, each of these re-ran the whole
  query in a new process.  A query that exceeds its deadline kills the
  process, and the next query starts a new one.
  `OBERON_VERIFIER_Z3_PROCESS=1` restores one process per query.
* **Parallel solving.**  Without a proof engine (safety mode and
  `--bitvec`), the obligations of a procedure are independent queries
  over a read-only builder.  They are solved on up to 8 threads, each with
  its own session (`OBERON_VERIFIER_JOBS=N`).  The results come back in
  the original order.  The unit tests run in 66 s (about 2 minutes
  before).

Profiling OJB `Import` showed that per-process cost was not the main
problem.  Before the budget it had 4000-8000 obligations, because
`InType`/`OutType` were inlined everywhere.  With the budget it has 270 (193
proved, 77 UNKNOWN), and Z3 time is about 90 s of 150 s on one thread.
Results with a single session and with parallel sessions are identical. The
run times:

| run | before | now |
|---|---|---|
| census, ORP + OJP (81 procedures) | 4 min 53 s, 14 timeouts | 27 s, 0 timeouts |
| census, whole corpus | 9.4 min, 16 timeouts | 1.6 min, 1 timeout (Stars `Restore`) |
| safety, OJB `Import` alone | over 90 s (timeout); 221 s with the budget only | 38 s |
| safety, OJB + layer, all 26 procedures | 3 timeouts (`Import`, `InType`, `OutType`) | 1 min 45 s, 0 timeouts |
| safety, obnc / oberonc `Strings` | 78/26/19, 105/14/122 | the same counts; 26/26 and 14/14 FAILs confirmed by OBNC |

Precision trade-off.  OJB grew from 358 to 1045 proved checks and from 53
to 291 UNKNOWN.  The 3 procedures that are new in the run account for most
of it: 238 of the 291 UNKNOWN are in `Import`/`InType`/`OutType`, mostly
checks after an abstracted call.  The FAIL list is unchanged (rows 7-10 and
17).  Texts did not change.  Its only timeout, `WriteClock`, is one large
procedure with no calls to abstract.  With a 450 s limit it finishes in
3 min 45 s.

## Gaps found by the run

* **The recursive-descent core of the compilers** (ORP/OJP `expression0`,
  `term`, `StatSequence`, `ProcedureDecl`, `Module`; 14 procedures)
  exceeded 20 s in the third round.  **Resolved in the fourth round** by
  the inlining budget.  The price is precision: checks after an
  abstracted call are UNKNOWN.
* **Z3 per obligation**: OJB `Import`/`InType`/`OutType` exceeded 90 s.
  **Resolved in the fourth round** (budget, Z3 session, parallel solving:
  `Import` takes 38 s).  Texts `WriteClock` still exceeds 90 s (it takes
  3 min 45 s): it is one large procedure, and the budget does not apply.  A real push/pop session
  that shares the declarations and the path prefix between the
  obligations of one procedure is still open; the current session only
  saves process starts and repeated solving.
* **Graphics/GraphicFrames interfaces** (Curves, Draw, MacroTool): their
  sources do not parse (inline data, and an anonymous procedure type in a
  parameter list), and the interface is large (about 40 procedures, method
  records).  Lola's import of Texts needs `po/Sources` on its stub path.
* **SYSTEM.BIT/H/REG** (Kernel, RS232, SCC, PCLink1): low-level device
  access, out of scope.
* **Heap invariants (future work).**  Reachability, list segments and
  non-NIL chains are out of scope for this round.  Module invariants cover
  the global roots (`topScope`), but they cannot express the Texts piece
  list, a cyclic doubly linked list with a sentinel (rows 11, 13 and 15);
  the scope chain ending in the universe, which would turn row 19 into a
  provable precondition `topScope # universe`; or array contents
  (`GModtab[i] # NIL` for `i < nofGMods`, row 17).  Expressing them needs
  a list-segment predicate `lseg(x, y)` with unfolding lemmas, or
  quantified invariants over arrays with triggers.  Neither is trivial in
  the current per-path SMT encoding.
