#!/usr/bin/env python3
"""Build examples/binary_search_goal114.json.

The packet is the Phase-3 handoff for the binary-search assertion 114.  The
actual VC includes the loop-invariant range facts (lo, mid, hi, LEN(a)); the
doc's one-line summary omits them, but without them the assertion is not
provable (e.g. nothing bounds mid by LEN(a)).
"""

from __future__ import annotations

import json
from pathlib import Path

from oberon_verifier.fol import (
    ARRAY_INT,
    BOOL,
    INT,
    Add,
    And,
    App,
    Definition,
    Forall,
    Implies,
    IntConst,
    Le,
    Len,
    Lt,
    Neq,
    Select,
    Var,
    Ge,
)
from oberon_verifier.proof_engine import HandoffPacket


def build_packet() -> HandoffPacket:
    a = Var("a", ARRAY_INT)
    lo = Var("lo", INT)
    mid = Var("mid", INT)
    hi = Var("hi", INT)
    key = Var("key", INT)
    i = Var("i", INT)
    j = Var("j", INT)

    is_sorted = Definition(
        "IsSorted",
        (a,),
        BOOL,
        Forall(
            i,
            Forall(
                j,
                Implies(
                    And(Le(IntConst(0), i), Lt(i, j), Lt(j, Len(a))),
                    Le(Select(a, i), Select(a, j)),
                ),
            ),
        ),
    )
    less = Var("p", INT)
    kparam = Var("key", INT)
    all_less = Definition(
        "AllLess",
        (a, less, kparam),
        BOOL,
        Forall(
            i,
            Implies(
                And(Le(IntConst(0), i), Lt(i, less)),
                Lt(Select(a, i), kparam),
            ),
        ),
    )
    all_greater = Definition(
        "AllGreater",
        (a, less, kparam),
        BOOL,
        Forall(
            i,
            Implies(
                And(Le(IntConst(0), i), Lt(i, less)),
                Le(kparam, Select(a, i)),
            ),
        ),
    )

    return HandoffPacket(
        goal=App("AllLess", (a, Add(mid, IntConst(1)), key), BOOL),
        definitions=[is_sorted, all_less, all_greater],
        variables={"a": ARRAY_INT, "lo": INT, "mid": INT, "hi": INT, "key": INT},
        assumptions={
            "h_sorted": App("IsSorted", (a,), BOOL),
            "h_mid_less": Lt(Select(a, mid), key),
            "h_allless": App("AllLess", (a, lo, key), BOOL),
            "h_lo_nonneg": Le(IntConst(0), lo),
            "h_lo_mid": Le(lo, mid),
            "h_mid_hi": Lt(mid, hi),
            "h_hi_len": Le(hi, Len(a)),
        },
        metadata={
            "name": "binary_search_goal_114",
            "source": "BinarySearch: ASSERT(AllLess(a, mid + 1, key), 114)",
            "note": (
                "The range assumptions come from the loop invariant and the "
                "guards of BinarySearch; they are needed in addition to the "
                "three facts shown in the short summary of the goal."
            ),
        },
        constraints={"max_proof_nodes": 5000, "max_attempts": 2},
    )


def main() -> None:
    root = Path(__file__).resolve().parent.parent
    out = root / "examples" / "binary_search_goal114.json"
    out.write_text(
        json.dumps(build_packet().to_dict(), ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
