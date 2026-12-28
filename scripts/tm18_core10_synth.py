"""Synthesis and verification of minimal binary Goldbach TMs using Core10 / Core12."""

from __future__ import annotations
from typing import Dict, Optional, Tuple, List

Transition = Optional[Tuple[int, int, str]]
TM = Dict[str, Tuple[Transition, Transition]]

CORE10: TM = {
    "M": ((0, 1, "G"), (1, -1, "B")),
    "G": ((1, 1, "G"), (0, 1, "H")),
    "H": ((1, 1, "I"), (1, 1, "H")),
    "I": ((0, -1, "A"), (0, -1, "L")),
    "L": ((1, -1, "F"), (1, -1, "L")),
    "F": ((1, 1, "M"), (0, -1, "F")),
    "B": ((0, 1, "M"), (0, -1, "B")),
    "A": ((0, -1, "K"), (1, -1, "A")),
    "K": (None, (1, -1, "N")),
    "N": ((0, -1, "B"), (0, -1, "N")),
}

CORE12: TM = {
    "M": ((0, 1, "G"), (1, -1, "B")),
    "G": ((1, 1, "G"), (0, 1, "H")),
    "H": ((1, 1, "I"), (1, 1, "H")),
    "I": ((0, -1, "A"), (0, -1, "L")),
    "L": ((1, -1, "F"), (1, -1, "L")),
    "F": ((1, 1, "M"), (0, -1, "F")),
    "B": ((0, 1, "M"), (0, -1, "B")),
    "A": ((1, -1, "K"), (1, -1, "A")),
    "K": (None, (1, 1, "D")),
    "N": ((0, -1, "B"), (0, -1, "N")),
    "D": (None, (0, -1, "E")),
    "E": (None, (1, -1, "N")),
}


def is_prime(n: int) -> bool:
    return n >= 2 and all(n % d != 0 for d in range(2, int(n**0.5) + 1))


def make_pair_tape(p: int, q: int) -> Dict[int, int]:
    """1s on [0, p] (len p+1) and [p+2, p+q+2] (len q+1), 0s elsewhere."""
    tape: Dict[int, int] = {}
    for i in range(0, p + 1):
        tape[i] = 1
    for i in range(p + 2, p + q + 3):
        tape[i] = 1
    return tape


def make_output_tape(n: int) -> Dict[int, int]:
    """1s at -1 and [1, n], 0s elsewhere."""
    tape: Dict[int, int] = {-1: 1}
    for i in range(1, n + 1):
        tape[i] = 1
    return tape


def normalize_tape(tape: Dict[int, int], head: int) -> Tuple[int, ...]:
    """Return sorted tuple of relative positions of 1s."""
    return tuple(sorted(i - head for i, v in tape.items() if v == 1))


def run_until_target(
    tm: TM,
    init_state: str,
    tape: Dict[int, int],
    head: int,
    target_state: str,
    target_rel_ones: Tuple[int, ...],
    max_steps: int = 5000000,
    stop_on_halt: bool = False,
) -> Tuple[bool, int, str, int, Tuple[int, ...]]:
    st = init_state
    pos = head
    t = dict(tape)
    for step in range(1, max_steps + 1):
        b = t.get(pos, 0)
        tr = tm[st][b]
        if tr is None:
            return (False, step - 1, st, pos, normalize_tape(t, pos))
        w, d, nst = tr
        if w:
            t[pos] = 1
        else:
            t.pop(pos, None)
        pos += d
        st = nst
        if st == target_state:
            if stop_on_halt:
                if tm[st][t.get(pos, 0)] is None:
                    rel = normalize_tape(t, pos)
                    if rel == target_rel_ones:
                        return (True, step, st, pos, rel)
                    return (False, step, st, pos, rel)
            else:
                rel = normalize_tape(t, pos)
                if rel == target_rel_ones:
                    return (True, step, st, pos, rel)
    return (False, max_steps, st, pos, normalize_tape(t, pos))


