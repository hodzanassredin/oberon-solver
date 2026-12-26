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
The fifth round added heap predicates (`Reach`/`ListLen`), global
invariants, loop-invariant inference in safety mode and term compaction
(see "Fifth round: heap invariants, precision and speed").  The sixth
round added object (heap) invariants, contracts from the annotation layer
and a bounded counterexample search for reachability queries (see "Sixth
round").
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
| oberonc `OJB` + layer (5th round, global invariant + inference) | 26 / 26, body included (0 timeouts) | 1451 | 14 | **164** | by reading the code; row 17's `InsertMod` FAIL is gone |
| PO `Texts` (5th round, compaction) | **34 / 35**, body included (0 timeouts) | 590 | 164 | 229 | `WriteClock` analysed; its FAIL is a missing precondition (row 15) |
| PO `Stars` (5th round, compaction) | 11 / 13 (0 timeouts; `Restore` was one) | 62 | 10 | 22 | `Restore` FAIL: `F` may be NIL (missing precondition) |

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
| 17 | `OJB.InsertImport` (l.234-245), `InsertMod` (l.253), `OutMod` (l.436), `thisfield` (l.156) (rounds 2 and 3, not listed before) | nil | missing invariant / precondition, **`InsertMod` resolved in round 5** | `InsertImport` gets `mod` from `InsertMod`, which returns a new object or a `GModtab` entry.  `OutMod` gets `GModtab[...]` entries.  `thisfield` is called (OJP l.200) with the type of a designator already checked to be a record.  Round 5: the global invariant `GModtab[i] # NIL` for `i < nofGMods` (`corpus_layer/OJB.ann`) removes the `InsertMod` l.253 FAIL (proved, also inside `Init`, `InMod`, `InType`).  The `InsertImport` FAILs remain: `mod` comes from `InMod`, i.e. `LModtab[-ref]` with `ref` read from the symbol file, which is NIL for a corrupt file (input-dependent, not an invariant of OJB); `OutMod` gets `GModtab[-t.typobj.lev]`, which needs a heap fact (`lev <= 0` for type objects). |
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
  `Import` takes 38 s).  Texts `WriteClock` still exceeded 90 s (3 min
  45 s).  **Resolved in the fifth round**: the cause was not Z3 sharing but
  exponential term growth (see the fifth round); `WriteClock` takes 4 s.
  A push/pop session sharing declarations was not needed and is not
  implemented.
* **Graphics/GraphicFrames interfaces** (Curves, Draw, MacroTool): their
  sources do not parse (inline data, and an anonymous procedure type in a
  parameter list), and the interface is large (about 40 procedures, method
  records).  Lola's import of Texts needs `po/Sources` on its stub path.
* **SYSTEM.BIT/H/REG** (Kernel, RS232, SCC, PCLink1): low-level device
  access, out of scope.
* **Heap invariants.**  **Partly resolved in the fifth round**: list
  segments `Reach(x, y, f)` / `ListLen(x, y, f)` and global invariants
  over arrays (`GModtab[i] # NIL` for `i < nofGMods`, row 17).  Still open
  for the corpus (see the fifth round): the Texts piece list is a property
  of every `Text` object (`T.trailer`), not of a module variable, so it
  needs heap-object invariants (rows 11, 13, 15 stay); the OJB scope chain
  as a global invariant made real FAILs UNKNOWN and is not in the layer;
  `next`/`prev` consistency is not expressible (one field per predicate).
  **Sixth round**: object invariants (Texts, rows 11/13/15 reclassified) and
  the bounded counterexample search (the scope chain keeps its FAILs, but
  is too expensive as a global invariant); `prev`/`next` consistency and
  ownership remain open.

## Fifth round: heap invariants, precision and speed

What changed (details in the README sections "Глобальные инварианты",
"Инварианты кучи", "Вывод инвариантов циклов", "Сжатие термов"):

* **Term compaction (speed).**  Profiling Stars `Restore` showed 280 s in
  Python, not Z3: `relevant_facts` and `heap_load_path` scanned
  multi-megabyte strings.  A write `F.s[k].f := e` into an array inside a
  heap object builds `(store H F (store (select H F) k e))`: the old map
  occurs twice, so 24 such writes make a term of 2^24 copies.  After every
  write, a term longer than 600 characters is replaced by a fresh constant
  with the path fact `(= c term)` (an exact abbreviation).  Texts
  `WriteClock` (18 inlined `Write` calls, each storing into
  `W.buf.last.f`) had the same cause.  A push/pop session would not have
  helped: the queries themselves were exponentially large.
