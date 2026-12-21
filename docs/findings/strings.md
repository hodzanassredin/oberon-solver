# Safety findings: two Oberon-07 `Strings` modules

Checked with `python3 -m oberon_verifier --safety` (no annotations, all
parameters unconstrained). Every failure comes with a concrete input. That
input was replayed by a generated OBNC driver (built with `-ftrapv`, so that
signed overflow traps) to get a classification.

* **OBNC `Strings.obn`**: the library module shipped with OBNC.
* **oberonc `src/Strings.Mod`**: from the oberonc compiler, renamed to `.obn`.
  `Match` was removed because it uses a nested procedure, which the verifier
  does not support.

The third-party sources were copied into a scratch directory and analysed
there. Only the single module was compiled; no build script was run. The
sources are not committed. The excerpts below are short quotations.

## How to read the results

* **FAIL / CONFIRMED**: Z3 found an exact counterexample, and the OBNC driver
  trapped at the predicted line.
* **UNKNOWN / candidate**: the counterexample needs a loop abstraction (loops
  are unrolled 3 times by default). The driver is still run. A candidate counts
  as CONFIRMED only when OBNC traps at the same source line.
* Checks inside a called procedure (for example `Length` called from
  `Extract`) are reported at the call site, as `... in Length (line 17)`.
* Two runs per module:
  * *raw*: strings may lack `0X`.
  * `--assume-terminated-strings`: every `ARRAY OF CHAR` parameter contains a
    `0X` somewhere.

| Module | Mode | Checks | Proved | Failed | Unknown |
|---|---|---|---|---|---|
| OBNC | raw | 123 | 78 | 26 | 19 |
| OBNC | terminated | 99* | 70 | 15 | 14 |
| oberonc | raw | 114* | 57 | 12 | 45 |
| oberonc | terminated | 114* | 57 | 9 | 48 |

\* These counts come from the run before callee checks were reported at call
sites. Those runs count each callee check once, in the callee only.

Judgement legend:

* **bug**: wrong behaviour within the documented or obviously intended
  contract.
* **precondition**: the input breaks an unstated assumption. The usual one is
  that the string is `0X`-terminated within its array.
* **intended**: the module's own `ASSERT` rejects the input as designed.

## OBNC `Strings.obn`

