# TLA+ model of the active_bb Raft implementation (TASK.md item 18)

This is a model of the Raft core in active_bb (`Raft/ModActive/Core.cp`, module `RaftCore`, branch
`main-obx`), the driver loop of `RaftVNode.Pump` (`Raft/ModActive/VNode.cp`), and persistence in
`RaftKvStorage`. It follows the code, not the paper. The model was written from scratch; its shape
(variables per server, a message set, ghost history) follows Ongaro's `raft.tla`, but no text was copied.

Files:

- `Raft.tla` is the specification: actions, invariants and action properties. The constant
  `OldCommitRule` switches `HandleAppend` back to the rule before active_bb `19f79a4a` (see
  "Fixed defect" below); every configuration except `MCG_OldCommit` sets it to `FALSE`.
- `MC.tla`/`MC.cfg` is the base model: 3 voters, PreVote, CheckQuorum, the vote lease and restarts.
  Uses symmetry.
- `MCMembers.tla`/`.cfg` checks membership: s1 and s2 are voters, s3 joins as a learner and is then
  promoted. Servers can also be removed.
- `MCSnap.tla`/`.cfg` checks snapshots: Compact and InstallSnapshot.
- `MCGuided.tla` with the `MCG_*.cfg` configurations: guided models (see "Guided models" below).
- `RaftTrace.tla`: trace validation of `Raft_devSim` runs (see "Trace validation" below);
  `traces/*.log` are three logged runs kept as fixtures.

Running it:

```sh
scripts/fetch_tla.sh             # tla2tools.jar and, if needed, a portable JDK 17 -> vendor/tla
scripts/raft_tlc.sh MC           # or MCMembers, MCSnap, MCG_<name>; logs in .work/tlc/<model>/tlc.log
scripts/raft_tlc.sh guided       # all MCG_* configurations, each checked against its expected result
scripts/raft_trace_check.sh models/raft/traces/s1.log   # one trace against the model
```

TLC is an external tool (Java). It belongs to the trusted base of the model's results.

## Abstractions

Each abstraction makes the model allow at least everything the code allows, so a safety result for
the model also holds for the code within the bounds.

| Code | Model |
|---|---|
| Ticks, `elapsed >= timeout`, `leaderElapsed`, CheckQuorum on a timer | Timeout, StepDown and Expire can happen at any moment. `heard` = "leaderElapsed < timeout". |
| Wire: messages can be lost, duplicated or reordered | `net` is a set. A message can be received any number of times. `Drop` removes it. |
| One input followed by the `Pump` loop (Save → Send → Apply → Advance). With `syncFirst`, a crash before Save loses the replies too. | One atomic step. Persistent state = current state, and `Restart` only throws away volatile state. |
| BecomeLeader on the last vote, Campaign on the last pre-vote, MaybeCommit, MaybePromote, SendAppend after a reply | Separate actions that may be delayed. |
| A snapshot is the bytes of the state machine at index k | The snapshot is the log prefix 1..k. Logs keep that prefix, but the actions never read below `snapIdx`. |
| Commands, the bytes of an entry | An entry is `[term, kind, node]`. |

## Model action ↔ code