def verify_tm(
    tm: TM,
    init_state: str,
    entry: str,
    stop: str,
    max_pq: int = 30,
    max_steps: int = 10000000,
    check_blank: bool = True,
    verbose: bool = True,
) -> bool:
    assert stop != entry, "stop must differ from entry"
    assert tm[stop][0] is None, "(stop, 0) must be None"

    if check_blank:
        target_22 = normalize_tape(make_pair_tape(2, 2), 0)
        ok, steps, st, pos, rel = run_until_target(
            tm, init_state, {}, 0, entry, target_22, max_steps=max_steps
        )
        if not ok:
            if verbose:
                print(f"FAIL blank({init_state}) -> pair({entry}, 2, 2): steps={steps} st={st} rel={rel[:20]}")
            return False

    for q in range(2, max_pq + 1):
        tape = make_pair_tape(1, q)
        target_out = normalize_tape(make_output_tape(q + 1), 0)
        ok, steps, st, pos, rel = run_until_target(
            tm, entry, tape, 0, stop, target_out, max_steps=max_steps, stop_on_halt=True
        )
        if not ok:
            if verbose:
                print(f"FAIL pair(1, {q}) -> output({stop}, {q+1}): steps={steps} st={st} rel={rel[:20]}")
            return False

    for p in range(2, max_pq + 1):
        for q in range(2, max_pq + 1):
            tape = make_pair_tape(p, q)
            if is_prime(p) and is_prime(q):
                tp, tq = p + q, 2
            else:
                tp, tq = p - 1, q + 1
            target = normalize_tape(make_pair_tape(tp, tq), 0)
            ok, steps, st, pos, rel = run_until_target(
                tm, entry, tape, 0, entry, target, max_steps=max_steps
            )
            if not ok:
                if verbose:
                    print(f"FAIL pair({p}, {q}) -> pair({tp}, {tq}): steps={steps} st={st} rel={rel[:20]}")
                return False

    if verbose:
        print(f"PASS! {len(tm)}-state TM verified on blank={check_blank}, p=1 q=2..{max_pq}, and p,q in 2..{max_pq}!")
    return True


def build_core12_pfirst() -> Tuple[TM, str, str, str]:
    """Compact Core12 p-first TM with blank bootstrap (RW+SH trick)."""
    tm: TM = dict(CORE12)
    tm["K"] = ((1, -1, "X"), (1, 1, "D"))
    tm["E"] = ((0, 1, "S_c"), (1, -1, "N"))

    tm["entry"] = ((1, -1, "BP3"), (0, 1, "S0"))
    tm["S0"] = ((0, -1, "D"), (1, 1, "S0"))
    tm["X"] = ((0, -1, "D1"), (1, 1, "CR"))
    tm["D1"] = ((0, 1, "Z"), (1, 1, "BP"))
    tm["Z"] = ((0, 1, "R1"), None)
    tm["R1"] = ((0, 1, "entry"), (1, 1, "R1"))

    tm["BP"] = ((1, 1, "R1"), None)
    tm["BP3"] = ((0, -1, "BP2"), None)
    tm["BP2"] = ((0, -1, "RW"), (0, 1, "BP4"))
    tm["BP4"] = ((1, 1, "RW"), None)

    tm["CR"] = ((0, 1, "CD"), (1, 1, "CR"))
    tm["CD"] = ((0, -1, "BP2"), (1, -1, "RW"))

    tm["RW"] = ((1, -1, "SH"), (1, -1, "RW"))
    tm["SH"] = ((0, 1, "S_c"), (0, -1, "RW"))
    tm["S_c"] = ((1, 1, "D"), (0, 1, "entry"))

    # Bootstrap blank -> 1^5 [R1:0] -> 1^5 0 [entry:0] -> (BP3->BP2->BP4->RW) -> 1^4 0 1^2 -> RW -> 1^3 0 1^3!
    tm["I0"] = ((1, 1, "I1"), None)
    tm["I1"] = ((1, 1, "I2"), None)
    tm["I2"] = ((1, 1, "I3"), None)
    tm["I3"] = ((1, 1, "I4"), None)
    tm["I4"] = ((1, 1, "R1"), None)
    return tm, "I0", "entry", "D"


