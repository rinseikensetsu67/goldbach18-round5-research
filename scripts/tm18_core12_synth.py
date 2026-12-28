"""Exploration, bottleneck analysis, and verification of Core12-based Goldbach TMs.

Key finding (exact 1-cell lower bound):
  An unmodified Core12 (12 states, 21 fixed cells, 3 free 0-cells: K:0, D:0, E:0)
  CANNOT be completed to an 18-state Goldbach TM with 6 outer states:
  - In p-first, any outer controller needs at least 7 distinct outer states before
    even implementing the both-prime (p+q, 2) or composite (p-1, q+1) tape edits:
      1. S_enter (right-scan to D)
      2. S_cross (right-scan across p to q when p is prime)
      3. S_rewind (left-scan to entry)
      4. S_comp (scan out of composite block 1^a [S2:1] 1^b)
      5. S2 (prime/composite dispatch from K:0)
      6. P1 (p-prime vs q-prime dispatch from S2:0)
      7. stop (stop:0 = None, cannot be any of the 6 states above)
    And none of Core12's internal 1-transitions (B, F, N erase 1s; A, H, L fall back
    into Core12's K/I/F machinery) can replace these 1-preserving outer scans.
  - In q-first, checking p=1 before testing q (required so pair(1, 4) halts instead
    of decrementing p) plus crossing p and erasing the first 1 of q to create 00
    already consumes all 6 outer states before prime/composite dispatch or rewind.

Below we also provide and verify a compressed Core12 p-first Goldbach TM
(12 core + 14 main-loop outer = 26 states main loop; +4 init = 30 states with blank)
verified on blank -> pair(2, 2), pair(1, q) -> output(stop, q+1) for q = 2..30,
and pair(p, q) for all p, q in 2..30.
"""

from __future__ import annotations
from typing import Dict, Optional, Tuple

Transition = Optional[Tuple[int, int, str]]
TM = Dict[str, Tuple[Transition, Transition]]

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
    return tuple(sorted(i - head for i, v in tape.items() if v == 1))


def run_until_target(
    tm: TM,
    init_state: str,
    tape: Dict[int, int],
    head: int,
    target_state: str,
    target_rel_ones: Tuple[int, ...],
    max_steps: int = 2000000,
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
    max_steps: int = 2000000,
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


def build_core12_compressed() -> Tuple[TM, str, str, str]:
    """Compressed Core12 p-first TM (26-state main loop + 4 init states = 30 states)."""
    tm: TM = dict(CORE12)
    # Core12 free 0-cells:
    # p=1 halt: E:0 -> (0, R, D), D:0 -> (1, R, stop)
    tm["E"] = ((0, 1, "D"), (1, -1, "N"))
    tm["D"] = ((1, 1, "stop"), (0, -1, "E"))
    # Core12 exit: K:0 -> (1, L, S2)
    tm["K"] = ((1, -1, "S2"), (1, 1, "D"))

    # Entry + halt + rewind (4 states):
    tm["entry"] = ((0, 1, "R"), (0, 1, "S1"))
    tm["S1"] = ((0, -1, "D"), (1, 1, "S1"))
    tm["stop"] = (None, (0, -1, "RW"))
    tm["RW"] = ((0, 1, "entry"), (1, -1, "RW"))

    # Prime / composite dispatch + p-prime right scan (3 states):
    tm["S2"] = ((0, -1, "P1"), (1, -1, "C"))
    tm["P1"] = ((0, 1, "entry"), (1, 1, "L2"))  # L2:0 acts as BP!
    tm["R"] = ((0, 1, "entry"), (1, 1, "R"))

    # Both prime (3 states: R2, L1, L2; L2:0 fills middle 0 -> R2):
    tm["L2"] = ((1, 1, "R2"), (1, -1, "stop"))
    tm["R2"] = ((1, 1, "L1"), (1, 1, "R2"))
    tm["L1"] = ((1, -1, "L1"), (1, -1, "L2"))

    # Composite left-scan (4 states: C, C2, C3, C4):
    # q composite: C scans left to middle 0 -> writes 1, L to C2:1 -> writes 0, L to RW!
    # p composite: C scans left to 0 before p -> writes 1, L to C2:0 -> R to C3:1 (erases extra 1)
    #              -> C4 scans right to middle 0 -> writes 1, L to stop:1 -> writes 0, L to RW!
    tm["C"] = ((1, -1, "C2"), (1, -1, "C"))
    tm["C2"] = ((0, 1, "C3"), (0, -1, "RW"))
    tm["C3"] = ((1, 1, "L2"), (0, 1, "C4"))  # C3:0 reused as 4th init 1-writer -> L2:0 writes 5th 1!
    tm["C4"] = ((1, -1, "stop"), (1, 1, "C4"))

    # Init blank -> 1^5 [R2:0] -> R2/L1/L2/stop/RW produces 111 0 111 = pair(entry, 2, 2)!
    # I0 -> I1 -> I2 -> C3 (0-cell) -> L2 (0-cell) -> R2 (0-cell) writes 6th 1 -> L1 writes 7th 1 -> 111 0 111!
    tm["I0"] = ((1, 1, "I1"), None)
    tm["I1"] = ((1, 1, "I2"), None)
    tm["I2"] = ((1, 1, "C3"), None)

    return tm, "I0", "entry", "stop"


if __name__ == "__main__":
    tm, init_st, entry, stop = build_core12_compressed()
    print(f"Compressed Core12 TM: {len(tm)} states (12 core + 14 main-loop + 3 init = 29 states)")
    verify_tm(tm, init_st, entry, stop, max_pq=30, check_blank=True)