| Model action | Procedure (Raft/ModActive/Core.cp unless noted) |
|---|---|
| `Timeout(i)` | `Tick` → `StartPreVote` (475, 436) |
| `RecvPreVoteReq` | `Step` → `HandlePreVote` (684, 503) |
| `RecvPreVoteResp` | `HandlePreVoteResp` (524) |
| `Campaign(i)` | `Campaign` (417), called from `HandlePreVoteResp` |
| `RecvOther` VoteReq | lease drop in `Step` (688), term adoption via `BecomeFollower` (689, 322), `HandleVote` (532) |
| `RecvOther` VoteResp | `Step` voteResp branch (696) |
| `BecomeLeader(i)` | `BecomeLeader` (404) |
| `Propose(i)` | `Propose` (491) |
| `LeaderSend(i,p)` | `SendAppend` (328), called from `Broadcast` (356) and `HandleAppendResp` (660, 666) |
| `RecvOther` AppReq | `HandleAppend` (561), `StoreEntry` (549), `Truncate` (292), `AfterCommit` (363) |
| `RecvOther` SnapReq | `HandleSnapshot` (606), `Rebuild` (252) |
| `RecvOther` AppResp | `HandleAppendResp` (650) |
| `LeaderCommit(i)` | `MaybeCommit` (381) + `AfterCommit` (363), including the step-down of a removed leader |
| `StepDown(i)` | `CheckQuorum` (454) |
| `Expire(i)` | `leaderElapsed` reaching `timeout` in `Tick` (478) |
| `AddServer` / `RemoveServer` / `Promote` | `AddServer` (762), `RemoveServer` (776), `MaybePromote` (788), `CanChange` (739), `AppendConf` (751) |
| `Compact(i)` | `RaftVNode.Pump` (VNode.cp 344: only at applied = commit) → `Compact` (633) |
| `Restart(i)` | `RaftVNode.Start` (VNode.cp 362): `RaftKvStorage.Load`, `New` (861), `SetConfig` (269), `SetCommit` (277) |
| `Drop` | the wire loses a frame (RaftVNodeTcp, Raft_devSim pool) |

## Properties

`ElectionSafety`, `LogMatching`, `LeaderCompleteness` (against the ghost `committedG`),
`StateMachineSafety`, `AppliedSafety` (whatever was applied is committed), `CommitBounds`
(`snapIdx <= commit <= last`, which the code needs for the `TermAt` ASSERTs), `ConfIndexOK`
(`confIndex` = the last configuration entry) and `ConfigConsistent` (the effective configuration is
the one that the snapshot, the log and the commit index define). The action properties are
`LeaderAppendOnly` and `CommitMonotone` (the commit index of a node never decreases, restarts
included). All configurations check all of them. Liveness is not modelled.

## Deviations of the implementation from Ongaro's Raft (all are in the model)

1. **PreVote** (§9.6 of the dissertation). A pre-candidate asks with term+1 but does not adopt it.
   A node grants only if the candidate's log is up to date, it is not the leader, and it has not
   heard from a leader within its timeout.
2. **CheckQuorum.** A leader that has no recent answers from a majority steps down in the same term.
3. **Vote lease** (§4.2.3). A node that is in the lease (it is the leader, or it heard from a leader
   recently) drops a higher-term `RequestVote` without replying and without adopting the term.
4. **Configuration takes effect on commit**, not on append (the etcd variant). It changes one server
   at a time, and the leader must first commit an entry of its own term (the 2015 fix). A new server
   enters as a learner and is promoted after catching up to `commit`. A removed leader steps down
   when its removal commits. A node votes whatever its own configuration says; the candidate counts
   only the voters in its own effective configuration.
5. **The commit index is persisted** together with term and vote (`RaftKvStorage` key "h"). On
   restart the effective configuration is rebuilt from the snapshot, the log and that commit.
6. **The leader counts itself** in MaybeCommit only for entries it has already saved (`stable`). In
   the model this is automatic, because each step is atomic.
7. **Fast backoff.** A reject carries a hint (the follower's last index, or the start of the
   conflicting term, but not below `commit`). The leader moves `next` back no further than
   `match+1`. `next` is advanced optimistically when a message is sent.
8. **AppendEntries carries at most `batch` entries** (`SetBatch`). Followers accept a batch that
   starts inside their snapshot (skip).
9. **InstallSnapshot** includes the configuration at the snapshot point. A follower keeps the
   suffix of its log after the snapshot if the terms agree.
10. Not modelled: ReadIndex (reads do not change log, term or vote), the `RaftSm.Sessions` sessions
    (deduplication and expiry happen above the log and do not affect Raft safety), `mut*` mutations,
    and RequestVote from removed nodes that do not run PreVote (in the model every node runs it, as
    `RaftCore.New` sets).

## Fixed defect: a follower's commit index decreased

Before active_bb `19f79a4a` (`main-obx`, "RaftCore.HandleAppend: commit последователя не убывает"),
`HandleAppend` did this:

