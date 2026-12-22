# Port plan: oberon_verifier (Python) -> BlackBox / Component Pascal

Status: M0 and M1 done on BB64 (ADR `docs/adr/0001-runtime.md`): `scripts/bb_setup.sh`,
`bin/obv`, `bb/Obv` (ObvLibc, ObvBuf, ObvMap, ObvProc, ObvJsonIo, ObvRun), tests in
`bb/Obv_dev`, golden harness `scripts/golden.py` -> `tests/golden/`. ObvBigInt deferred.
M2 done (ADR `docs/adr/0002-frontend.md`): ObvStr, ObvErrors, ObvAst, ObvO7Scan, ObvRoles
(tags only), ObvO7Parse, ObvPrinter, `ObvCli.Print` / `bin/obv print FILE`; printer goldens
`scripts/golden.py --print` -> `tests/golden/print/` (83/83 byte-identical incl. 42 parse errors).
M3 done (ADR `docs/adr/0003-semantics.md`): ObvTypes, ObvScopes, ObvSemCore, ObvStubs,
ObvHelpers, ObvRoles (full), ObvSema, ObvPure, ObvSemDump, `ObvCli.Check` /
`bin/obv check FILE [--stubs DIR] [--annotations PATH] [--pure]`; semantic dump goldens
`scripts/golden.py --semantics` (Python twin `oberon_verifier/semdump.py`) ->
`tests/golden/semantics/` (153/153 byte-identical incl. 62 semantic errors).
M4 core subset done (ADR `docs/adr/0004-vc-and-goldens.md`): ObvSmt, ObvVc, `ObvCli.Verify` /
`bin/obv verify FILE [--check-overflow] [--smt]`; SMT-LIB query goldens `scripts/golden.py --smt`
-> `tests/golden/smt/` (15/41 examples byte-identical queries and identical verdicts; heap,
helpers, SYSTEM, record arrays, `--pure` remain for M5-M6). Verdict goldens tolerate
timeout-sensitive cells marked `unknown-or-failed` (never `proved`).
M5 stage 1 done (ADR `docs/adr/0005-m5-record-arrays.md`): arrays of records (column-wise
`ArrVal.cols`), record `IS`/type guards; 16/41 examples byte-identical. Helpers, heap,
procedure variables, Reach, object invariants, SYSTEM, stubs, `--pure` and the multi-stage
solver sequence remain in M5.
M5 stages 0 and 2 done (ADR `docs/adr/0006-m5-helpers.md`): record fields walked in
declaration order; helpers and spec functions (`define-fun-rec`, `helper_equivalence`,
helper-dependency downgrade, unfold-once retry in `Solver.Check`); 24/41 examples
byte-identical. Heap, SYSTEM, stubs and `--pure` remain.
M5 stages 3 and 4 done (ADR `docs/adr/0007-m5-heap.md`): heap model (`NEW`, pointer fields,
tags, pointer `IS`/guards), procedure values and refinement, indirect calls, `Reach`/`ListLen`
with `REACH_PREAMBLE`, object invariants and ghost ownership, `SYSTEM`; 30/41 examples
byte-identical queries and identical verdicts. `--pure` (M6), the object-invariant and
bounded-Reach solver stages, and the proof engine remain.
M5 done (ADR `docs/adr/0008-m5-pure-stages-lang.md`): `verify --pure` (z3-driven choice of
`decreases` candidates, `loop termination` UNKNOWN, snapshot `old`), the full
`SolverBackend.check` sequence (object-invariant stages, bounded-Reach counterexamples),
SET/REAL/strings/CHAR in the VC with abstraction selectors, `SYSTEM.VAL` with REAL/SET,
`verify --stubs` (imported calls and variables); 41/41 examples byte-identical queries and
identical verdicts; `tests/bb_cases` compared live with Python (`scripts/golden.py` `BB_CASES`).
Remaining: `--safety`/instrumentation/OBNC confirmation (M6), proof engine and caches (M7).
M6 done (ADR `docs/adr/0009-m6-safety-instrument.md`): `verify --safety` (`ObvVc.VerifySafety`,
`ObvSafety`: inlining, unrolling, Houdini, path joins, findings report, concrete inputs,
OBNC confirmation drivers), `verify --annotations`, `ObvInstrument` + `bin/obv instrument`;
safety goldens `tests/golden/safety` (4/4 cases, verdicts and confirmation classes equal),
instrument goldens 56/56 byte-identical. Remaining: corpus census in CP (OJB/Texts), proof
engine and caches (M7).
M7 done (ADR `docs/adr/0010-m7-proof-stack.md`): proof stack in CP (ObvJson, ObvSha256, ObvFol,
ObvProof, ObvKernel = "CP kernel" in TCB.md, ObvProofJson, ObvOracle, ObvPacket, ObvAgent,
ObvEngine, ObvSmtFol, ObvSpecFol, ObvProveCli, ObvCertify), `bin/obv prove`, engine routing in
`verify`, `verify --bitvec[=W]`, `--certify`, `--reasons`, `--agent-cmd`; lemma caches
byte-identical to Python; goldens `tests/golden/{proof,bitvec,certify}`, tests
`tests/test_bb_proof.py` (since M9: frozen `tests/golden/prove` in `scripts/gate.sh`).
M8 done (ADR `docs/adr/0011-m8-m9-cp-dialect-retire-python.md`): `ObvRolesCP` (trap codes ->
roles, position checks) on top of the `--pure` pipeline, `--dialect cp` / `.cp` extension,
`ASSERT(c, n)` and CP parameter modes `IN`/`OUT` in `ObvO7Parse`; full CP syntax (DevCP*
front end, `ObvCPFront`) deferred. Examples `examples/cp/` with broken twins, goldens
`tests/golden/cp/`; real module `tests/cp_real/CasChunk.cp` (active_bb `Cas/Mod/Chunk.cp`)
checked - findings in the ADR (early `RETURN`, record helpers, `SET`/`SYSTEM.ROT` in the VC).
M9 done (same ADR): every golden frozen (`tests/golden/manifest.tsv`, `bb_cases/`, `prove/`,
`scripts/freeze_goldens.py`), CP comparator `Obv_devGolden`, Python-free gate
`scripts/gate.sh` (green with no `python3` on PATH), Python kept in place as the legacy
reference, cache key `z3_python` kept. **The port is complete; `bin/obv` is the main CLI.**
Marks: **[run]** = executed on this machine on 2026-12-22; **[local]** = read in
a local source tree, not run; **[unverified]** = assumption to check.

