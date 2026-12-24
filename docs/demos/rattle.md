# Demo: Rattle examples ported to Oberon-07

Four Rattle programs were ported to strict Oberon-07 under `examples/rattle/`.
Each port:

* compiles with OBNC (`scripts/check_obnc.sh` now covers `examples/rattle/*.obn`);
* verifies in contract mode with every obligation PROVED;
* has a broken twin that the verifier rejects.

`tests/test_rattle.py` locks in all of these verdicts. With OBNC installed, the
same test also runs the ports and compares their output with zlib and RFC 1951:

* Inflate decodes the output of zlib's `Z_FIXED` raw deflate;
* both Adler-32 procedures give `zlib.adler32`;
* `NextCode` gives `0 0 0 2 14` on the RFC 1951 example lengths (3,3,3,3,3,2,4,4).

Command used for every example:

```sh
python3 -m oberon_verifier --check-overflow examples/rattle/<file>.obn
```

The Rattle sources come from the scout download and were only read; none are
committed. The files used:

* `examples/zlib/format/src/{adler32,huffman,deflate,tables}.rt` with their `specs/`;
* `third_party/adler2/checksum/src/lib.rt`;
* `third_party/lean-zip/lean_blocks/src/codes.rt`;
* `tests/programs/by_hand/scan/src/lib.rt`.

## Side-by-side

"Rattle" lists what the Rattle source proves:

* a `#![total]`/`#[total]` crate proves termination and no panic;
* plain Rattle makes every `+ - * / %` and every index a proof obligation (GUIDE.md, "Panics abort");
* `ensures` gives the functional postcondition.

Times are for the whole file: wall clock on this machine, Z3 4.8.12, default 10 s timeout. Rattle was not built here (a bootstrap takes 4 to 6 hours), so its time is not measured.

| Example / property | Proved in Rattle | Proved here | Obligations (here) | Time (here) |
|---|---|---|---|---|
| **Adler-32** `adler32.obn` (total) | | | **80** | **1.2 s** |
| bounds | yes | yes | 5 | |
| no overflow | yes (u32/u64) | yes, signed 32-bit, `--check-overflow` | 17 | |
| termination | yes (`#![total]`) | yes (`decreases`) | 13 | |
| result = spec fold (`twin.adler32` = `foldl step (1,0)`) | yes | yes, per-byte `Checksum` and the blocked, deferred-modulo `ChecksumBlocked` | 6 post + 39 invariant | |
| blocked sums stay in range (adler2 `BLOCK`, `small`) | yes (u32, block 4096) | yes (signed 32-bit, block 2048) | part of the 17 overflow obligations | |
| **first_zero** `first_zero.obn` (total) | | | **11** | **0.3 s** |
| bounds (Rattle: raw-pointer reads) | yes | yes (index reads) | 1 | |
| termination | yes (`#[total]`) | yes | 2 | |
| `IsFirstZero`: in range, no 0 before, 0 at result if < len | yes | yes, the same three conjuncts (one with `FORALL`) | 3 post + 4 invariant | |
| **Huffman count → bl_count → next_code** `huffman.obn` (total) | | | **34** | **0.3 s** |
| `count` = spec `count` (recursive `CountR`, TASK.md 10.2) | yes | yes | 2 post | |
| `bl_count` = spec `bl_count` (`BlCountR`) | yes | yes | 2 post | |
| `next_code` = spec `next_code` (recursive `NextCodeR`) under `Fits` | yes | yes (needs only `length ≤ 320`) | 2 post | |
| the recursive specs terminate | yes (AnTT) | yes (`measure:` checked by Z3) | 4 | |
| no overflow | yes (usize, 64-bit: trivial) | yes, 32-bit: next_code(b) ≤ 640·(2^b − 1) | 6 | |
| termination | yes | yes | 5 | |
| **Fixed-block inflate** `inflate.obn` (total) | | | **363** | **7.2 s** |
| bounds (input bits, output buffer, back-reference) | yes | yes | 7 bounds + 51 call preconditions | |
| no overflow, shift counts, `CHR` range, `CASE` exhaustive | yes | yes | 80 + 3 + 2 + 2 | |
| termination of the symbol loop | yes (total) | yes (`decreases 2·(bits left) + live`) | 57 (all loops) | |
| one literal/length symbol: code read = RFC 3.2.6 table | via `Code::symbol` = `twin.symbol` | yes: `code = Msb(in, old pos, len, 0)` and the symbol↔code table | `DecodeLit` posts | |
| `copy_back` = `twin.copy_back` | yes | yes: new bytes copy from `k - dist`, prefix unchanged (`FORALL`) | `CopyBack` posts | |
| whole stream = `twin.inflate` / `twin.symbols` | yes | **no** (per-step only) | – | |
| stored and dynamic blocks, zlib wrapper | yes | **not ported** | – | |