```
IF m.commit > nd.commit THEN nd.commit := MIN(m.commit, lastNew)
```

Here `lastNew = prev + cnt`. When the batch is limited, `lastNew` can be smaller than the current
`commit`. The leader sends such a batch when a delayed reject lowers `next[p]` to `match[p]+1` while
`match[p]` is stale (the follower's acks were lost). The paper has the same rule, and Ongaro's
`raft.tla` lets commit go down in the same way. But active_bb claims that commit only grows
(`Raft.md`, `Storage.cp`). `RaftKvStorage.Save` wrote the lower `nd.commit`, and after a restart
`SetCommit`/`Rebuild` fell back to an older configuration, which is the case that
`mutNoCommitRestore` guards against.

The defect was found by this model and confirmed in a scratch copy of BlackBox with the scenario
`Raft_devCommitDec` (kept as `repro/CommitDec.cp`; "B commit before 3, after 1" with 3 nodes and
batch 1). active_bb fixed it in `19f79a4a`: commit is raised only if `MIN(m.commit, lastNew) >
commit`, with the regression test `Raft_devCore.TestCommitNeverDecreases`. The model now follows the
fixed code; `OldCommitRule = TRUE` restores the old rule.

**The model finds it.** `MCG_OldCommit` (old rule) starts from the guided state `GInitCommit`
(s1 leads term 1; s3 has acked 3 entries; s2 has nothing) and reports `CommitMonotone` violated
in 4 s, with a 7-state trace: s1 sends s2 the batches `prev=0` and `prev=1`, s2 rejects the second
(hint 0), accepts both, gets commit 2, s1 commits 3, the stale reject sets `next[s2] = 1`, and the
resent first batch (commit 3, `lastNew = 1`) lowers s2's commit from 2 to 1. `MCG_FixedCommit` is the
same space with the fixed rule: all behaviours of up to 12 steps (2.2M states) satisfy
`CommitMonotone` and every invariant. Unguided search (below) did not reach the trace in 8 minutes.

## Guided models

Unguided BFS never got past depth 32, and random simulation did not reach a committed promotion of a
learner or a snapshot install followed by commits. The guided models in `MCGuided.tla` make these
paths reachable in seconds:

- they start from a reachable mid-run state (`GInitCommit`, `GInitMembers`, `GInitPromote`,
  `GInitSnap`: s1 has won term 1 and replicated a short log; the operator `GState` builds the whole
  state, ghost variables included, so that all invariants hold in it);
- `ACTION_CONSTRAINT OnlyS1Leads` keeps s2 and s3 followers, `MaxTerm = 1`, no restarts, `|net| <= 4`
  or 5, and in the snapshot model only s1 compacts (`Compactors = {s1}`), so a follower with
  `snapIdx > 0` got it from InstallSnapshot.

Each witness is a property stated negatively and listed as an invariant. TLC reports it violated
and prints a trace that reaches the path. All safety invariants and both action properties are
checked on every state of the same run, the trace included. The `MCG_Safe*` configurations then
check all behaviours up to a depth bound without a witness.

| Configuration | Path | Result (TLC, 8 workers) |
|---|---|---|
| `MCG_NoPromotionCommitted` | `GInitPromote`: MaybePromote appends `AddV s3`, it is committed, s3 is a voter at s1 | violated as expected, 7 states, 2 s |
| `MCG_NoCommitAfterPromotion` | ... then an entry after the promotion is committed by the new configuration and stored on s3 (batch 2) | violated as expected, 10 states, 27 s |
| `MCG_NoRemovalCommitted` | `GInitMembers`: RemoveServer, the removal is committed | violated as expected, 6 states, 4 s |
| `MCG_NoCommitAfterInstall` | `GInitSnap`: s1 compacts, sends InstallSnapshot to s3, s3 installs it, a new entry is committed and s3 learns it | violated as expected, 12 states, 22 s |
| `MCG_OldCommit` | old `HandleAppend` rule, see above | `CommitMonotone` violated as expected, 7 states, 4 s |
| `MCG_FixedCommit` | fixed rule, all behaviours of <= 12 steps from `GInitCommit` | no violation, 2.2M states, 47 s |
| `MCG_SafePromote` | all behaviours of <= 10 steps from `GInitPromote` (contains both promotion witnesses) | no violation, 6.7M states |
| `MCG_SafeSnap` | all behaviours of <= 12 steps from `GInitSnap` (contains the install witness) | no violation, 9.3M states, 66 s |

## Trace validation

`Raft_devSim.TraceRun` (active_bb `803a368e`, test infrastructure only; the Raft modules are not
changed) runs the usual random simulation (`RunCommon`: faults, then healing and the liveness phase)
and writes one event per input of a node to `Log` (lines `TR ...`):

- `B kind node arg`: a delivered message (`recv`, followed by `M` and the message), a tick, a client
  proposal or ReadIndex, `add`/`rem` (AddServer/RemoveServer), a crash, a restart;
- `S message` for every message the node posted while handling the input (the whole Ready loop of
  `Process`);
- `A state` afterwards (term, vote, role, commit, last, snapshot index, voters, learners and the
  entries after the snapshot), or `X` if the node crashed in the middle.

`scripts/raft_trace.py` turns the log into `TraceData.tla` (and a configuration);
`scripts/raft_trace_check.sh LOG` runs TLC on `RaftTrace.tla`. One event matches: at most one input
action (Receive of exactly the logged message, Timeout or StepDown for a tick, Propose, AddServer,
RemoveServer, Restart), any number of follow-up actions of that node (Campaign, BecomeLeader,
LeaderSend, LeaderCommit, Promote, Compact) and Expire of any node (the clock is abstract), then a
check that the node's state equals the logged state and the messages the model added are exactly the
logged ones (a node that crashed may have lost them). The trace is accepted iff TLC reaches the end
of it; the invariant `TraceNotAccepted` is then violated. Snapshot bytes are not compared (the model's
snapshot is the log prefix).

Results (2026-12-25), 36 runs, all accepted after the two fixes below:

- 3 nodes, `Run` mode (`RAFT_N=3`), seeds 1-17, 300-400 steps, 601-2289 events per run, batch 1, 2,
  3 or 64 chosen by the seed; seeds 10 and 15 install snapshots;
- 5 nodes, 3 initial voters, membership (`RAFT_N=5 RAFT_INIT=3`), seeds 1-16, 400 steps: committed
  learner promotions in seeds 1, 3, 4, 5, 11, 14, removals in 1, 5, 6, 8, 9, 10, 11, 12, 16, snapshot
  installs in 10 and 11;
- 4 nodes, 2 initial voters (`RAFT_N=4 RAFT_INIT=2`), seeds 21-23: promotions, a removal.

Each check uses one TLC worker and takes 3 s to 2 min, except seeds 1 (membership, 5 min), 7 (6 min), 10 (15 min, 2076 events) and 11 (membership, 16 min, 1633 events), run 10 at a time. A negative control (seed 1 with one logged commit
index lowered by 1) is rejected at that event (`<<"event", 232, 738>>`).

Mismatches found and their causes:

1. **Model:** after a reject from a node that the leader had just removed (seed 5, membership), the
   code's follow-up `SendAppend` in `HandleAppendResp` sends to that node even though it is no longer
   a member; the model's `LeaderSend` required membership. The model was too narrow (a deviation that
   made it under-approximate the code); `LeaderSend` now also allows a node that answered in the
   current term. This is not a safety problem in the code: the removed node only learns the log,
   including its own removal.
