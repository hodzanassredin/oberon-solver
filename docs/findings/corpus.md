# Safety run over a real-code corpus

This note covers the language-coverage work (SET, REAL, nested procedures,
imports with stubs, POINTER TO RECORD) and its first run on real modules,
and the second round: module invariants with an external annotation layer,
procedure types with contracts, and string constants (see "Second round"
below for what changed).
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
python3 -I scripts/corpus_census.py FILE...      # 95 modules
python3 -I scripts/corpus_safety.py --stubs DIR --annotations corpus_layer FILE   # safety, per procedure
```

| corpus  | modules | procedures | analysable (1st round) | analysable (now) | lines  | analysable lines (1st) | analysable lines (now) |
|---------|--------:|-----------:|------------:|------------:|-------:|---------:|---------:|
| po      | 48      | 623        | 278         | 305         | 8054   | 2662     | 2949     |
| obnc    | 28      | 138        | 136         | 137         | 1037   | 1001     | 1004     |
| oberonc | 19      | 270        | 87          | 98          | 4951   | 1021     | 1257     |
| **all** | 95      | 1031       | **501 (48.6%)** | **540 (52.4%)** | 14042 | **4684 (33.4%)** | **5210 (37.1%)** |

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

Remaining blockers after the second round (first error per procedure), from
the census output:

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

Second-round runs use `scripts/corpus_safety.py` (one procedure at a time,
90 s each, `--stubs` as before, PO sources as stubs for Texts). The obnc and
oberonc `Strings` and `OJS` results did not change (same counts, same
confirmations). OJS is still 8 of 20 (counting the module body): `keyTab`
is an array of records, and `read` uses oberonc's built-in `AND`.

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
| 14 | `Texts.Insert` (l.243) and its caller `Append` (round 2) | nil (call through NIL procedure variable) | missing precondition | `T.notify(T, insert, pos, end)` is called without a NIL test, and so are `Delete` (l.264) and `ChangeLooks` (l.280) (those two time out). `Texts.Open` does not set `notify`, and `Save` (l.158) does test `T.notify # NIL`. Clients set `T.notify` right after `NEW(T)` (TextFrames l.827, Graphics l.676), so this is a convention: a text that is opened with `Texts.Open` and then changed before a notifier is installed traps. |

New bugs: only rows 1-2 are confirmed bugs, and they are low severity. Both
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

## Gaps found by the run

* **Interfaces of system modules** (Display, Viewers, Oberon, Kernel, and
  ORG's `Item` for ORP). These need handwritten `.def` stubs, because their
  sources use SYSTEM features that the stub reader cannot see past. This is
  now the dominant blocker.
* **Arrays of records** (`keyTab` in OJS, `DirPage`, OJP `CasePart`) and type
  tests on VAR record parameters.
* **Heap invariants** (reachability, list segments, non-NIL chains). Module
  invariants cover the global roots (`topScope`), but they cannot cover the
  Texts piece list (rows 11 and 13) or array contents (`GModtab[i] # NIL`
  for `i < nofGMods`).
* **Performance**: 12 Texts procedures and the OJB module body exceed the
  limit in safety mode. Procedure types made 10 more compiler procedures
  reachable, and these exceed 20 s in the census. All of them are deeply
  nested IF/CASE trees with inlined callees.
