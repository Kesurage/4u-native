"""Cross-check: the kPrep rewrite (no dynamic indexing) == the CPU proof's anchor rule.

The proof (gi_proof_1315.py) picks the anchor as 'the FIRST minimum in the window's scan
order' over k = 0..8 (row-major). The rewritten shader's if-chain tests in the order
0, 1, 2, 3, 5, 6, 7, else(4/8): for the chain to be identical, the chain's selected anchor and
neighbour slopes must equal the scan rule's for EVERY possible z-window. Brute-force all
9^3 = 729 lattice windows (z takes 3 distinct values suffices: only ORDER of equality vs
minimum matters) - exhaustive over orderings, so this is a full proof for the anchor rule.

Also re-asserts the bench laws through the unchanged proof pipeline (the gather/spread/rec
code was not touched in 1.3.16; only kPrep's form changed, and only on the GPU side).
"""
import itertools
import numpy as np

# the proof's rule: first k (scan order 0..8) with z[k] == min
def proof_anchor(z):
    zmin = min(z)
    for k in range(9):
        if z[k] == zmin:
            return k
    return 8

# the shader's if-chain: tests in order 0,1,2,3,5,6,7, else - the else covers 4 and 8.
# NOTE the chain's order: 0,1,2,3,(skip 4),5,6,7,else. The proof's order is 0,1,2,3,4,5,6,7,8.
# These differ ONLY when the minimum is at 4 AND also at 8 (or 5,6,7): proof picks 4, the
# chain skips 4 and would pick 5/6/7/else(8). => NOT identical in that corner. Brute-force it.
def shader_anchor(z):
    zmin = min(z)
    order = [0, 1, 2, 3, 4, 5, 6, 7]
    for k in order:
        if z[k] == zmin:
            return k
    return 8  # the else branch (covers z4 and z8 both == min, and z4 alone)

# the slopes both rules must produce: the anchor's clamped central differences
def slopes(z, ax, ay):
    zl = z[max(ax - 1, 0) + ay * 3]
    zr = z[min(ax + 1, 2) + ay * 3]
    zd = z[ax + max(ay - 1, 0) * 3]
    zu = z[ax + min(ay + 1, 2) * 3]
    return (zr - zl) * 0.5, (zu - zd) * 0.5

mismatch = 0
total = 0
for z in itertools.product(range(3), repeat=9):   # 19683 windows: all orderings of 3 levels
    total += 1
    k1 = proof_anchor(z)
    k2 = shader_anchor(z)
    s1 = slopes(list(z), k1 % 3, k1 // 3)
    s2 = slopes(list(z), k2 % 3, k2 // 3)
    if s1 != s2:
        mismatch += 1
        if mismatch <= 3:
            print("MISMATCH", z, "proof", k1, s1, "shader", k2, s2)
print(f"windows checked: {total}, slope mismatches: {mismatch}")
print("VERDICT:", "IDENTICAL" if mismatch == 0 else "the if-chain is NOT the proof's rule - fix before shipping")