2. **Checker:** a node that crashes after saving and before sending loses its replies, so the check
   that the model's messages equal the logged ones does not apply to such an event (seed 13).

No code bug was found by trace validation.

## TLC results (2026-12-25, TLC 2026.12.24 from tla2tools, JDK 17, 24 cores)

No unguided configuration finished an exhaustive search. The network as a set that keeps duplicates,
together with clock steps that can happen at any time, makes the state space grow fast.

- **BFS on MC** (before the fix; the model has not changed there since): 3 voters, terms ≤2, log ≤2,
  |net| ≤3, no restarts, symmetry. Stopped after 25 min at depth 32: 59M states generated, 9.1M
  distinct, 3.2M still in the queue. No violation.
- **Random simulation**, depth 100, terms ≤3, log ≤3 (MCMembers: ≤4), |net| ≤8, the current `.cfg`
  files (all invariants, including `ConfigConsistent`, and `CommitMonotone` with the fixed rule):
  8 min per model before the fix (22-25M states each), 90 s per model after it. No violation.
- **Guided models**: see the table above. Membership and snapshots are now covered: the witnesses show
  that the paths are reached, and the `MCG_Safe*` runs check every behaviour up to the bound.

## Inductive invariant: Apalache and TLAPS (election fragment)

`inductive/` holds unbounded results for the election part of the model:

