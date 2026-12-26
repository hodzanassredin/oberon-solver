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
| **Adler-32** `adler32.obn` (total) | | | **59** | **0.4 s** |
| bounds, no overflow (signed 32-bit, `--check-overflow`), termination | yes (u32/u64, `#![total]`) | yes | | |
| result = spec fold (`twin.adler32` = `foldl step (1,0)`) | yes | yes: recursive specification `SA`/`SB` (TASK.md 10.5), per-byte `Checksum` and blocked `ChecksumBlocked` | 6 post + invariants | |
| blocked sums stay in range (adler2 `BLOCK`, `small`) | yes (u32, block 4096) | yes: signed 32-bit with block 2048; **block 4096 with `LONGINT`** in `examples/formal/Adler32Long.cp` (47/47) | | |
| **first_zero** `first_zero.obn` (total) | | | **11** | **0.3 s** |
| bounds (Rattle: raw-pointer reads) | yes | yes (index reads) | 1 | |
| termination | yes (`#[total]`) | yes | 2 | |
| `IsFirstZero`: in range, no 0 before, 0 at result if < len | yes | yes, the same three conjuncts (one with `FORALL`) | 3 post + 4 invariant | |
| **Huffman count → bl_count → next_code → code_of/word/symbol, Kraft** `huffman.obn` (total) | | | **127** | **0.6 s** |
| `count` = spec `count` (recursive `CountR`, TASK.md 10.2) | yes | yes | 2 post | |
| `bl_count` = spec `bl_count` (`BlCountR`) | yes | yes | 2 post | |
| `next_code` = spec `next_code` (recursive `NextCodeR`) under `Fits` | yes | yes (needs only `length ≤ 320`) | 2 post | |
| the recursive specs terminate | yes (AnTT) | yes (`measure:` checked by Z3) | 4 | |
| no overflow | yes (usize, 64-bit: trivial) | yes, 32-bit: next_code(b) ≤ 640·(2^b − 1) | 6 | |
| termination | yes | yes | 5 | |
| step 3: `code_of`, `word`, `symbol` (TASK.md 10.4) | yes | yes: `CodeOf` = `CodeR`, `WordBit` = bit j of the code, MSB first, `Symbol` = least symbol with that length and code (`NoneBelowR`) | posts |  |
| codes of one length are distinct | yes | yes, induction lemma `BelowMono` on Lean 4 (`examples/lean/code_unique.obn`) | 1 lemma | |
| Kraft `used`/`is_complete` | yes | yes: `Used` = `KraftR` (Σ 2^(15−len)), `IsComplete` ⇔ = 2^15 | | |
| a code fits in its length (needs used ≤ 2^15) | yes | yes: `Fits` — `KraftR ≤ 2^15` ⇒ `CodeR < 2^len`, four induction lemmas on Lean 4 (`examples/lean/code_fits.obn`) | 4 lemmas + 1 post | |
| **Inflate: stored + fixed blocks, zlib wrapper** `inflate.obn` (total) | | | **503** | **8 s** |
| bounds (input bits, output buffer, back-reference) | yes | yes | 7 bounds + 51 call preconditions | |
| no overflow, shift counts, `CHR` range, `CASE` exhaustive | yes | yes | 80 + 3 + 2 + 2 | |
| termination of the symbol loop | yes (total) | yes (`decreases 2·(bits left) + live`) | 57 (all loops) | |
| one literal/length symbol: code read = RFC 3.2.6 table | via `Code::symbol` = `twin.symbol` | yes: `code = MsbR(in, old pos, len, 0)` (recursive spec) and the symbol↔code table | `DecodeLit` posts | |
| extra bits, LSB first (`GetBits`) | yes | yes: `v = LsbR(in, old pos, n)` (TASK.md 10.3) | `GetBits` posts | |
| stored block (RFC 1951 3.2.4) | yes | yes: LEN = ~NLEN, output = the input bytes (`FORALL`) | `StoredBlock` posts | |
| zlib wrapper (RFC 1950) | yes | yes: header check = RFC 2.2, trailer compared with the Adler-32 spec of the output (`SA`/`SB`) | `ZlibHeaderOk`, `Adler` posts | |
| `copy_back` = `twin.copy_back` | yes | yes: new bytes copy from `k - dist`, prefix unchanged (`FORALL`) | `CopyBack` posts | |
| whole stream = `twin.inflate` / `twin.symbols` | yes | **no** (per-step only) | – | |
| dynamic blocks; literal code through `Code` of `fixed_lengths()` | yes | **not ported** (dynamic block = decoding failure) | – | |

Broken twins (`examples/rattle/*_bad.obn`):

