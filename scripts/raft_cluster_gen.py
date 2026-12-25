#!/usr/bin/env python3
"""TASK.md 16.3: the Formal.SystemInv and the initialization of tests/statemachine/pilots/RaftCluster.cp
(docs/discussion/state-machines.md 7).  The verifier has no quantifiers over arrays in a system invariant that
z3 handles well, so every instance over nodes (N=3), terms (1..MT=3) and log indices (1..L=2) is written out.

  scripts/raft_cluster_gen.py   -- rewrites the text between "(* gen: begin *)" and "(* gen: end *)" in place
Not used by the gate (the gate verifies the .cp)."""
import os, re, sys
N, L, MT = 3, 2, 3
L1, T1 = L + 1, MT + 1
NODES = range(N); TERMS = range(1, MT + 1); IDX = range(1, L + 1)
def imp(a, b): return "(~(%s) OR (%s))" % (a, b)
def conj(xs): return " & ".join("(%s)" % x for x in xs) if xs else "TRUE"
def lg(n, k): return "lg[%s * L1 + %s]" % (n, k) if not isinstance(n, int) else "lg[%d]" % (n * L1 + k) if isinstance(k, int) else "lg[%d + %s]" % (n * L1, k)
def tl(t, k):
    if isinstance(t, int) and isinstance(k, int): return "tlog[%d]" % (t * L1 + k)
    return "tlog[(%s) * L1 + %s]" % (t, k)
def vf(n, t):
    if isinstance(n, int) and isinstance(t, int): return "vf[%d]" % (n * T1 + t)
    return "vf[(%s) * T1 + %s]" % (n, t)
def lgs(x, k): return "lg[(%s) * L1 + %d]" % (x, k)
def prefix_sym(x, t, m):  # lg of node expr x agrees with tlog of term expr t up to m
    return conj([imp("%d <= %s" % (k, m), "%s = %s" % (lgs(x, k), tl(t, k))) for k in IDX])
def prefix_tt(T, t, m):
    return conj([imp("%d <= %s" % (k, m), "%s = %s" % (tl(T, k), tl(t, k))) for k in IDX])
inv = {}
inv["Ranges"] = conj(["(0 <= term[%d]) & (term[%d] <= MT) & (0 <= role[%d]) & (role[%d] <= leader) & (0 <= commit[%d]) & (commit[%d] <= last[%d]) & (last[%d] <= L) & (0 <= cw[%d]) & (cw[%d] <= term[%d]) & (lg[%d] = 0)" % ((n,)*11 + (n * L1,)) for n in NODES]
    + ["(0 <= %s) & (%s <= term[%d]) & %s" % (lg(n, k), lg(n, k), n, imp("%d > last[%d]" % (k, n), "%s = 0" % lg(n, k))) for n in NODES for k in IDX]
    + ["(%s <= %s) OR (%d > last[%d])" % (lg(n, k), lg(n, k + 1), k + 1, n) for n in NODES for k in IDX if k < L]
    + ["(none <= %s) & (%s < N)" % (vf(n, t), vf(n, t)) for n in NODES for t in range(0, MT + 1)]
    + ["%s = none" % vf(n, 0) for n in NODES]
    + ["(none <= ld[%d]) & (ld[%d] < N) & (0 <= tlast[%d]) & (tlast[%d] <= L) & (0 <= cm[%d]) & (cm[%d] <= tlast[%d]) & (none <= ack[%d]) & (ack[%d] < N)" % ((t,)*9) for t in TERMS]
    + ["(ld[0] = none) & (tlast[0] = 0) & (cm[0] = 0)"]
    + ["(0 <= %s) & (%s <= %d) & %s" % (tl(t, k), tl(t, k), t, imp("%d > tlast[%d]" % (k, t), "%s = 0" % tl(t, k))) for t in TERMS for k in IDX]
    + ["%s = 0" % tl(t, k) for t in [0] for k in range(0, L1)] + ["%s = 0" % tl(t, 0) for t in TERMS]
    + ["(%s <= %s) OR (%d > tlast[%d])" % (tl(t, k), tl(t, k + 1), k + 1, t) for t in TERMS for k in IDX if k < L]
    + [imp("ld[%d] = none" % t, "tlast[%d] = 0" % t) for t in TERMS])
# votes and leaders
inv["Votes"] = conj([imp("%s # none" % vf(n, t), "(%d <= term[%d]) & (term[%s] >= %d)" % (t, n, vf(n, t), t)) for n in NODES for t in TERMS]
    + [imp("role[%d] # follower" % n, "(term[%d] >= 1) & (%s = %d)" % (n, vf(n, "term[%d]" % n), n)) for n in NODES]
    + [imp("role[%d] = candidate" % n, "ld[term[%d]] # %d" % (n, n)) for n in NODES]
    + [imp("role[%d] = leader" % n, "ld[term[%d]] = %d" % (n, n)) for n in NODES]
    + [imp("ld[%d] = %d" % (t, x), "(%s = %d) & (%s) & (term[%d] >= %d) & %s" % (vf(x, t), x,
        " OR ".join("(%s = %d)" % (vf(y, t), x) for y in NODES if y != x), x, t, imp("term[%d] = %d" % (x, t), "role[%d] = leader" % x))) for t in TERMS for x in NODES])