Local resources this plan is built on:

- `BB64` = `~/.var/app/org.telegram.desktop/data/TelegramDesktop/tdata/temp_data/BB64LIN261221`:
  a binary 64-bit Linux BlackBox build dated 2026-12-21 (`blackbox` GUI,
  `blackboxInt` console interpreter; subsystems Comm Cons Dev Docu Fig Form Lin
  Obx Paket Sql Std System Text Xhtml; sources as `.odc`, code `.ocf`). It has
  the AMD64 compiler (`DevCPCamd64`, `DevCPLamd64`, `DevLnkWriteElf64`). No
  Json, Unit or Tasks subsystems. Files arrive without the exec bit: copy the
  tree and `chmod +x blackbox blackboxInt`.
- `active_bb` = `~/sources/active_bb`: the user's fork of BlackBox 2.0
  (bbcb/bbcp `blackbox20` branch, ADR 0002) with `.cp` UTF-8 sources, the
  32-bit bootstrap `dev0Linux`, scripts in `tools/`, tests on `Unit`, ADRs in
  `docs/adr/`, plus `Tasks`, `Async`, `Actor`, `Cas`, `Kv`, `Raft`, `Json`,
  `Crypto`, `Web`.

## 1. Runtime choice

**Decision (proposed): native Linux x64, console interpreter, no Wine, no GUI.**

Two equivalent ways to get that runtime:

| Option | How | Pros | Cons |
|---|---|---|---|
| A. `BB64` as is | copy, `chmod +x`, run `blackboxInt` | works today, zero build **[run]** | binary drop, no git history; sources `.odc`; no `Unit`/`Json` |
| B. `active_bb` world | `tools/build64.sh --console-only` -> `.work/BB64LIN/blackbox-console`, run via `tools/run64.sh` | same conventions as the user's other work; `Unit`, `Json`, `LinOs` available; reproducible | builds from `dev0Linux` (32-bit ELF, needs i386 libc); `.work/BB64LIN` is not built at the moment |

