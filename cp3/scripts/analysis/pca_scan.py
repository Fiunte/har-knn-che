import re, numpy as np
def nums(p): return np.array([float(x) for x in re.findall(r'[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?', open(p).read())], dtype=np.float32)
for sc in ('scenario-wisdm', 'scenario-pamap2'):
    tr = nums(f'{sc}/train1_norm.dat'); te = nums(f'{sc}/test1_notnorm.dat'); mn = nums(f'{sc}/min.dat'); mx = nums(f'{sc}/max.dat')
    D = len(mn); T = tr.reshape(-1, D + 1)[:, :D].astype(np.float64); Q = te.reshape(-1, D + 1)[:, :D].astype(np.float64)
    with np.errstate(all='ignore'):
        Q = (Q - mn) / (mx - mn); Q = np.where(np.isnan(Q), 0, np.where(np.isinf(Q), 1, Q))
    Q = Q[:400]; n = len(T)
    mu = T.mean(0); U = np.linalg.svd(T - mu, full_matrices=False)[2]
    PT = (T - mu) @ U.T; PQ = (Q - mu) @ U.T
    full = ((Q[:, None, :] - T[None]) ** 2).sum(2)
    for r in (8, 12, 16):
        LB = ((PQ[:, None, :r] - PT[None, :, :r]) ** 2).sum(2)
        for seed in (0, 1):
            cnt = 0; prev = None
            for qi in range(len(Q)):
                best = []                                   # sorted distances
                if seed and prev is not None:
                    for x in prev: best = sorted(best + [full[qi, x]])[:3]; cnt += 1
                # vectorised ascending scan with a running 3rd best: emulate in chunks of 1
                lb = LB[qi]; f = full[qi]; d3 = best[2] if len(best) == 3 else np.inf
                for x in range(n):
                    if lb[x] > d3: continue
                    cnt += 1
                    if f[x] < d3 or len(best) < 3:
                        best = sorted(best + [f[x]])[:3]; d3 = best[2] if len(best) == 3 else np.inf
                prev = np.argsort(f)[:3]
            print(f"{sc:16s} r={r:2d} seed={seed}: full distances {100*cnt/(len(Q)*n):5.1f} %  (+ r={r} bound per point)")