inv["ElectionSafety"] = conj([imp("(role[%d] = leader) & (role[%d] = leader)" % (i, j), "term[%d] # term[%d]" % (i, j)) for i in NODES for j in NODES if i < j])
# logs: an entry of term t has the prefix of the log of the leader of t (gives Log Matching)
inv["LogHistory"] = conj([imp("role[%d] = candidate" % n, "%s < term[%d]" % (lg(n, k), n)) for n in NODES for k in IDX]
    + [imp("%s > 0" % lg(n, k), "(ld[%s] # none) & (%d <= tlast[%s]) & %s" % (lg(n, k), k, lg(n, k),
        conj(["%s = %s" % (lg(n, kk), tl(lg(n, k), kk)) for kk in IDX if kk <= k]))) for n in NODES for k in IDX]
    + [imp("%s > 0" % tl(t, k), "(%s < %d) OR (%s = %d)" % (tl(t, k), t, tl(t, k), t)) for t in TERMS for k in IDX]
    + [imp("(%s > 0) & (%s < %d)" % (tl(t, k), tl(t, k), t), "(ld[%s] # none) & (%d <= tlast[%s]) & %s" % (tl(t, k), k, tl(t, k),
        conj(["%s = %s" % (tl(t, kk), tl(tl(t, k), kk)) for kk in IDX if kk <= k]))) for t in TERMS for k in IDX]
    + [imp("role[%d] = leader" % n, "(tlast[term[%d]] = last[%d]) & %s" % (n, n, conj(["%s = %s" % (lg(n, k), tl("term[%d]" % n, k)) for k in IDX]))) for n in NODES])
inv["LogMatching"] = conj([imp("(%d <= last[%d]) & (%d <= last[%d]) & (%s = %s)" % (k, a, k, b, lg(a, k), lg(b, k)),
    conj(["%s = %s" % (lg(a, kk), lg(b, kk)) for kk in IDX if kk <= k])) for a in NODES for b in NODES if a < b for k in IDX])
# commitment: cm[t] -- highest index committed by the leader of t, acknowledged by ack[t]
inv["Committed"] = conj([imp("cm[%d] > 0" % t, "(ld[%d] # none) & (ack[%d] # none) & (ack[%d] # ld[%d]) & (tlog[%d * L1 + cm[%d]] = %d) & %s" % (t, t, t, t, t, t, t,
        conj(["(term[%s] >= %d) & (last[%s] >= cm[%d]) & %s" % (x, t, x, t, prefix_sym(x, str(t), "cm[%d]" % t)) for x in ["ld[%d]" % t, "ack[%d]" % t]]))) for t in TERMS]
    + [imp("(ld[%d] # none) & (cm[%d] > 0)" % (T, t), "(tlast[%d] >= cm[%d]) & %s" % (T, t, prefix_tt(T, t, "cm[%d]" % t))) for T in TERMS for t in TERMS if t < T]
    + [imp("(%s = %d) & (role[%d] = candidate) & (term[%d] = %d) & (cm[%d] > 0) & ((ld[%d] = %d) OR (ack[%d] = %d))" % (vf(v, T), j, j, j, T, t, t, v, t, v),
        "(last[%d] >= cm[%d]) & %s" % (j, t, prefix_sym(str(j), str(t), "cm[%d]" % t))) for v in NODES for j in NODES if v != j for T in TERMS for t in TERMS if t < T]
    + ["(commit[%d] <= cm[cw[%d]]) & %s" % (n, n, prefix_sym(str(n), "cw[%d]" % n, "commit[%d]" % n)) for n in NODES])
# the fact RaftRole.HandleAppend assumes: entries of the leader of the follower's term agree with the follower's log up to its commit
inv["AppendSafe"] = conj([imp("(role[%d] = leader) & (term[%d] <= term[%d])" % (l, f, l), "(commit[%d] <= last[%d]) & %s" % (f, l,
    conj([imp("%d <= commit[%d]" % (k, f), "%s = %s" % (lg(f, k), lg(l, k))) for k in IDX]))) for l in NODES for f in NODES if l != f])

GROUPS = ["Ranges", "Votes", "ElectionSafety", "LogHistory", "LogMatching", "Committed", "AppendSafe"]

def wrap(e):
    """top-level conjuncts of e on separate lines"""
    out, d, cur, i = [], 0, "", 0
    while i < len(e):
        c = e[i]
        if c == "(": d += 1
        elif c == ")": d -= 1
        if d == 0 and e.startswith(" & ", i):
            out.append(cur); cur = ""; i += 3; continue
        cur += c; i += 1
    out.append(cur)
    return " &\n\t\t\t".join(out)

def text():
    out = ["\t\t(* gen: begin *)"]
    for g in GROUPS:
        out.append("\t\tF.SystemInv((* %s *)\n\t\t\t%s);" % (g, wrap(inv[g])))
    out.append("\t\t(* gen: end *)")
    return "\n".join(out)

def init():
    lines = ["\t(* gen: begin *)"]
    for a, n, v in [("term", N, "0"), ("role", N, "follower"), ("last", N, "0"), ("commit", N, "0"), ("cw", N, "0"),
                    ("lg", N * L1, "0"), ("vf", N * T1, "none"), ("ld", T1, "none"), ("tlast", T1, "0"), ("cm", T1, "0"),
                    ("ack", T1, "none"), ("tlog", T1 * L1, "0")]:
        lines.append("\t" + " ".join("%s[%d] := %s;" % (a, i, v) for i in range(n)))
    lines.append("\t(* gen: end *)")
    return "\n".join(lines)

if __name__ == "__main__":
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tests", "statemachine", "pilots", "RaftCluster.cp")
    s = open(p, encoding="utf-8").read()
    parts = re.split(r"[ \t]*\(\* gen: begin \*\)[\s\S]*?\(\* gen: end \*\)", s)
    assert len(parts) == 3, "two gen regions expected"
    s = parts[0] + text() + parts[1] + init() + parts[2]
    open(p, "w", encoding="utf-8").write(s)