| Twin | Bug | Verdict | Reason reported |
|---|---|---|---|
| `adler32_bad.obn` | `Checksum` updates the second sum before the first | FAIL | loop invariant preservation (`a = SA(s, i) & b = SB(s, i)`) |
| `adler32_block_bad.obn` | `Block = 4096`, Rattle's u32 block size | FAIL (TASK.md 10.5; was UNKNOWN) | integer overflow on `b := b + a`: with the recursive specification the counterexample is a loop state allowed by the block invariants, no unfolding of the fold is needed. The bound is false for signed 32-bit. |
| `first_zero_bad.obn` | the loop tests `s[i]` before `i < LEN(s)` | FAIL | array bounds: `LEN(s) = 0`, `i = 0` |
| `huffman_bad.obn` | `BlCount` forgets `bl_count(0) = 0` | FAIL | `BlCount` postcondition #1: `b = 0`, `ls = [0]`, Count = 1 |
| `Adler32LongBad.cp` | the second sum is reduced `MOD (M + 1)` at the end of a block | FAIL | loop invariant preservation |
| `inflate_bad.obn` | the match distance is not checked against `outLen` | FAIL | precondition #1 of `CopyBack` (`dist ≤ outLen`): a concrete bit stream with a back-reference before the start |

## Where we are weaker

1. **Trust base.** Rattle carries proofs down to x86 machine code, and the
   adler2 `block` is hand-written AVX-512 assembly with a proof. Here the OBNC
   compiler, the C compiler, the runtime and Z3 4.8.12 are all trusted (see
   `TCB.md`). The SIMD block was not ported. Its contract (sums of a block, no
   modulus) is what `ChecksumBlocked`'s inner loop proves for scalar code.
   `--certify` (TASK.md 10.6) replaces trust in Z3 by a checked Alethe proof
   where it can: cvc5 re-proves each obligation, at `dsl-rewrite`
   granularity when needed, and carcara checks the proof with cvc5's RARE
   rules (`certify/cvc5-1.3.1.rare`, trusted input). For `adler32.obn`
   (recursive definitions) 34 of 59 obligations get a hole-free checked
   proof, the other 25 are checked with trusted holes (`div`/`mod`
   reductions, AC normalisation).
2. **Specification twins.** Rattle's specs are AnTT functions. Since TASK.md
   10.2 a specification may be a recursive `definition:` with a checked
   `measure:` (and `ITE`), with `ARRAY OF CHAR` parameters and `ORD`, `ODD`,
   `ASR` (10.3/10.5). No example uses a code twin any more: Huffman
   (`CountR`, `BlCountR`, `NextCodeR`, `CodeR`, `KraftR`), Adler-32 (`SA`,
   `SB` over the prefix, as `foldl step (1, 0)`) and inflate (`MsbR`, `LsbR`)
   are recursive functions on mathematical integers. Induction lemmas about
   them can be proved by the Lean 4 kernel (`lemma:`/`lean:`, TASK.md 10.1).
3. **Return types.** Rattle's `adler32` returns `s2·65536 + s1` as a `u32`.
   That value does not fit a signed 32-bit `INTEGER`, so `Checksum` returns
   the two sums.
4. **Inflate scope.** Rattle proves that the whole decoder equals a
   parser-combinator spec (`twin.inflate`), for stored, fixed and dynamic
   blocks and the zlib wrapper. The port (TASK.md 10.3) has stored and fixed
   blocks, the block loop up to BFINAL and the zlib wrapper with the Adler-32
   trailer, all safe and terminating, but functional correctness is still
   per step: one literal/length code (`MsbR`), extra bits (`LsbR`),
   `copy_back`, a stored block (output = input bytes), the zlib header and
   trailer. It does not prove "output = spec decode of the bit stream";
   dynamic blocks are a decoding failure; the literal/length code is decoded
   against the RFC table, not through a `Code` built from `fixed_lengths()`.
   The block loops call `NextSym`/`Bits`, wrappers of `DecodeLit`/`GetBits`
   without the bit-level postconditions: with `MsbR`/`LsbR` in the context Z3
   returned UNKNOWN instead of the counterexample for `inflate_bad.obn`.
5. **Huffman.** Step 3, Kraft and "a code fits in its length" (used ≤ 2^15,
   `examples/lean/code_fits.obn`, lemmas on Lean 4) are proved (TASK.md 10.4).
6. **Automation limits.**
   * Quantified obligations that mention recursive helpers cannot go to the
     proof pipeline (`FOL bridge rejected ... h_*_loop`).

## Where we are stronger or different

1. **Signed 32-bit overflow is a real constraint here.** Rattle's
   `next_code` runs in 64-bit `usize`, where overflow is impossible.
   * Here `next_code(b) ≤ 640·(2^b − 1)` had to be proved, so that every
     intermediate fits.
   * For Adler-32 the deferred-modulo block size had to be derived again:
     b ≤ (M−1) + Block·(M−1+255·Block) < 2^31 gives Block = 2048. The broken
     twin fails with a counterexample at Rattle's 4096; with 64-bit `LONGINT`
     sums (Component Pascal, `examples/formal/Adler32Long.cp`) 4096 is proved,
     for 16-bit BlackBox characters as well.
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
