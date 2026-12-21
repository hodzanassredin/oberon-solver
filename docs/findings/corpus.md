# Safety run over a real-code corpus

This note covers the language-coverage work (SET, REAL, nested procedures,
imports with stubs, POINTER TO RECORD) and its first run on real modules.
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
```

| corpus  | modules | procedures | analysable    | lines  | analysable lines |
|---------|--------:|-----------:|--------------:|-------:|-----------------:|
| po      | 48      | 623        | 278           | 8054   | 2662             |
| obnc    | 28      | 138        | 136           | 1037   | 1001             |
| oberonc | 19      | 270        | 87            | 4951   | 1021             |
| **all** | 95      | 1031       | **501 (48.6%)** | 14042 | **4684 (33.4%)** |

The earlier scout estimate was 187 of 1285 procedures (14.6%), or 798 of
17162 lines (4.6%). That estimate came from a token-level feature count
(`scout/tools/analyze.py`). It also counted nested procedures and DEFINITION
modules, so the two denominators differ. The census excludes DEFINITION
files: they are interfaces, used as stubs. Most obnc library modules are
implemented in C, and their `.obn` bodies are short or empty. That is why the
obnc share is so high.

Remaining blockers (first error per procedure), from the census output:

| count | blocker |
|------:|---------|
| 241 | declarations from modules without a usable interface. Examples: Display/Viewers/Oberon (SYSTEM-heavy, cannot be stubbed automatically), oberonc `ClassFormat` (char literal `7FFX`, i.e. Unicode CHAR). Records extending such types (`Frame`, `Viewer`) and constants such as `Display.white` are unresolved. |
| 154 | knock-on: the procedure calls one that was itself skipped (`calls X, which was skipped: ...`) |
| 70  | procedure types / procedure variables (`Notifier`, `Handler`, the forward variable `expression` in ORP/OJP/LSC), and calls through them |
| 34  | `SYSTEM.BIT`, `SYSTEM.H` and other low-level SYSTEM features (Kernel, RS232, SCC, Files) |
| 8   | symbolic execution over 20 s (large procedures with many nested IF/loops) |
| 7   | arrays of records (`keyTab`, `DirPage`) |
| 18  | other: assignment of string constants to longer `ARRAY OF CHAR`, message records extending unresolved bases, type tests on VAR record parameters, oberonc built-in `AND` |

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
| PO `Texts` (pointers, imports) | 19 / 34 (8 timeouts) | 114 | 57 | 38 | by reading the code |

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
| 7 | `OJB.InsertObj/thisObj/CloseScope/CheckUnused...` (11 NIL) | nil | missing invariant | `topScope`/`universe` are non-NIL after `Init` and `OpenScope`. Without module invariants the tool must assume NIL. |
| 8 | `OJB.CheckUnused` (l.185) | nil | missing precondition | `WHILE i < parsNum DO x := x.next ...` assumes the scope holds at least `parsNum` objects. |
| 9 | `OJB.thisObj` (l.131) | set_range | missing invariant | `x.class IN {...}`: `class` is always a small constant. OBNC would not trap anyway (`IN` is not range-checked). |
| 10 | `OJB.GetModFrom` (l.88-90), `OutMod` (l.438), `type` (l.605) | overflow/bounds | missing invariant / precondition | `-obj.lev` needs `lev > MIN(INTEGER)`; `LTyptab[ref]` needs `ref` in range. Both are guaranteed by the symbol-file reader. |
| 11 | `Texts.FindPiece` (l.176-180) and its callers `OpenReader/Attributes/OpenScanner/Pos` | nil/overflow | missing invariant | The piece list is a cyclic doubly linked list with a sentinel `trailer`. The tool sees an arbitrary heap, so `p.next`/`p.prev` may be NIL. |
| 12 | `Texts.OpenBuf` (l.170), `Copy` (l.221-225), `Write` (l.422) and its callers | nil | missing precondition | `B`/`W.buf` must be allocated, by `NEW` or `OpenWriter`, before use. |
| 13 | `Texts.SplitPiece` (l.190-195) | nil/overflow | missing invariant | Same piece-list invariant as row 11. |

New bugs: only rows 1-2 are confirmed bugs, and they are low severity. Both
are the same defect: a bounds check written as `at + k < LEN(...)` overflows
before it can protect anything. There were no false alarms in the sense of a
wrong FAIL: every exact FAIL that could be replayed was reproduced. All other
pointer findings come from missing structural invariants. Expressing those
would need module invariants and heap predicates (a list segment, a
non-NIL scope chain). The tool does not have those yet.

## Gaps found by the run

* **Procedure variables** are the main remaining language gap. They block
  forward references in the compilers (`expression`), notifiers and handlers.
* **Interfaces of system modules** (Display, Viewers, Oberon, Kernel). These
  need handwritten `.def` stubs: their sources use SYSTEM features that the
  stub reader cannot see past.
* **Arrays of records** and type tests on VAR record parameters.
* **Module invariants**, plus a heap invariant language (reachability,
  non-NIL chains). Without them, every pointer-heavy module produces many
  missing-invariant NIL findings.
* **Performance**: 8 large Texts procedures, and some compiler procedures,
  exceed 90 s in safety mode. Those are deeply nested IF/CASE trees with
  inlined callees.