Recommendation: develop and CI on **B** (the user's toolchain, `.cp` sources in
git, `Unit` tests); use **A** as the "plain upstream" smoke target, to make sure
the verifier modules do not depend on fork-only modules (`Tasks`, `Async`).
The verifier is single-threaded and needs neither.

Wine/`bbscript.exe`, bbcb2 i386 `.deb` and the older `~/sources/bbcp` fork are
dropped from the plan.

## 2. Headless commands

Both interpreters read commands from stdin, one per line; text after a command
is in `DevCommanders.par`; `--NAME=value` options are read with
`Dialog.GetPar("NAME", val, res)` (AGENTS.md of active_bb).

### 2a. BB64 (verified **[run]**)

```sh
cp -r "$BB64" bb && chmod +x bb/blackbox bb/blackboxInt
cd bb   # sources: <Sub>/Mod/<Name>.cp is accepted next to .odc
printf 'DevCompiler.CompileThis PocLibc PocZ3\nPocZ3.Run\n' \
  | ./blackboxInt --Z3=/path/to/z3
# compiling "PocLibc" ... compiling "PocZ3"  new symbol file   1172   0
# pid= 3772330 z3 says: sat
```

- Exit code: `Kernel.Quit(n)` gives process status `n` **[run]**. An unknown
  command or a trap still exits 0 **[run]**, so `ObvCli` must end every run
  with an explicit `Kernel.Quit(status)`.
- Spike sources: `/tmp/claude-1000/-home-hodza-sources-oberon-solver/bc98c600-c233-424f-b5d3-fc147d08762e/scratchpad/bbpoc/bb/Poc/Mod/{Libc,Z3}.cp`,
  runner `.../bbpoc/run.sh /path/to/z3` (scratch, will vanish).
- Spike design: own `[ccall]` interface module to `libc.so.6` (`pipe`, `fork`,
  `dup2`, `close`, `execvp`, `read`, `write`, `waitpid`, `_exit`); child
  `dup2`s the pipes to 0/1 and `execvp("z3", ["z3","-in"])`; parent writes
  `(check-sat)\n(exit)\n`, reads, `waitpid`. `fork` from the BlackBox process
  worked without GC trouble.
- z3: not on PATH on this machine and no `z3-root/` in the repo; the spike used
  an existing venv binary (`~/sources/agent_1c-repo-scan-timeout/.venv/bin/z3`,
  Z3 5.3.2). `scripts/fetch_z3.sh` remains the way to get a pinned one.

### 2b. active_bb (the user's method **[local]**, not run for this plan)

```sh
cd ~/sources/active_bb
tools/build64.sh --console-only            # world in .work/BB64LIN (BB64INSTALL overrides)
echo 'DevLibrarian.EnableDevLib(...); DevCompiler64.CompileThis ObvCli' | tools/run64.sh
echo 'ObvCli.Run examples/foo.obn' | tools/run64.sh
tools/test.sh Obv_devMain                  # Unit tests from tools/tests.txt
```

For the verifier, the subsystem would live in this repo (`Obv/Mod/*.cp`,
`Obv_dev/Mod/*.cp`) and be copied or linked into the world directory before
compiling; the `<Sub>/Mod/<Name>.cp` -> module `<Sub><Name>` naming rule applies.

### 2c. Wrapper

`bin/obv` (shell): `printf 'ObvCli.Run %s\n' "$*" | blackbox-console --OBV_Z3="${Z3:-z3}"`.
Arguments go through `DevCommanders.par`; paths with spaces need quoting
rules in `ObvCli` **[unverified]**.

## 3. Libraries reused from active_bb

