import re, numpy as np
def nums(p): return np.array([float(x) for x in re.findall(r'[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?', open(p).read())], dtype=np.float32)
for sc in ('scenario-wisdm', 'scenario-pamap2'):
    tr = nums(f'{sc}/train1_norm.dat'); te = nums(f'{sc}/test1_notnorm.dat'); mn = nums(f'{sc}/min.dat'); mx = nums(f'{sc}/max.dat')
    D = len(mn); T = tr.reshape(-1, D + 1)[:, :D].astype(np.float64); Q = te.reshape(-1, D + 1)[:, :D].astype(np.float64)
    with np.errstate(all='ignore'):
        Q = (Q - mn) / (mx - mn); Q = np.where(np.isnan(Q), 0, np.where(np.isinf(Q), 1, Q))
    Q = Q[:600]
    mu = T.mean(0); U = np.linalg.svd(T - mu, full_matrices=False)[2]          # rows = principal directions
    full = ((Q[:, None, :] - T[None]) ** 2).sum(2); order = np.argsort(full, axis=1); third = np.take_along_axis(full, order[:, 2:3], 1)
    PT = (T - mu) @ U.T; PQ = (Q - mu) @ U.T
    ev = np.linalg.svd(T - mu, compute_uv=False) ** 2; ev /= ev.sum()
    for r in (2, 4, 8, 12, 16):
        LB = ((PQ[:, None, :r] - PT[None, :, :r]) ** 2).sum(2)
        oracle = (LB <= third).mean()
        # realistic: scan in increasing LB order (sorted per query), stop when LB > current 3rd best
        need = []
        for qi in range(0, 600, 3):
            o = np.argsort(LB[qi]); best = []
            cnt = 0
            for x in o:
                if len(best) == 3 and LB[qi, x] > best[2]: break
                cnt += 1; best = sorted(best + [full[qi, x]])[:3]
            need.append(cnt / len(o))
        print(f"{sc:16s} r={r:2d} ({100*ev[:r].sum():4.1f}% var): full distances needed: oracle {100*oracle:5.1f} %, sorted-LB scan {100*np.mean(need):5.1f} %")