* **Global invariants** (`(*@ global invariant: P *)`, also in a layer):
  hold at entry and exit of every procedure; every call site checks them,
  and they are assumed again after a call that is not inlined (the
  callee is verified on its own).  `corpus_layer/OJB.ann` adds
  `0 <= nofGMods <= MaxGModtab`, `GModtab[i] # NIL` for `i < nofGMods`,
  `nofLMods >= 0`, `nofLTypes >= 0`.  The module body establishes them
  (module variables start zeroed, an assumption made only for modules with
  a global invariant, see `TCB.md`).
* **Loop-invariant inference in safety mode** (Houdini over simple
  candidates: `v # NIL`, `v >= 0`, `Reach(v, e, f)`, the global
  invariants) and ranking functions guessed from the loop condition
  (`n - i`, `ListLen(v, e, f)`).  Candidates are checked on entry to the
  loop abstraction and by a trial iteration; only proved ones are kept.
* **Heap predicates** `Reach`/`ListLen` with a frame rule for field
  writes and for `NEW` (examples `list_reach.obn`, `piece_ring.obn`).

Results (same files, 90 s per procedure):

| run | before (4th round) | now |
|---|---|---|
| OJB + layer: proved / failed / unknown | 1045 / 15 / 291 | 1451 / 14 / **164** |
| OJB `Import` / `InType` / `OutType` UNKNOWN | 77 / 98 / 63 | 32 / 42 / 56 |
| OJB termination UNKNOWN | 79 | 43 |
| OJB time, 26 procedures | 1 min 45 s | 2 min 43 s (inference: at most 25 s per procedure) |
| Texts: analysed, timeouts | 33 / 35, 1 (`WriteClock`) | 34 / 35, 0 |
| Texts `WriteClock` | 3 min 47 s | 4 s (same counts: 47 / 1 / 6) |
| Stars `Restore` (safety) | timeout | 0.5 s |
| census: analysable procedures, lines | 846 (82.1%), 10896 (77.6%) | **847 (82.2%)**, 10908 (77.7%) |
| census: timeouts, time | 1 (Stars `Restore`), 1.6 min | **0**, 1.1 min |

The OJB totals count more checks than before: every call of an OJB
procedure now carries a global-invariant obligation (they are proved
except one: `Export` l.572, before `readOldKey`, UNKNOWN through the
abstracted loops of `Export`).  PROVED results that rely on the global
invariant are conditional on these obligations, as with `requires`.

Alarms removed or reclassified:

* **Row 17, `InsertMod` l.253 NIL (FAIL → proved)**: `GModtab[i].name` with
  `i < nofGMods`, by the global invariant.  The same check inlined in
  `Init`, `InMod`, `InType` and `Import` is proved as well.
* **Row 7, `InsertObj` l.97 NIL (UNKNOWN → proved)**: the inferred loop
  invariant `x # NIL` of the scope walk.
* **OJB `Import`/`InType`/`OutType`**: 238 → 130 UNKNOWN.  The removed ones
  were mostly array bounds and overflows on `nofGMods`/`nofLMods`/
  `nofLTypes`/`GModtab` after the recursive `InType`/`OutType` calls
  (abstracted), and NIL dereferences of `GModtab` entries.  What is left
  is input-dependent (`LTyptab[-form]`, `LModtab[-ref]` with `form`/`ref`
  read from the symbol file; a corrupt file really traps), loops whose
  exit depends on file contents (termination), and heap facts about
  objects created by abstracted calls.
* **Termination**: 36 fewer termination UNKNOWNs in OJB: counter loops
  (`InsertMod`, `Export`, `OutType`, the inlined copies of them) now have a
  proved guessed ranking function.  The remaining 43 are list walks without
  a known acyclicity invariant and loops driven by file contents.
* **Texts piece list (rows 11, 13, 15) — not removed.**  The invariant is
  per `Text`: `Reach(T.trailer.next, T.trailer, next)` for every text `T`.
  Module and global invariants range over module variables, so they cannot
  state it; heap-object (type) invariants for pointer types are not
  supported.  The module-level version of the same structure proves
  completely (`examples/piece_ring.obn`: insertion, deletion, walk and
  `FindPiece` free of NIL dereferences and terminating).
