#!/usr/bin/env python3
"""CP3 range analysis: value ranges of the normalised features (training set as stored, test set
normalised at run time with min.dat/max.dat in float32, as minmax_normalize_point) and of the squared
distances, per scenario. Decides how many integer bits the fixed-point formats need.
usage: python3 cp3/scripts/data_ranges.py > cp3/results/data_ranges.md"""
import os, re, sys
import numpy as np
HK = os.path.join(os.path.dirname(__file__), "../../JACABenchSuite/sources/har-knn")

def load_points(path, nf):
    txt = open(path).read()
    recs = re.findall(r"\{\{([^}]*)\},\s*(-?\d+)\}", txt)
    X = np.array([[float(v) for v in r[0].split(",")] for r in recs], dtype=np.float32)
    y = np.array([int(r[1]) for r in recs])
    assert X.shape[1] == nf, X.shape
    return X, y

def load_vec(path):
    return np.array([float(v) for v in re.findall(r"-?\d+\.?\d*(?:[eE][-+]?\d+)?", open(path).read())], dtype=np.float32)

print("# CP3 data ranges (normalised features and squared distances)\n")
for sc, nf in (("wisdm", 43), ("pamap2", 90)):
    d = f"{HK}/scenario-{sc}"
    Xtr, ytr = load_points(f"{d}/train1_norm.dat", nf)
    Xte_raw, yte = load_points(f"{d}/test1_notnorm.dat", nf)
    mn, mx = load_vec(f"{d}/min.dat"), load_vec(f"{d}/max.dat")
    with np.errstate(divide="ignore", invalid="ignore"):
        Xte = ((Xte_raw - mn) / (mx - mn)).astype(np.float32)
    Xte[np.isnan(Xte)] = 0.0
    Xte[np.isinf(Xte)] = 1.0
    out = np.abs(Xte) > 1.0
    print(f"## {sc.upper()}: {Xtr.shape[0]} training x {Xte.shape[0]} test points, {nf} features\n")
    print("| set | min | max | max abs | values outside [0,1] | features with values outside [0,1] |")
    print("|---|---|---|---|---|---|")
    for name, X in (("training (stored normalised)", Xtr), ("test (normalised at run time)", Xte)):
        o = (X < 0) | (X > 1)
        print(f"| {name} | {X.min():.4f} | {X.max():.4f} | {np.abs(X).max():.4f} | {o.sum()} of {X.size} ({100*o.mean():.3f}%) | {int(o.any(axis=0).sum())} |")
    am = float(np.abs(np.concatenate([Xtr.ravel(), Xte.ravel()])).max())
    ib = int(np.ceil(np.log2(am + 1e-12))) + 1 if am >= 1 else 1
    print(f"\nLargest |value| {am:.4f}: the format needs at least {ib} integer bit(s) including the sign, "
          f"i.e. F <= {16 - ib} for 16 bits and F <= {32 - ib} for 32 bits to represent every value without saturation.")
    q = np.quantile(np.abs(Xte), [0.99, 0.999, 0.9999])
    print(f"Test |value| quantiles: 99% {q[0]:.3f}, 99.9% {q[1]:.3f}, 99.99% {q[2]:.3f}.")
    # training-data resolution (values are stored with 3 decimals)
    dec = re.findall(r"\d\.(\d+)", open(f"{d}/train1_norm.dat").read()[:20000])
    print(f"Training values are stored with {max(len(x) for x in dec)} decimals (resolution 0.001, about 2^-10).\n")
    # squared distances: all pairs (in chunks), K-th nearest
    D3, Dmax, gap = [], 0.0, []
    for i in range(0, Xte.shape[0], 256):
        q_ = Xte[i:i + 256].astype(np.float64)
        Dm = (q_ ** 2).sum(1)[:, None] + (Xtr.astype(np.float64) ** 2).sum(1)[None, :] - 2 * q_ @ Xtr.T.astype(np.float64)
        Dm = np.maximum(Dm, 0)
        part = np.sort(np.partition(Dm, 20, axis=1)[:, :21], axis=1)
        D3.append(part); Dmax = max(Dmax, float(Dm.max()))
    P = np.concatenate(D3)
    print("| squared distance | min | median | 99% | max |")
    print("|---|---|---|---|---|")
    for k, lab in ((1, "1st nearest"), (3, "3rd nearest"), (20, "20th nearest")):
        v = P[:, k - 1]
        print(f"| {lab} | {v.min():.4g} | {np.median(v):.4g} | {np.quantile(v, .99):.4g} | {v.max():.4g} |")
    print(f"| any pair (largest) | | | | {Dmax:.4g} |")
    g = P[:, 3] - P[:, 2]
    print(f"\nGap between the 3rd and 4th nearest squared distance: median {np.median(g):.3g}, "
          f"{(g < 2**-8).mean()*100:.1f}% of queries below 2^-8, {(g < 2**-12).mean()*100:.1f}% below 2^-12, "
          f"{(g < 2**-16).mean()*100:.1f}% below 2^-16 (small gaps make the 3rd neighbour sensitive to rounding).")
    k3 = float(np.quantile(P[:, 2], .99))
    print(f"Mode 1 (all operations in W bits) only has to represent the distances that matter: "
          f"the 3rd-nearest distance is <= {P[:,2].max():.3g} (99%: {k3:.3g}), so about "
          f"{int(np.ceil(np.log2(P[:,2].max()))) + 1} integer bits incl. sign keep every K=3 decision; larger distances may saturate harmlessly.\n")