| Need | Reuse | Notes |
|---|---|---|
| Spawn z3 / cvc5 / OBNC / proof agent | `LinLibc` (`Lin/Mod64/Libc.cp`: `fork`, `execv(p)`, `waitpid`, `read`, `write`, `close`, `pipe`) and the pattern of `LinOs.ProcLaunch` (`Lin/Mod64Active/Os.cp`) | `LinOs` belongs to the `active` kernel; for upstream compatibility write a small `ObvProc` on `LinLibc` (or own `[ccall]` module as in the spike): Start, Send, ReadLine, Stop, timeout via `poll`/`kill`. |
| JSON (lemma cache, proof JSON, handoff packets) | `Json` subsystem: `JsonDom` (Parse, Lookup, GetString/Int/Real/Bool, DecodeString), `JsonWrite`, `JsonApi` (optional native `libjson_fast.so`, pure-CP `JsonNative` by default) | BSD-2, BlackBox 2.0 module; imports only `SYSTEM`, `Strings`, `Files`. Not built by `build64.sh` - compile it explicitly. Writer key order must match Python for byte-identical caches. |
| Tests | `Unit` (`UnitAssert`, `UnitRunner`), `tools/test.sh`, `tools/tests.txt` | Tests in `Obv_dev`, entry `Obv_devMain` (ADR 0010). |
| File I/O | `Files`, `Files64` (std), `LinFiles` | absolute Linux paths work on the console world **[unverified]**. |
| Strings / buffers | `Strings`, `Utf` (UTF-8 <-> CHAR, used by `LinOs`) | dicts, string builders and big integers are still own code: `ObvMap`, `ObvBuf`, `ObvBigInt`. |
| Async | `Async`, `Tasks` | not needed; parallel z3 queries later could use processes (`ObvProc` many children) without the fork's kernel. |
| CP front end (M8) | `DevCPS/DevCPP/DevCPT/DevCPB` | same caveats as before: comments dropped, not reentrant. |

## 4. Conventions to follow (from active_bb)

- Sources `.cp` UTF-8, tabs, empty line before `IMPORT`/`CONST`/`TYPE`/`PROCEDURE`.
- Module naming by subsystem: `Obv/Mod/Vc.cp` = `ObvVc`; tests `Obv_dev/Mod/<Theme>.cp`.
- Pre/postconditions as `ASSERT(c, 20..59)` / `ASSERT(c, 60..99)`, invariants
  100..120 (also the role source for M8, section 7).
- Decisions as ADRs (`docs/adr/NNNN-name.md`: task, decision, options,
  consequences, not established, sources; accepted records are not rewritten).
- No sudo, no `apt install`, no GUI tests on the user's display.

## 5. Module mapping (LOC from `wc -l`, total 20 777)

| Python | LOC | CP module(s) |
|---|---|---|
| verifier.py | 6528 | ObvVc, ObvVcStmt, ObvVcExpr, ObvVcProc, ObvVcHeap |
| semantics.py | 2623 | ObvSema, ObvSemaTypes |
| parser.py | 1087 | ObvO7Parse |
| instrument.py | 1032 | ObvInstrument |
| safety.py | 960 | ObvSafety |
| smt.py | 927 | ObvSmt (printer, persistent session on ObvProc) |
| proof_engine.py | 777 | ObvProofEngine |
| fol.py | 776 | ObvFol |
| pure.py | 662 | ObvPure |
| proof_kernel.py | 488 | ObvKernel (TCB) |
| oberon_ast.py | 460 | ObvAst |
| proof_oracle.py | 438 | ObvOracle |
| cli.py | 434 | ObvCli (`Kernel.Quit(status)`) |
| proof_agent.py | 393 | ObvAgent (on ObvProc) |
| helpers.py | 389 | ObvHelpers |
| typesys.py | 340 | ObvTypes |
| printer.py | 321 | ObvPrinter |
| scopes.py | 288 | ObvScopes |
| roles.py | 270 | ObvRoles (+ ObvRolesCP) |
| smt_fol.py | 261 | ObvSmtFol |
| lexer.py | 243 | ObvO7Scan |
| stubs.py | 240 | ObvStubs |
| certify.py | 227 | ObvCertify |
| spec_fol.py | 208 | ObvSpecFol |
| proof_json.py | 150 | ObvProofJson (on JsonDom/JsonWrite) |
| proof_cli.py | 116 | ObvProofCli |
| instrument_cli.py | 49 | ObvInstrumentCli |
| errors.py | 49 | ObvErrors |
| `__init__`, `__main__`, version | 41 | ObvVersion |
| (new) | - | ObvProc, ObvMap, ObvBuf, ObvBigInt, ObvCPFront; **ObvJson dropped** (reuse Json) |

Expect ~1.5-2x Python LOC in CP: ~30-40k LOC.

## 6. Milestones

Golden harness first (Python until M9; since M9 the goldens are frozen files and the gate is `scripts/gate.sh`): per file, per goal verdict +
line + SMT query hash; the CP run is diffed against it.