def build_core10_qfirst() -> Tuple[TM, str, str, str]:
    """Compact Core10 q-first TM (no dedicated P state)."""
    tm: TM = dict(CORE10)
    tm["K"] = ((0, -1, "X"), (1, -1, "N"))

    # Front-end (5 states): p=1 halts in output(stop, q+1); p>=2 enters Core10 on q
    tm["entry"] = ((0, -1, "S1"), (0, 1, "S1"))
    tm["S1"] = ((0, -1, "S3"), (1, 1, "stop"))
    tm["stop"] = (None, (1, 1, "S0"))
    tm["S0"] = ((0, 1, "entry"), (1, 1, "S0"))
    tm["S3"] = ((0, 1, "Z0"), (0, -1, "K"))  # S3:0 = BOTH PRIME!

    # Dispatch: X:0 -> (0, L, S3) [q prime -> Core10 on p; p prime -> S3:0 BOTH PRIME!]
    #           X:1 -> (1, R, Y)  [composite -> heal 00 -> 11]
    tm["X"] = ((0, -1, "S3"), (1, 1, "Y"))

    # BOTH PRIME: 0 [S3:0] 0 0 0 1^{p-1} 0 0 0 1^{q-1} 0 0
    tm["Z0"] = ((0, 1, "Z0"), (1, 1, "B1"))
    tm["B1"] = ((1, 1, "B2"), (1, 1, "B1"))
    tm["B2"] = ((1, 1, "B2"), (1, 1, "B3"))
    tm["B3"] = ((0, 1, "W1"), (1, 1, "B3"))
    tm["W1"] = ((1, 1, "W2"), None)
    tm["W2"] = ((1, 1, "W3"), None)
    tm["W3"] = ((1, -1, "RW"), None)

    # COMPOSITE: Y heals 00 -> 11, CR scans right to 0
    tm["Y"] = ((1, 1, "Y"), (1, 1, "CR"))
    tm["CR"] = ((0, 1, "C1"), (1, 1, "CR"))
    tm["C1"] = ((0, 1, "C2"), None)
    tm["C2"] = ((0, 1, "C3"), None)
    # C3:1 = p composite: 1^{p+1} 0 0 0 [C3:1] 1^{q-2} -> fill 3 zeros, erase last 1 of 1^{p+1} -> 1^p 0 1^{q+2}!
    # C3:0 = q composite: 1^p 0 1^{q+1} 0 0 0 [C3:0] -> move L 3 steps, write 1 -> 1^p 0 1^{q+2}!
    tm["C3"] = ((0, -1, "Q1"), (1, -1, "P1"))
    tm["P1"] = ((1, -1, "P2"), None)
    tm["P2"] = ((1, -1, "P3"), None)
    tm["P3"] = ((1, -1, "P4"), None)
    tm["P4"] = (None, (0, -1, "RW"))

    tm["Q1"] = ((0, -1, "Q2"), None)
    tm["Q2"] = ((0, -1, "Q3"), None)
    tm["Q3"] = ((1, -1, "RW"), None)

    # Double-block rewind RW -> entry
    tm["RW"] = ((0, -1, "RW2"), (1, -1, "RW"))
    tm["RW2"] = ((0, 1, "RW3"), (1, -1, "RW"))
    tm["RW3"] = ((0, 1, "entry"), None)

    # Bootstrap blank -> 1 1 1 0 1 1 1 -> RW!
    tm["I0"] = ((1, 1, "I1"), None)
    tm["I1"] = ((1, 1, "I2"), None)
    tm["I2"] = ((1, 1, "I3"), None)
    tm["I3"] = ((0, 1, "W1"), None)  # reuses W1->W2->W3->RW!
    return tm, "I0", "entry", "stop"


if __name__ == "__main__":
    for name, fn in [("Core12 p-first", build_core12_pfirst), ("Core10 q-first", build_core10_qfirst)]:
        tm, init_st, entry, stop = fn()
        print(f"=== {name}: {len(tm)} states ===")
        verify_tm(tm, init_st, entry, stop, max_pq=30, check_blank=True)
