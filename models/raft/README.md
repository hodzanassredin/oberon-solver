# TLA+ model of the active_bb Raft implementation (TASK.md item 18)

This is a model of the Raft core in active_bb (`Raft/ModActive/Core.cp`, module `RaftCore`, branch
`main-obx`), the driver loop of `RaftVNode.Pump` (`Raft/ModActive/VNode.cp`), and persistence in
`RaftKvStorage`. It follows the code, not the paper. The model was written from scratch; its shape
(variables per server, a message set, ghost history) follows Ongaro's `raft.tla`, but no text was copied.

Files:

- `Raft.tla` is the specification: actions, invariants and action properties.
- `MC.tla`/`MC.cfg` is the base model: 3 voters, PreVote, CheckQuorum, the vote lease and restarts.
  Uses symmetry.
- `MCMembers.tla`/`.cfg` checks membership: s1 and s2 are voters, s3 joins as a learner and is then
  promoted. Servers can also be removed.
- `MCSnap.tla`/`.cfg` checks snapshots: Compact and InstallSnapshot.
- `MCBug.tla`/`.cfg` checks `CommitMonotone` and is **expected to fail** (see "Found defect" below).

Running it:

```sh
scripts/fetch_tla.sh             # tla2tools.jar and, if needed, a portable JDK 17 -> vendor/tla
scripts/raft_tlc.sh MC           # or MCMembers, MCSnap, MCBug; logs in .work/tlc/<model>/tlc.log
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
(`snapIdx <= commit <= last`, which the code needs for the `TermAt` ASSERTs) and `ConfIndexOK`
(`confIndex` = the last configuration entry). `ConfigConsistent` is defined, but the configs do not
check it, because it fails on purpose after a commit decrease (see below). The action properties are
`LeaderAppendOnly` and `CommitMonotone`. Liveness is not modelled.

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

## Found defect: a follower's commit index decreases

`HandleAppend` (Core.cp 595-598) does this:

```
IF m.commit > nd.commit THEN nd.commit := MIN(m.commit, lastNew)
```

Here `lastNew = prev + cnt`. When the batch is limited, `lastNew` can be smaller than the current
`commit`. The leader sends such a batch when a delayed reject lowers `next[p]` to `match[p]+1` while
`match[p]` is stale (the follower's acks were lost). The paper has the same rule, and Ongaro's
`raft.tla` lets commit go down in the same way. But active_bb claims that commit only grows
(`Raft.md`, `Storage.cp`). `RaftKvStorage.Save` writes the lower `nd.commit`. After a restart,
`SetCommit`/`Rebuild` then fall back to an older configuration, which is the case that
`mutNoCommitRestore` guards against.

The defect was confirmed in a scratch copy of BlackBox (active_bb itself was not changed). The
scenario is the module `Raft_devCommitDec` (kept as `models/raft/repro/CommitDec.cp`), run with
`tools/unit.sh Raft_devCommitDec --compile RaftCore`. With 3 nodes and batch 1, the output is
"B commit before 3, after 1". A possible fix is to only ever raise commit:
`new := MIN(m.commit, lastNew); IF new > nd.commit THEN …`. Applying it is up to active_bb
(`main-obx`).

## Trace validation (proposal)

`Raft_devSim` (Raft_dev/Mod/Sim.cp) is deterministic and is reproduced by its seed, but it writes no
event log. Only the result goes to `Log`. Here is how to add trace validation without changing the
core:

1. Add a hook to `Raft_devSim` (a tracer procedure, like `RaftVNode.Config.tracer`). It writes one
   line per input: `Step(to, kind, from, term, index, logTerm, commit, n, ok, match)`, `Tick(i)`,
   `Propose(i)`, `Crash(i)`/`Restart(i)`, `Compact(i, k)`. After each input it also writes the
   snapshot `(term, vote, role, last, commit)` of the node.
2. A converter turns the log into `Trace.tla` with a sequence of records.
3. Write a spec `RaftTrace.tla` with `INSTANCE Raft`. Each trace step must be one or more model
   actions (stuttering is allowed for Tick and Expire), and its post-state must match the snapshot.
   TLC checks that the trace is a behaviour of the model. If it is not, either the model or the code
   is wrong.

## TLC results (2026-12-25, TLC 1.8.0, JDK 17, 24 cores)

No configuration finished an exhaustive search. The network as a set that keeps duplicates,
together with clock steps that can happen at any time, makes the state space grow fast.

- **BFS on MC**: 3 voters, terms ≤2, log ≤2, |net| ≤3, no restarts, symmetry. Stopped after 25 min
  at depth 32: 59M states generated, 9.1M distinct, 3.2M still in the queue. No violation.
  (`.work/tlc/MC-bfs.log`)
- **Random simulation**, 8 min per model, depth 100, terms ≤3, log ≤3 (MCMembers: ≤4), |net| ≤8:
  MC with restarts 25.4M states, MCMembers 24.2M, MCSnap 22.2M. No violation of any invariant or
  of `LeaderAppendOnly`. These are the current `.cfg` files.
- **Coverage check (shows the result is not vacuous).** BFS finds a commit at index ≥2 in 22 steps.
  Random simulation, however, did not reach a committed promotion of a learner, a snapshot install
  followed by further commits, or a commit at index ≥2 in the membership configuration within its
  time budget. Membership and snapshots are therefore **covered weakly**. Next steps: guided
  configurations (ACTION_CONSTRAINT), TLC's `-dfid`, or Apalache.
- **`CommitMonotone`**: TLC did not reach the counterexample within its budget. Unguided, it needs
  about 25 steps with delivery out of order. The violation was confirmed directly in the code (see
  above).
