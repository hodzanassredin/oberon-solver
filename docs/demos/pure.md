# Demo: pure Oberon-07, contracts without annotations (`--pure`)

`--pure` reads every contract from executable Oberon-07 code. The source may
not contain a single `(*@ ... *)` comment; the verifier rejects one. The
conventions are:

| Role | Pure Oberon-07 convention |
|---|---|
| precondition | the leading `ASSERT` statements of the body that read only parameters, module variables and constants |
| postcondition | the trailing `ASSERT` statements: right before the final `RETURN`, or at the end of a proper procedure |
| `result` | the local returned by `RETURN r` |
| `old e` | a snapshot `l := e` in the entry prefix: `l` is a local that is never written again, `e` is a designator or `LEN` of one |
| loop invariant | the leading `ASSERT` statements of a loop body (unchanged) |
| type invariant | a procedure `<T>Inv` or `<T>Invariant` (or `Inv`/`Invariant` if the module has one record type) with one `VAR` parameter of type `T` and a body of `ASSERT`s only |
| `decreases` | inferred: candidates from the loop condition, each tried with Z3 |
| quantifier | a helper function procedure (as before, its meaning is derived from its code) |

```sh
python3 -m oberon_verifier --pure examples/pure/ring_invariant.obn
python3 -m oberon_verifier --pure --check-overflow examples/pure/adler32.obn
```

The derived contract is printed as `note: pure: ...` lines: each clause and
its source line, every `ASSERT` that stays a local check (with the reason),
the type-invariant links and the inferred ranking functions.

Implementation: `oberon_verifier/pure.py`. It turns the conventions into
ordinary contract annotations on the AST and runs the normal contract-mode
verifier. Nothing changes in the VC generator, so the soundness argument is
the one for annotated code. The derived clauses are proved like written ones,
and the `ASSERT` statements stay in the body and are checked at their program
point too. A wrong guess (a snapshot that is not one, an `ASSERT` that is not
meant as a postcondition) can only give a weaker or an unprovable contract. It
can never make a false obligation PROVED. Some details:

* **Snapshots.** `l := e` counts only in the entry prefix, which is the
  sequence of leading `ASSERT`s, snapshots and invariant calls. The local
  must not be written anywhere else: no assignment, no `FOR` variable, no
  `VAR` argument. A call of an unknown procedure counts as a write of every
  argument. In a postcondition, a designator whose root is a snapshot becomes
  `old (e...)`, provided that its index expressions read only snapshots and
  constants.
* **Postconditions that cannot be clauses** stay local checks: an `ASSERT`
  that still mentions a local, and one that mentions a value parameter the
  body changes (its meaning for the caller would be ambiguous).
* **Helpers.** A procedure that is called from an `ASSERT` is a helper. It
  gets no contract, because a helper with `requires`/`ensures` would stop
  being a helper. Invariant procedures get no contract either.