| M | Content | Acceptance |
|---|---|---|
| M0 | **Done on BB64:** compile + run headless, z3 `(check-sat)` round-trip, exit code via `Kernel.Quit`. Remaining: same on active_bb world (`build64.sh --console-only`), `bin/obv` wrapper, ADR "runtime" | spike prints `sat` on both worlds; CI script exits non-zero on failure |
| M1 | ObvProc (persistent session, timeout, kill), ObvBuf, ObvMap, ObvBigInt; Json subsystem compiled in; `Obv_dev` tests on Unit | JSON round-trips the lemma cache byte-identically |
| M2 | ObvO7Scan, ObvO7Parse, ObvAst, ObvPrinter | printer output equals Python on all examples |
| M3 | ObvTypes, ObvScopes, ObvSema, ObvRoles | same diagnostics on all examples incl. bad_*.obn |
| M4 | ObvSmt + ObvVc (no heap/SYSTEM), ObvCli | Phase 0-1 examples: identical verdicts and counterexample lines |
| M5 | rest of verifier, ObvStubs, ObvHelpers | all examples identical verdicts |
| M6 | ObvSafety, ObvPure, ObvInstrument(+Cli), OBNC confirmation | corpus census identical (82.1%) |
| M7 | Fol, SmtFol, SpecFol, Kernel, Oracle, Engine, Agent, ProofJson, ProofCli, Certify | goal 114 proven by kernel; caches interchangeable; `--certify` identical |
| M8 | **Done:** ObvRolesCP; CP input = O7-compatible CP style (`ObvCPFront` deferred) | CP examples with trap-code roles verify |
| M9 | **Done:** frozen goldens, `scripts/gate.sh`, Python legacy | full suite green in CP only, 2 consecutive runs |

Effort unchanged except M0 (spike done: ~0.5 wk left) and M1 (no own JSON:
~1 wk): **~18-24 weeks**.

## 7. CP role source (trap codes)

Implemented (M8): `ObvRolesCP` maps 20-59 -> PRECONDITION, 60-99 -> POSTCONDITION,
100-120 -> invariant (type/loop by position), others -> CHECK; preconditions only
in the leading block, postconditions only in the trailing block, codes out of
position are errors; `HALT(n)` is not a role. As built it is a pre-pass that moves
the code to `Assert.code` and drives `ObvPure` (no `(*@ *)` in CP mode, so no tag
override); `ObvVc` does not test codes. See ADR 0011.

## 8. Risks

| # | Risk | Status / mitigation |
|---|---|---|
| R1 | process I/O from CP | **closed for the basic case** (fork+pipe+execvp works). Open: non-blocking read with timeout (`poll`), killing hung z3, SIGCHLD/zombies |
| R2 | two worlds diverge (BB64 vs active_bb) | build on active_bb, smoke on BB64; import no fork-only modules |
| R3 | traps and unknown commands exit 0 | `ObvCli` catches and always calls `Kernel.Quit`; CI also greps the log |
| R4 | unbounded ints, dicts, deep recursion | ObvBigInt, ObvMap, stack size |
| R5 | output drift breaks "identical" | deterministic order in Python first; compare verdicts |
| R6 | DevCP* front end loses comments | side scan, M8 only |
| R7 | proof kernel is TCB | verbatim port, cross-check on cached proofs |
| R8 | `dev0Linux` is 32-bit: needs i386 libc for option B | check `tools/build64.sh` on this machine before M1; if missing, BB64 alone is enough for M1-M4 |

## 9. Decisions left to the user

1. Runtime: build on the active_bb world (recommended) or only on BB64?
   Where does the `Obv` subsystem live: this repo (copied/linked into the
   world) or a subsystem inside active_bb?
2. Which z3: pin via `scripts/fetch_z3.sh` into `z3-root/`, or a system z3?
   (None is on PATH now.)
3. JSON: reuse `Json` from active_bb by copy (vendored, BSD-2) or by path?
4. ADRs for the port: in this repo in active_bb's format (Russian, `docs/adr/`)?
5. Windows support needed (WinApi branch of ObvProc), or Linux only?
6. "Identical": verdicts+lines only, or SMT text too?
7. Is CP input (M8) in scope before retiring Python?