| # | Where | Input (abridged) | Classification | Judgement |
|---|---|---|---|---|
| 1 | `Extract` 120:7 `dest[n1] := 0X` | source = "xy"+0X, pos = 0, **n = -1**, dest: ARRAY 2 | CONFIRMED E2 index trap (line 120) | **bug**: negative `n` is not rejected. `n1 = Min(n, …) = -1` and `dest[-1]` traps. The doc comment does not forbid `n < 0`, and unlike `pos`, `n` has no `ASSERT`. |
| 2 | `Extract` 117:20 `n1 - 1` | n = MIN(INTEGER) | CONFIRMED (-ftrapv abort) | **bug** (same root cause as #1). Without `-ftrapv` it wraps, and line 120 then traps. |
| 3 | `Pos` 135:33 `s[is + ip]` | terminated run: pattern = "J"+0X, s = ARRAY 8 with 0X at index 4 and s[7] = "J", **pos = 7** | CONFIRMED E2 (line 135) | **bug**: the precondition `ASSERT(pos < LEN(s))` is weaker than needed. With `Length(s) < pos < LEN(s)` the scan starts past the terminator and runs off the array. It should be `pos <= Length(s)`. |
| 4 | `Pos` 146:3 final `ASSERT` | pattern = "J"+0X, s as in #3, pos = 7 | CONFIRMED E8 (line 146) | **bug**: the same cause makes the procedure's own postcondition `ASSERT` fail. |
| 5 | `Length` 17:10 `s[i]` | s = ARRAY 1 OF CHAR {1X} (no 0X) | CONFIRMED E2 | **precondition**: an unterminated string. It is reported at every call site (Insert 35/39, Append 61/62, Delete 75, Replace 91/95, Extract 112). |
| 6 | `Pos` 135:18, `Cap` 156:10 | unterminated pattern/s | CONFIRMED E2 | **precondition** (unterminated). The terminated run shows no failure here. |
| 7 | `Insert` 36/37, `Delete` 76–78, `Replace` 92/93, `Extract` 113/114, `Pos` 128/129 | pos < 0, pos > Length, n < 0 (Delete) | CONFIRMED E8 | **intended**: these are the documented preconditions, enforced by `ASSERT`. |
| 8 | `Insert` 40:31, `Append` 62:31 `destLength + sourceLength` | candidate only; needs two strings of ~2^30 chars | UNKNOWN, NOT REPRODUCED | Theoretical overflow, not reachable in practice. |

Requested specifically:

* **Extract with negative `n`**: a real bug (#1, #2).
* **`Delete` reading `s[i + n1]` past the end**: no bug.
  * `n1 = Min(n, length - pos)` with `ASSERT(n >= 0)` keeps
    `i + n1 <= length`.
  * All Delete bounds checks (82:5, 82:13) are **proved** for all inputs.
  * If `s` has no `0X`, `Length(s)` traps first (line 17, finding #5), so the
    unterminated case never reaches line 82.
* **`Insert` and `Replace`**: every index and overflow check inside them is
  **proved**. The only failures are the intended `ASSERT`s and an
  unterminated `source`/`dest` caught in `Length`.

## oberonc `src/Strings.Mod`

| # | Where | Input (abridged) | Classification | Judgement |
|---|---|---|---|---|
| 1 | `Extract` 228:11 `dest[i] := 0X` | source = "J"+8FX+0X, pos = -1, n = 2, **dest: ARRAY 2** | CONFIRMED E2 (line 228) | **bug**: the loop guards the copy with `IF i < destLen` but keeps incrementing `i`. When the result does not fit, the terminator is written past the end of `dest`. Truncation is clearly intended, but it is not implemented. |
| 2 | `Extract` 224:47 `source[pos + i]` | source = ARRAY 1 {1X} (no 0X), n = 1 | CONFIRMED E2 (line 224) | **bug** (off-by-one) on a **precondition** input. The guard `pos + i <= LEN(source)` exists to protect unterminated sources, but should be `<`. Harmless for terminated strings. |
| 3 | `Delete` 198:37/198:47 `s[i - n] := s[i]` | s = "FJ" (ARRAY 2), pos = 1, **n = -1** | CONFIRMED E2 (line 198) | **bug** / unspecified: negative `n` is accepted and the shift writes `s[i + 1]`. There is no `ASSERT`, and the 0X-terminated variant (pos = -1, n = -1, s = 0X) also traps. |
| 4 | `Delete` 197:12 `pos + n` | pos = 1, n = MAX(INTEGER) | CONFIRMED (-ftrapv abort) | **bug** (edge case). Without `-ftrapv` the sum wraps negative, the shift loop runs, and line 198 traps (checked with a plain OBNC build). |
| 5 | `Pos` 244:11 `s[i]` | **pos = -1**, s terminated | CONFIRMED E2 (line 244) | **bug** / unspecified: `pos` is not clamped. In the same module, `Extract` and `Delete` clamp it with `IF pos < 0 THEN pos := 0`. |
| 6 | `WriteChar` 103:21 `at + 1` | at = MAX(INTEGER) | CONFIRMED (-ftrapv abort) | **bug** (edge case): the guard `at + 1 < LEN(dest)` overflows. A plain OBNC build wraps and traps at line 104. |
| 7 | `WriteInt` 125:19, 130:15, 130:19, 131:31 | n = MIN (`DEC(n)`), at near MAX (`at + i + neg`) | CONFIRMED (-ftrapv abort) | **edge-case bug**: the range guards are computed with overflowing arithmetic. Not observable in OBNC without `-ftrapv` unless the wrapped value lets a write through. |
| 8 | `Cap` 260:12 `s[i]` | s = "a" (ARRAY 1, no 0X) | CONFIRMED E2 | **precondition** (unterminated). It disappears under `--assume-terminated-strings`. |
| 9 | `Length`, `Write`, `Append`, `Copy`, `Insert`, remaining `Delete`/`Extract`/`Pos` checks | loop-abstraction candidates | UNKNOWN, NOT REPRODUCED (some "trapped elsewhere") | No verdict: these loops are bounded by `LEN`, which the 3- and 6-fold unrolling cannot prove. |

## Limits of this analysis

* Overflow is undefined behaviour in OBNC's C output. It only traps in drivers
  built with `-ftrapv`. Plain builds were checked by hand for the cases quoted
  above.
* OBNC does not range-check `CHR`, so `CHR` findings come out as NOT
  REPRODUCED by design.
* Loops are unrolled K times and then abstracted. An abstracted
  counterexample is reported only as UNKNOWN.
* Termination is UNKNOWN unless a `(*@ decreases: … *)` hint is given. These
  modules have no hints.
* Not supported, so excluded: nested procedures (oberonc `Match`), `SET`, and
  string comparisons (`s1 = s2`).