* **OJB scope chain — not added to the layer.**  A trial global invariant
  `Reach(topScope, NIL, dsc)` made Z3 answer `unknown` instead of `sat` on
  queries with real counterexamples (the quantified reachability axioms):
  the FAILs at `thisObj` l.131, `CheckUnused` l.185 and `CloseScope`
  became UNKNOWN, and `Init` (`topScope := universe`) needs a further
  invariant about `universe`.  Row 19 (`CloseScope`) stays a missing
  precondition.

Gaps left: per-object heap invariants (Texts); `prev`/`next` consistency;
a precondition layer for third-party procedures (rows 15, 16, 19 and the
`Restore`/`WriteClock` NIL FAILs would need `requires` from a layer);
inference of postconditions for abstracted callees (only frames and global
invariants are used: a callee's result is still unconstrained, e.g.
`InsertImport` always returns a non-NIL object, which is not inferred).

## Sixth round: object invariants, layer contracts, decidable counterexamples

What changed (README sections "Инварианты объектов кучи", "Контракты из
слоя аннотаций", "Инварианты кучи"; soundness argument in `TCB.md`):

* **Object invariants** `(*@ object invariant T: P(self) *)` for a pointer
  type `T`, in the source (on the TYPE declaration) or in a layer.  The
  discipline is the global-invariant one, quantified over objects: every
  procedure assumes `forall o. o > 0 & tag[o] extends T -> P(o)` on entry,
  and at its exit, at every call of a module procedure and before every
  call through a procedure variable it must show `P'(c)` for an arbitrary
  object `c` of the current heap (so objects created by `NEW`, objects
  whose fields were written and objects created by abstracted calls are
  all covered).  `P` may read only non-exported fields of this module's
  records.  For an exported record type the invariant must also hold for a
  freshly allocated object (clients can `NEW` it).  Procedures that cannot
  read or change the invariant's footprint skip it.  Queries carrying the
  quantified assumption are solved first without it (a proof of the weaker
  query is a proof; its counterexample counts only if the full query is
  satisfiable with the same scalar values).  Example
  `examples/text_objects.obn`, broken twins in `tests/test_objinv.py`.
* **Bounded counterexample search** for reachability (`smt.py`,
  `bounded_reach_formulas`).  After `unknown`, the query is strengthened:
  asserted `reach_ll` becomes "met within 6 steps", negated `reach_ll`
  becomes "not stuck at NIL within 6 steps", `closed_ll` gets its exact
  definition, and instances of the unfolding axioms (valid) become `true`.
  A model of the strengthening is a model of the original query, so `sat`
  is a genuine FAIL; `unsat` is ignored.
* **Contracts from the layer**: `(*@ procedure P requires: .. ensures: .. *)`
  for a procedure of the module (requires checked at calls; ensures checked
  at its exit in safety mode and assumed after a call that is not inlined)
  or of an imported interface, `(*@ procedure Files.Status ... *)` (trusted
  like a stub contract; the call is no longer "stub without contract").
* **Inferred return facts**: `result # NIL` for functions returning a
  pointer, kept only if a separate run proves it at every RETURN; assumed
  after calls that are not inlined.

Results (`corpus_safety.py --stub-tree corpus_layer/stubs --annotations
corpus_layer`; Texts with `--seconds 300`, OJB with the default 90 s):

| run | before (5th round) | now |
|---|---|---|
| OJB + layer: proved / failed / unknown | 1451 / 14 / 164 | 1452 / 55 / **122** |
| OJB time, 26 procedures | 2 min 43 s | 3 min 12 s |
| OJB, `OBERON_VERIFIER_RETURN_FACTS=0` | - | 1451 / 55 / 123 (return facts: one UNKNOWN fewer) |
| OJB with the scope chain as a global invariant (not adopted) | - | 924 / 21 / 81 with `InType`, `Import` over 90 s; 5 min 11 s |
| Texts + layer: analysed, timeouts | 34 / 35, 0 | 34 / 35, 0 (with a 300 s limit; 3 timeouts with 90 s) |
| Texts + layer: proved / failed / unknown | 590 / 164 / 229 | 658 / 126 / 342, of which 84 new object-invariant obligations (5 FAIL, 79 UNKNOWN) |
| Texts + layer: NIL checks failed / unknown | 95 / 61 | 62 / 76 |
| Texts time | about 4 min (90 s limit) | 17 min 25 s |
| obnc `Strings` | 78 / 26 / 19 | 78 / 26 / 19, 26/26 FAIL CONFIRMED (unchanged) |
| oberonc `Strings` (current HEAD before this round) | 213 / 14 / 52 | 213 / 14 / 52, 14 FAIL CONFIRMED (unchanged) |

(The oberonc `Strings` row of the earlier tables, 105 / 14 / 122, predates
the fourth-round changes; the HEAD before this round gives 213 / 14 / 52,
and this round does not change it.)

OJB.  The UNKNOWNs of round 5 were mostly checks whose counterexample went
through a `Files` call without a contract (Status, ReadNum, Open, Create,
WriteNum, ...: 49 + 23 + 14 + 4 reasons) and loop termination (43).  The
layer now gives `Files.Status`/`ReadNum`/`ReadInt`/`Open`/`Create` and the
writers contracts that describe everything the Java runtime
(`src/java/Files.java`) can return; `ReadAsciiStr` gets none (it leaves
`str` unchanged when `file.err # OK`, so "any content" would not be
exact).  These UNKNOWNs become exact: 41 are FAILs now, all of the classes
already listed:

* `InMod` l.290 `LModtab[-ref]` and `InType` l.305 `LTyptab[-form]`
  (bounds/overflow): `ref`/`form` come from the symbol file, a corrupt file
  traps (input-dependent; row 17 and the fifth round).
* `OutType` l.455-494: `OutMod(f, GModtab[-t.typobj.lev])` and its inlined
  copies in the recursive `OutType` calls (bounds, NIL in `OutMod` l.436,
  `INC(nofLMods)` overflow l.438): the heap fact `lev <= 0` for type
  objects and a bound on the number of modules (rows 10 and 17).
* The FAILs of round 5 are all still FAIL.

The remaining UNKNOWNs: termination of list walks and of loops driven by
file contents (43), checks through `ReadAsciiStr` (48) and other
contract-less stubs (`OJS.Mark`, `Strings.*`, `Files.Seek/Size`), and
checks after the abstracted recursive `OutType` call (12).

**OJB scope chain.**  With the bounded search, the trial global invariant
`Reach(topScope, NIL, dsc) & Reach(universe, NIL, dsc)` keeps the real
FAILs: `thisObj` l.131, `CheckUnused` l.185 and `CloseScope` are FAIL
again (they were UNKNOWN in round 5), and the scope walk of `thisObj`
(and its inlined copies in `FindObj`) is proved to terminate.  But every
query of OJB then carries the reachability axioms: `InType` and `Import`
exceed 90 s and 33 inlined `OutType` FAILs become UNKNOWN.  Precision
does not improve overall, so the invariant is not in `OJB.ann` (the file
documents the trial).  Row 19 stays a missing precondition.

**Texts piece list (rows 11, 13, 15).**  `corpus_layer/Texts.ann` states
the object invariant

```
(*@ object invariant Text: (self.trailer # NIL) ->
      (Reach(self.trailer.next, self.trailer, next) & Reach(self.pce, self.trailer, next)) *)
```

and the preconditions `FindPiece: (T # NIL) & (T.trailer # NIL)`,
`SplitPiece: p # NIL`.  Reclassification:

* Row 11 (`FindPiece` and its callers): the forward walk
  `p := p.next` (l.178) is NIL-free under the invariant (the loop invariant
  `Reach(p, T.trailer, next)` is inferred from the object invariant), and
  `T`/`T.pce` (l.176, l.178) are proved under the precondition.  The
  precondition FAILs at the exported callers (`Attributes`, `OpenReader`,
  `Insert`, `Delete`, `ChangeLooks`, `Save`, `OpenScanner`, `Append`) are
  the convention "a text is opened before use" (missing precondition, same
  class as row 12; 8 such FAILs).  The backward walk `p := p.prev`
  (l.179-180) is not proved (l.179 NIL UNKNOWN, l.180 overflow FAIL): the
  `prev` ring needs `prev`/`next` consistency, which is not expressible
  (gap).
* Row 13 (`SplitPiece`): l.190 (`p.fnt`) is proved under `p # NIL`;
  `q.next.prev` (l.195) needs `p.next # NIL`, i.e. that `p` is on a ring:
  it stays FAIL in `SplitPiece` alone and is UNKNOWN where `SplitPiece` is
  inlined after `FindPiece`.
* Row 15 (`Delete`, `ChangeLooks`, `Save`): the walks over the ring are
  NIL-free where they go forwards from a piece found by `FindPiece`; the
  rest is the buffer (`B.header`, `B.last`, row 12), the `prev` links, and
  overflow of positions.
* Re-establishing the invariant is proved where a procedure builds a new
  ring or does not touch pieces (`Open`, `Trailer`, `OpenBuf`,
  `OpenWriter`, `Read`); it is FAIL at the exits of `Insert`, `Append`,
  `Delete`, `ChangeLooks` and `Save` and UNKNOWN elsewhere (79, mostly the
  writers `Write*`/`Scan`, which link buffer pieces): the check is for every
  text, and without ownership the model lets two texts (or a text and a
  buffer) share pieces, so a write into one list breaks another.  These
  FAILs are genuine for the stated invariant, not for Texts: the missing
  invariant is disjointness (ownership).  PROVED results that use the
  invariant are conditional on these obligations, like any `requires`.
* Row 14 (`notify`) stays FAIL in `Insert`/`Append`/`ChangeLooks`; in
  `Delete` (l.264) it is UNKNOWN with the layer (Z3 timeout under the
  quantified invariant; FAIL without the layer).
* Precision lost with the layer: 36 FAILs of round 5 are UNKNOWN, all of
  them in the classes of rows 11-15 (missing invariant/precondition, none
  a confirmed bug): overflow and NIL checks of `FindPiece` inlined into its
  callers (the walk loops are abstracted with the inferred ring invariant,
  and the remaining counterexamples go through the abstraction), the
  `ChangeLooks` walk l.275-278, `Delete` l.260-261, `Copy` l.222,
  `OpenReader` l.294 and `Delete` l.264.  Without `corpus_layer/Texts.ann`
  the results are those of round 5.
* The cost: the quantified assumption and the reachability axioms make
  Texts slower (17 min 25 s with a 300 s limit per procedure, instead of
  about 4 min; with the default 90 s, `Scan`, `WriteRealFix` and
  `WriteClock` time out).

Gaps left: the cost of the quantified object invariant (Texts is 4 times
slower and loses 36 FAILs to UNKNOWN); `prev`/`next` consistency (the backward walks of `FindPiece`,
`SplitPiece` l.195); ownership/disjointness of the structures of different
objects (the mutators' invariant obligations); the OJB scope chain is
correct but too expensive as a global invariant; `ReadAsciiStr` and the
other `OJS`/`Strings` stubs without contracts; termination of walks over
file contents.


## Seventh round: ownership, prev/next consistency, model search under object invariants

What changed (README "Владение: призрачное поле `owner`"; soundness in
`TCB.md`, "Владение" and "Поиск модели при кванторных инвариантах
объектов"):

* **Ownership ghost field** `(*@ ghost field Piece.owner: Text links: next,
  prev roots: trailer *)` (in a source or a layer).  The field exists only
  in the heap model; code cannot name it, `NEW` sets it to NIL, `p^ := r`
  does not copy it.  It changes only by automatic claims: `a.next := v`
  gives an unowned `v` the owner of `a`; `T.trailer := v` gives `v` (and
  its unowned neighbours) the owner `T`.  Ghost state does not influence
  the program, so the claim rule affects completeness only.  An object
  invariant of the owned type covers every object with a non-NIL owner
  as well as the objects of the type.
* **Local invariants instead of `Reach`**: `corpus_layer/Texts.ann` now
  says "an owned piece has non-NIL neighbours that point back to it and
  have the same owner" (two invariants, one per link), "the trailer and the
  cache of an opened text are owned by it", and "the last piece and the
  header of a buffer are unowned".  Disjointness of the rings of different
  texts follows (an owner is one text).  The quantifier trigger is a link
  read, never an owner read (that would be a matching loop).  Houdini
  proposes `v # NIL & v.owner # NIL`, `v # NIL & v.owner = X` and, for a
  loop that writes the heap, the object invariants themselves.
* **Solving with quantified object invariants** (`SolverBackend.check`):
  after the query without them (unsat = proof), a query with their ground
  instances at the heap index terms of the query and their link neighbours
  (`instantiated_objinv_script`, a weakening: unsat = proof, no matching
  loops; a negated universal goal is skolemized first); a counterexample
  of the weak query is confirmed by the pinned full query, then by the
  finite-universe strengthening of the pinned and of the unpinned query
  (`finite_universe_script`: instances on the terms U plus "no object
  outside U satisfies the guard"; its models are models of the full
  query, so sat is a genuine FAIL).  The quantified query comes last, with
  3 s.
* **OJB layer**: contracts for `OJS.Mark` and `Strings.Copy/Append/
  AppendInt` (`ensures: TRUE`: they change only their module's state or
  their VAR array) and `Strings.Write` (`-1 <= result < LEN(dest)`, all that
  OJB uses).  `Files.ReadAsciiStr` still has none.

Results (`corpus_safety.py --stub-tree corpus_layer/stubs --annotations
corpus_layer`; Texts with `--seconds 300`, OJB with the default 90 s):

| run | 6th round | now |
|---|---|---|
| OJB + layer: proved / failed / unknown | 1452 / 55 / 122 | 1452 / 69 / **108** |
| OJB time, 26 procedures | 3 min 12 s | 3 min 13 s |
| Texts + layer: analysed, timeouts (300 s) | 34 / 35, 0 | 34 / 35, 0 |
| Texts + layer: proved / failed / unknown (all obligations) | 658 / 126 / 342 | 1037 / 75 / 374 |
| Texts: object-invariant obligations failed / unknown | 5 / 79 (one invariant) | 0 / 105 (four invariants) |
| Texts: other checks failed / unknown | 121 / 263 | 75 / 269 |
| Texts: NIL checks failed / unknown | 60 / 74 | 21 / 73 |
| Texts time | 17 min 25 s | 22 min 32 s |
| obnc `Strings` | 78 / 26 / 19, 26/26 FAIL CONFIRMED | 78 / 26 / 19, 26/26 FAIL CONFIRMED (unchanged) |
| oberonc `Strings` | 213 / 14 / 52, 14 FAIL CONFIRMED | 213 / 14 / 52, 14 FAIL CONFIRMED (unchanged) |

(The "other checks" row of the 6th round counts the FAIL/UNKNOWN lines of
`corpus_safety.py`, which merge equal findings of inlined copies; the
totals row counts obligations.  Texts has more obligations now: four
invariants are checked at every exit and call instead of one.)

**OJB.**  14 UNKNOWNs become FAIL, no FAIL is lost; all of them belong to
known classes: `generateAnonymousTypeObj` l.120 (`type.typobj` with a NIL
`type`, missing precondition) and l.121 (`INC(anonRecIdx)` overflow of an
unbounded counter), `enter` l.613 (NIL `type` for a type object), `Import`
l.384-388 (`InMod` l.290 `LModtab[-ref]` from a corrupt symbol file, NIL
`mod0` when the file is bad, rows 17), `Export` l.532-550 (`OutMod` l.436,
`OutType` l.463 bounds/overflow, `obj.type` NIL, rows 10 and 17).  The
remaining 108 UNKNOWNs are dominated by `Files.ReadAsciiStr` (no contract),
loop termination over file contents and the abstracted recursive
`OutType`.

**Texts, what ownership proves** (transitions against the 6th round, by
finding line):

* The backward walk of `FindPiece` (l.179-180) and its inlined copies: NIL
  checks PROVED (the loop invariant `p # NIL & p.owner = T` is inferred);
  the overflow checks of the walk (`DEC(porg, p.len)` l.179 included) are
  FAIL (genuine: positions are not bounded).
* `SplitPiece` l.195 `q.next.prev := q`: PROVED under the precondition
  `p.owner # NIL` (an owned piece has a successor); the precondition is
  PROVED at the calls after `FindPiece`.
* Object-invariant checks PROVED in `Open`, `OpenBuf`, `FindPiece`,
  `SplitPiece`, `Attributes`, `OpenReader`, `Read`, `OpenScanner`, `Scan`,
  `OpenWriter`, `Write`, `WriteLn`, `WritePair`, `WriteClock` and the
  procedures without heap writes; in `Store`/`Close` two of four are
  UNKNOWN (the call of `T.notify` after the walks) (the 6th round could not prove `FindPiece`/`SplitPiece`, and
  reported FAIL at the exits of `Insert`, `Append`, `Delete`, `ChangeLooks`,
  `Save`).  No object-invariant check FAILs now.
* 33 FAILs and 90 UNKNOWNs of the 6th round are PROVED (NIL checks on the
  ring, `pb.prev`/`per.prev`/`pl` in `Insert`/`Delete`, the cache
  `T.pce.prev`, `p.prev.len`).  18 UNKNOWNs are FAIL again (the overflow
  checks of `FindPiece` inlined into `Append`, `Attributes`, `ChangeLooks`,
  `Delete`, `Insert`, `OpenReader`, `OpenScanner`; `OpenReader` l.294;
  `Copy` l.221-222; `Write` l.422; `Save` l.205 precondition) — among them
  most of the 36 FAILs lost in the 6th round.

**What it does not prove (gaps).**

* The object-invariant checks of `Insert`, `Append`, `Delete`, `Load`
  (and through them `Open` of a file) stay UNKNOWN: these move a chain of
  unknown length between owners (the buffer's pieces into the ring, a
  segment of the ring into the buffer, the loaded chain), and the claim
  rule gives an owner only to the ends; there is no release of
  ownership.  A transfer of ownership along a chain (with `Reach`) is the
  next step.
* `Save`, `Copy`, `ChangeLooks` and the writers `WriteString`/`WriteInt`/
  `WriteHex`/`WriteRealFix`: their invariant checks are UNKNOWN by
  timeouts (the invariants are true there: the procedures link only fresh,
  unowned pieces behind `B.last`); Houdini cannot prove the object
  invariants at the entry of their heap-writing loops in the 2 s it gives a
  candidate.
* 37 FAILs of the 6th round are UNKNOWN (timeouts), all in the mutators
  `Insert` (9), `ChangeLooks` (8), `Delete` (7), `Save` (7), `Append` (5),
  `Copy` (1): overflow of positions and lengths (`T.len + B.len`,
  `org + p.len`), `T.notify` (row 14) and buffer NIL checks (row 12).  The
  counterexample of the query without the invariants exists, but neither
  the pinned query nor the finite-universe strengthening is solved in 3 s
  (in `Insert` the strengthening takes about 20 s even without
  quantifiers).
* Time: Texts takes 22.5 min (17.4 in the 6th round, about 4 in the 5th).
  The quantified reachability axioms are gone, but there are four
  invariants instead of one and each unresolved check now runs up to six
  queries (weak, instances, pinned, two strengthenings, full).  Reducing
  this (cheaper confirmation of counterexamples, typed choice of the
  instance terms) is open.

## Eighth round (2026-12-26): `Files.ReadAsciiStr`, where the time of Texts goes

All numbers of this round come from the CP verifier (`bin/obv verify FILE
--safety --keep-going --no-confirm`), one whole-module run, one Z3 process,
on a 24-core machine (earlier rounds used the Python prototype one procedure
at a time, so their times are not comparable).  OJB: `--stubs
corpus_layer/stubs/oberonc --stubs <oberonc src: Files, OJS, Os, Out,
Strings> --annotations corpus_layer/OJB.ann`.  Texts: `--stubs
corpus_layer/stubs/po --stubs <PO Sources> --annotations
corpus_layer/Texts.ann` (and, after this round, `--annotations
corpus_layer/Texts.calls.ann`).

**`Files.ReadAsciiStr` (oberonc).**  The hand-written interface
`corpus_layer/stubs/oberonc/Files.def` gives it an exact contract taken from
`src/java/Files.java`: either `str` is unchanged (the file is in error or
`LEN(str) = 0`), or there is an index `i < LEN(str)` with `str[i] = 0X`, no
0X before it and every position after it unchanged.  Each disjunct is
realised by some file, so a counterexample through the call is exact.
`tests/corpus_files/ReadStr.obn` (gate section "corpus files"): 2 PROVED
(the last element stays 0X; positions after the terminator are kept), 2
exact FAIL (an erroneous file leaves `name[0]` arbitrary; a file `aaaaa`
overwrites `name[5]`); without the contract all four are UNKNOWN.

| OJB + layer | before | with the contract |
|---|---|---|
| proved / failed / unknown | 1349 / 71 / 173 | 1349 / 114 / 130 |
| UNKNOWN that name `ReadAsciiStr` in the reason | 64 | 0 |
| time | 23 min 41 s | 23 min 35 s |

All 43 new FAILs are row 17 (`InMod` l.290 `LModtab[-ref]` and its overflow
from a corrupt symbol file, a NIL module in `InsertImport`, inlined into
`InType`/`Import` l.313-405); no FAIL disappeared.

**Profile of Texts.**  A run with `--dump-queries` (every Z3 query with its
answer and `:rlimit` work) and `--budget` (work accounting) before the
changes: 2 h 3 min (2 h 15 min with the dumps), 910 proved / 67 failed / 509
unknown, 10880 queries, 52.8 G rlimit of Z3 work and about as much string
work of the verifier itself (building, parsing and rewriting the queries:
`Budget:` line, 31 G characters).  Per procedure (owner of the heap arrays
of the query): `Read [R: Scanner]`/`Scan` 1350+ queries, `Store` 623 and
`Close` 628 (Close inlines Store, so every check of Store is done twice),
`Delete` 451, `ChangeLooks` 497, `Save` 301, `Insert` 303 and `Append` 309
(Append is Insert at `T.len`), `WriteRealFix` about 28 min of wall time
(REAL is not interpreted, four loops and about 20 inlined `Write`s, each
with the object- and global-invariant checks).  By kind of query:

* 1639 finite-universe queries (the strengthening that turns a
  counterexample of the weak query into a real one) cost 15.9 G rlimit,
  30 % of all Z3 work.  Only `sat` is useful there.  Of the strengthenings
  of the *pinned* query, the 273 that follow an `unsat` pinned query are
  all `unsat` (a strengthening of an unsatisfiable query is
  unsatisfiable); of the 722 strengthenings of the *full* query one was
  `sat` (|U| = 13).  No strengthening with more than 32 universe terms was
  `sat` in Texts (40 on a slice with only the writers), and the 983 with
  more than 48 terms cost 9.6 G rlimit.
* The 37 mutator FAILs of the 6th round that became UNKNOWN: their weak
  query is `sat` within its budget; the pinned query with the quantified
  invariants (3 s) and the strengthenings do not finish (rlimit
  exhausted, `canceled`), so the verdict stays UNKNOWN.  More time does
  not help much: the light queries of `Store` that end `unknown` at 10 M
  rlimit need 1.8 s and become `sat` only with about 2x the budget, but
  the pinned queries of `Insert` stay `unknown` at 3x (3 s) and at 20x
  their rlimit (18-23 s).  Confirming these FAILs needs a cheaper
  confirmation (fewer instances, typed universes), not a larger budget.

**Changes.**

* `ObvSmt.Check`: no finite-universe strengthening of a pinned query that
  is already `unsat` (no loss: the strengthening would be `unsat` too).
* `ObvSmt.FiniteUniverse`: at most 48 universe terms (was 400).  This can
  only lose a FAIL confirmation (a `sat` strengthening), never a proof.
* `corpus_layer/Texts.calls.ann`: `Store` and `Insert` are called by
  contract (`calls: contract`, preconditions: an opened text, and for
  `Insert` an opened buffer).  Their bodies are checked once against the
  precondition; `Close` and `Append` check the precondition at the call
  instead of repeating every check of the callee.  A separate file because
  `Texts.ann` is also applied to the slice `tests/sema/Texts.obn`, which
  has no `Store`/`Insert`.

**Results (Texts, whole module, one Z3 process).**

| run | time | proved / failed / unknown |
|---|---|---|
| before | 2 h 3 min 31 s | 910 / 67 / 509 |
| verifier changes only (no pinned-unsat strengthening, at most 48 universe terms) | 1 h 22 min 18 s | 910 / 67 / 509 (every finding line identical) |
| and `Texts.calls.ann` | 1 h 16 min 58 s | 878 / 62 / 467 |

With the calls layer, every finding outside `Store`, `Insert`, `Close`,
`Append` is unchanged.  `Close` (21 UNKNOWN: inlined copies of the checks
of `Store` and the invariant checks at its exit) and `Append` (6 FAIL, 18
UNKNOWN: inlined copies of `Insert`, `FindPiece`, `SplitPiece`) now have
one finding each, the precondition of the callee (`Append`: FAIL, a NIL
text; `Close`: UNKNOWN, through the uncontracted `Files` calls).  `Store`
and `Insert` lose the NIL dereferences of `T.trailer`/`B.header` (2 + 2
UNKNOWN) and the FAIL of `Insert` at l.231 (`FindPiece`'s precondition),
which are now the precondition.  The 37 mutator UNKNOWNs (6th-round FAILs)
are unchanged: confirming them needs a cheaper confirmation, see above.