- `inductive/RaftElection.tla` is the election fragment of `Raft.tla` with a fixed configuration
  (`Membership = FALSE`). It over-approximates `Raft.tla`: PreVote, the vote lease and the log
  up-to-date check are dropped (they only disable steps), every way of learning a higher term is
  `AdoptTerm` with an arbitrary higher term, StepDown and Restart keep `term` and `vote`. Terms and
  messages are unbounded. A ghost `voted` records every granted vote `<<voter, term, candidate>>`.
  Variables carry Apalache type annotations (comments, ignored by TLC and TLAPS).
- `IndInv` = `TypeOK /\ VotedLink /\ VotedUnique /\ RespInv /\ VotesInv /\ ElectedInv /\ ElectionSafety`:
  a granted vote stays recorded and the voter's term never drops below it (while in that term its
  vote is that candidate); one vote per voter and term; every granted VoteResp in flight and every
  vote counted by a candidate/leader is recorded; every elected `<<t, i>>` has a quorum of recorded
  votes for `i` in `t`. ElectionSafety follows from quorum intersection.
- `inductive/MCElectionApa.tla` + `scripts/raft_apalache.sh [N...]`: Apalache 0.63 checks
  initiation (`--init=Init --inv=IndInv --length=0`) and consecution (`--init=IndInit --inv=IndInv
  --length=1`, where `IndInit` is an arbitrary state satisfying `IndInv`: terms are unbounded
  integers, up to K messages / elected records and 2K vote records), plus a vacuity check (an
  `IndInit` state with two leaders and a granted response in flight exists). Results 2026-12-26:
  N=3 (K=6) consecution 16 s, N=5 (K=8) 12 min; N=7 (`ConstInit7`) did not finish in 10 min.
  A mutation
  (grant without the `vote = Nil \/ vote = from` check) makes consecution fail.
- `inductive/RaftElectionProofs.tla` + `scripts/raft_tlaps.sh`: TLAPS (tlapm 1.6.0-pre) proves
  `Init => IndInv`, `IndInv /\ [Next]_vars => IndInv'` and `Spec => []ElectionSafety` for any finite
  `Server` (assumptions: `IsFiniteSet(Server)`, `Nil \notin Server`); quorum intersection is proved
  from `FiniteSetTheorems`. 212 obligations, no `OMITTED`, about 15 s.
- Tools: `scripts/fetch_apalache_tlaps.sh` puts Apalache, a JDK 21 (Apalache needs Java 21) and
  tlapm into `vendor/`. The gate section "raft inductive invariant" runs N=3 and the TLAPS proof and
  SKIPs when the tools are absent. Apalache, tlapm and its backends (Zenon, Isabelle, Z3) join the
  trusted base of these results.

Not done: the inductive invariant of the whole `Raft.tla` (LogMatching, LeaderCompleteness and
StateMachineSafety need invariants about logs in AppendEntries messages, `matchI`, commit, snapshots
and configuration changes; `Raft.tla` uses `RECURSIVE Fold` and `CHOOSE`-based `MaxOf`, which Apalache
does not take as is) and the election proof with membership changes (quorums of different
configurations intersect only under the one-change-at-a-time rule, which needs log invariants too).