Broken twins (`examples/rattle/*_bad.obn`):

| Twin | Bug | Verdict | Reason reported |
|---|---|---|---|
| `adler32_bad.obn` | `Checksum` updates the second sum before the first | FAIL (plus UNKNOWN on the `SumA` invariant) | loop invariant preservation (`b = SumB…`), counterexample: one byte `0FFX` |
| `adler32_block_bad.obn` | `Block = 4096`, Rattle's u32 block size | UNKNOWN on 2 overflow checks, never PROVED | a counterexample needs about 2900 input bytes, too many for Z3 to unfold the recursive spec fold. The bound is false for signed 32-bit. |
| `first_zero_bad.obn` | the loop tests `s[i]` before `i < LEN(s)` | FAIL | array bounds: `LEN(s) = 0`, `i = 0` |
| `huffman_bad.obn` | `BlCount` forgets `bl_count(0) = 0` | FAIL | `BlCount` postcondition #1: `b = 0`, `ls = [0]`, Count = 1 |
| `inflate_bad.obn` | the match distance is not checked against `outLen` | FAIL (plus UNKNOWN on another path) | precondition #1 of `CopyBack` (`dist ≤ outLen`): a concrete bit stream with a back-reference before the start |

## Where we are weaker

1. **Trust base.** Rattle carries proofs down to x86 machine code, and the
   adler2 `block` is hand-written AVX-512 assembly with a proof. Here the OBNC
   compiler, the C compiler, the runtime and Z3 4.8.12 are all trusted (see
   `TCB.md`). The SIMD block was not ported. Its contract (sums of a block, no
   modulus) is what `ChecksumBlocked`'s inner loop proves for scalar code.
2. **Some specification twins are still code.** Rattle's specs are AnTT
   functions. Since TASK.md 10.2 a specification may be a recursive
   `definition:` with a checked `measure:` (and `ITE`); `huffman.obn` now uses
   `CountR`/`BlCountR`/`NextCodeR` written like `specs/Huffman.antt`, on
   mathematical integers, with no overflow guards and no "checked only against
   itself" warning. Induction lemmas about such functions can be proved by the
   Lean 4 kernel (`lemma:`/`lean:`, TASK.md 10.1, `examples/lean/count_lemma.obn`).
   Still code: `SumA`/`SumB` (Adler-32: specification parameters cannot be
   `ARRAY OF CHAR` and `ORD` is not a specification function yet) and `Msb` in
   inflate. These are ordinary Oberon-07 folds; the verifier derives their
   meaning from the code ("checked only against itself"). They are faithful
   transcriptions of the Rattle specs, with these deviations, all documented
   in the sources:
   * Each fold starts from an arbitrary state `(i0, acc0)`. This lets an
     invariant say "finishing the fold from here gives the answer".
   * The twins carry guards that keep their own code free of overflow:
     * Adler: `a0 MOD M` and `b0 MOD M` on entry;
     * `Msb`: the input range, and `acc < 2^30`.

     The implementations must prove every guard in order to unfold the fold,
     so the guards never cut a real run short.