* **Ranking functions.** Candidates come from the comparisons of the loop
  condition: `b - a` for `a < b`, `b - a + 1` for `a <= b`, both directions
  for `#`, every conjunct of `&`, and the negated condition of
  `REPEAT ... UNTIL` (split on `OR`). A candidate must read a variable that
  the body writes. Comparisons with a literal bound (`0 <= i`) are tried last,
  and CHAR/string comparisons are skipped. The verifier runs with the first
  candidate of every loop:
  * a candidate whose `loop variant` obligations FAIL is replaced by the next;
  * one that is UNKNOWN is replaced only in a round where nothing failed.
    An UNKNOWN that comes only from a helper that is not yet verified ("relies
    on helper") is not a verdict on the candidate.

  Rounds re-verify only the procedures whose loop changed, or everything when
  the loop belongs to a helper. If no candidate proves, the loop gets a
  `loop termination` obligation that is UNKNOWN.

## Annotated vs pure

Each annotated example has a pure twin in `examples/pure/`. The twins
compile with OBNC (`scripts/check_obnc.sh`), and `tests/test_pure.py` locks
in the verdicts. The Rattle ports run with `--check-overflow`, as in
`docs/demos/rattle.md`; the others run without it. The clause counts cover
`requires`, `ensures`, `decreases`, ghost loop `invariant`s and the
type-invariant links.

| Example | Annotated: clauses | obligations | proved | Pure: obligations | proved | unknown | contracts expressible | Time (ann. / pure) |
|---|---:|---:|---:|---:|---:|---:|---|---|
| `loop` | 2 | 3 | 3 | 7 | 7 | 0 | 2/2, and termination is inferred (`n - i`) | 0.1 / 0.2 s |
| `function` | 2 | 1 | 1 | 3 | 3 | 0 | 2/2 | 0.1 / 0.1 s |
| `calls` | 4 | 3 | 3 | 7 | 7 | 0 | 4/4 | 0.1 / 0.2 s |
| `globals` | 5 | 4 | 4 | 9 | 9 | 0 | 5/5 | 0.1 / 0.2 s |
| `arrays` | 5 | 6 | 6 | 15 | 15 | 0 | 5/5 (`old a[i]` and `old LEN(a)` through scalar snapshots) | 0.1 / 0.3 s |
| `ring_invariant` | 10 | 38 | 38 | 47 | 47 | 0 | 10/10 (`r.data = old r.data` through the helper `SameData`) | 0.6 / 0.7 s |
| `bounded_buffer` | 8 | 25 | 25 | 37 | 37 | 0 | 8/8 (both invariant links by name) | 0.4 / 0.5 s |
| Rattle `adler32` | 11 | 80 | 80 | 86 | 86 | 0 | 11/11 (all 5 `decreases` inferred) | 1.2 / 1.3 s |
| Rattle `first_zero` | 5 | 11 | 11 | 20 | 20 | 0 | 5/5 (2 `FORALL`s through the helper `NoZeroBefore`) | 0.3 / 0.6 s |
| Rattle `huffman` | 11 | 41 | 41 | 51 | 51 | 0 | 11/11 | 0.6 / 0.8 s |
| Rattle `inflate` | 34 | 363 | 363 | 420 | 418 | 2 | 31/34 (see below) | 6 / 53 s |
| **total** | **97** | **575** | **575** | **702** | **700** | **2** | **94/97 (96.9%)** | |

Pure runs have more obligations, for two reasons. The `ASSERT`s that carry
the contract are also runtime checks, so they are proved at their program
point as well; these obligations are cheap. And every loop gets a termination
proof, including the loops that the annotated versions leave without
`decreases` (partial correctness). The pure `inflate` takes longer because
two queries reach the 10 s Z3 timeout and the candidate search re-runs the
helper procedures.

What the pure `inflate` loses:

1. `CopyBack`: `FORALL k < old outLen: out[k] = old out[k]` is a frame
   condition over the old value of an open array. Oberon-07 cannot copy an
   open array into a local, so there is no snapshot. The clause and its ghost
   loop invariant are **dropped**. The contract gets weaker. `Inflate` does
   not need it, so nothing downstream changes.
2. `CopyBack`: `FORALL k in [old outLen, outLen): out[k] = out[k - dist]`
   **degrades to the helper** `Copied(out, start, n, dist)`. The postcondition
   and the entry of the loop invariant are proved. Preservation of the loop
   invariant is **UNKNOWN**: after `out[outLen] := ...` it needs
   `Copied(out', start, i, dist) = Copied(out, start, i, dist)` for an array
   changed outside the range, which is a frame lemma by induction that one
   unfolding cannot give.
3. `Inflate`: the measure `2 * (8 * LEN(in) - pos) + live` is not a
   difference of the loop condition (`live = 1`). Termination is **UNKNOWN**.

## What cannot be expressed in pure Oberon-07, and how it degrades

| Annotated construct | Pure Oberon-07 | Degrades to |
|---|---|---|
| `FORALL`/`EXISTS` in `requires`/`ensures`/loop invariants | a helper function procedure with a loop; its meaning is derived from its code | proved when one unfolding of the helper suffices: write the helper so that its loop peels off the element the caller's loop touches (`NoZeroBefore` scans downwards). Otherwise UNKNOWN, e.g. frame lemmas (`Copied`) |
| `definition:` of a helper (proved equivalent to its code) | none (no annotation) | the helper is "checked only against itself" (a warning); proofs still use the definition derived from the code |
| `old` of a scalar, a record field, an array element, `LEN` | a snapshot local at entry | fully expressible |
| `old` of a fixed-size array or record | a snapshot copy; `=` on arrays is not Oberon-07, so comparisons go through a helper (`SameData`) | helper; proved in the examples |
| `old` of an open array (`ARRAY OF T` parameter) | impossible: no local can hold it | the clause is dropped (weaker contract), and callers that need it get UNKNOWN |
| `p -> q` | `~p OR q` | fully expressible |
| `result` of `RETURN expr` | `r := expr; ...; RETURN r` | fully expressible (a rewrite) |
| a postcondition about a value parameter that the body changes | none | stays a local check, not part of the contract |
| `decreases` that is not a difference from the loop condition (lexicographic, weighted sums, flag-controlled loops) | none | termination UNKNOWN |
| `(*@ invariant: P *)` on a type | the naming convention `<T>Inv`/`<T>Invariant` | fully expressible if the name follows the convention |
| `(*@ module invariant: P *)` | no convention yet (a `ModuleInv` procedure would be the analogue) | not expressible: lost |
| contracts of procedure *types* | none: a type declaration has no body | not expressible: calls through such variables become havoc calls |
| contracts of helpers (a helper is pure and total by construction) | a helper's own `ASSERT`s stay checks | a helper that needs a precondition must guard its loop instead (`Msb`, `Copied`) |

Overall, 94 of the 97 annotated clauses in the eleven examples can be written
as plain Oberon-07 code. Every derived contract is proved, except for one
helper frame lemma and one termination measure, which stay UNKNOWN. The
price is a few extra locals (snapshots, result variables) and helper
procedures for the quantifiers.