3. **Return types.** Rattle's `adler32` returns `s2·65536 + s1` as a `u32`.
   That value does not fit a signed 32-bit `INTEGER`, so `Checksum` returns
   the two sums.
4. **Inflate scope.** Rattle proves that the whole decoder equals a
   parser-combinator spec (`twin.inflate`), for stored, fixed and dynamic
   blocks and the zlib wrapper. The port proves less:
   * one fixed block only;
   * safety and termination of the full symbol loop;
   * functional correctness per step only: one literal/length code, and
     `copy_back`.

   It does not prove "output = spec decode of the bit stream". Extra-bit
   numbers (`GetBits`) are only proved to be in range (`v < 2^13`), not
   equal to an LSB-first spec. The literal/length code is decoded against
   the RFC table directly, not through a `Code` built from
   `fixed_lengths()`.
5. **Huffman step 3 and Kraft.** These were not ported:
   * `code_of`, `word`, `symbol` (step 3);
   * `used`/`is_complete` (the Kraft sum).
6. **Automation limits.**
   * The verifier finds no counterexample for the Block = 4096 bug. The
     verdict is UNKNOWN, which is sound but less informative than Rattle's
     failed proof.
   * Quantified obligations that mention recursive helpers cannot go to the
     proof pipeline (`FOL bridge rejected ... h_*_loop`).

## Where we are stronger or different

1. **Signed 32-bit overflow is a real constraint here.** Rattle's
   `next_code` runs in 64-bit `usize`, where overflow is impossible.
   * Here `next_code(b) ≤ 640·(2^b − 1)` had to be proved, so that every
     intermediate fits.
   * For Adler-32 the deferred-modulo block size had to be derived again:
     b ≤ (M−1) + Block·(M−1+255·Block) < 2^31 gives Block = 2048. The broken
     twin shows that Rattle's 4096 is not provable here.
2. **Weaker precondition for `next_code`.** Rattle's `Fits` also asks that
   every length is ≤ 15. The port drops that half: it is not needed for
   next_code's functional result or its bounds.
3. **Cost.**
   * All four ports verify in about 9 s in total, with no hand-written
     proofs or lemmas. The only proof aids are loop invariants (executable
     `ASSERT`s, so they are also checked at run time) and a few ghost
     invariants.
   * Rattle examples need tactic scripts or hand proofs: `proofs/*.antt`,
     for example `Adler32.antt` and `CodeLaws.antt`.
4. **Runtime cross-check.** The ports are ordinary Oberon-07. The test suite
   compiles them with OBNC and checks them against zlib and the RFC. The
   twins are executable as well: they run inside the loop-invariant
   `ASSERT`s.

## Verifier changes made for this demo

All changes are covered by tests in `tests/test_rattle.py`, and the existing
suite still passes.

* **`--check-overflow`** (contract mode):
  * `INTEGER` is treated as 32-bit;
  * `+ - *`, unary minus, `ABS` and `LSL` in executable code get `overflow`
    obligations;
  * inputs, havocked values and `LEN` get range facts;
  * specifications stay mathematical;
  * it cannot be combined with `--bitvec`.
* **Helper loop parameters.** The derived `H$loop` takes only the parameters
  that the loop reads. Dropping an unread argument is sound, and it makes the
  invariant "fold from here" provable by a single unfolding.
* **Helpers on `ARRAY OF CHAR`**, and the pure builtins `ORD`, `ODD`, `ABS`,
  `ASR`, `LSL` in helper code. Shift counts are proved when the helper body
  is verified.
* **Unfold-once retry** (`SMTBuilder.build_unfold_once_query`):
  * Before the normal query, a short query makes helper functions
    uninterpreted and adds one instance of the definition for each
    application.
  * This is an abstraction of the full query, so only `unsat` is used.
  * Without it, Z3 4.8.12 times out on the invariants of the
    deferred-modulo loop (`ChecksumBlocked`). The per-byte loops were proved
    without it.
* **`old` in ghost loop invariants** (`(*@ invariant: ... *)`). Executable
  `ASSERT`s still reject `old`.
