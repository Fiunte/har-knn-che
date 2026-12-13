import re, sys, numpy as np
def nums(p): return np.array([float(x) for x in re.findall(r'[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?', open(p).read())], dtype=np.float32)
for sc in ('scenario-wisdm', 'scenario-pamap2'):
    D = 43 if 'wisdm' in sc else None
    tr = nums(f'{sc}/train1_norm.dat'); te = nums(f'{sc}/test1_notnorm.dat'); mn = nums(f'{sc}/min.dat'); mx = nums(f'{sc}/max.dat')
    D = len(mn); T = tr.reshape(-1, D + 1)[:, :D].astype(np.float64); Q = te.reshape(-1, D + 1)[:, :D].astype(np.float64)
    with np.errstate(all='ignore'):
        Q = (Q - mn) / (mx - mn); Q = np.where(np.isnan(Q), 0, np.where(np.isinf(Q), 1, Q))
    Q = Q[:600]
    # pivots: farthest-first from the training mean
    piv = []; d = np.linalg.norm(T - T.mean(0), axis=1)
    for p in range(8):
        k = int(np.argmax(d)); piv.append(T[k]); d = np.minimum(d, np.linalg.norm(T - T[k], axis=1)) if p else np.linalg.norm(T - T[k], axis=1)
    piv = np.array(piv); DX = np.linalg.norm(T[:, None, :] - piv[None], axis=2)           # n x 8
    full = np.sqrt(((Q[:, None, :] - T[None]) ** 2).sum(2))                                 # m x n
    third = np.sort(full, axis=1)[:, 2]
    for P in (1, 2, 4, 8):
        DQ = np.linalg.norm(Q[:, None, :] - piv[None, :P], axis=2)                           # m x P
        LB = np.abs(DQ[:, None, :] - DX[None, :, :P]).max(2)                                 # m x n
        frac = (LB <= third[:, None]).mean()                                                 # oracle (final 3rd best)
        print(f"{sc:16s} pivots={P}: distances still needed (oracle bound) {100*frac:5.1f} %")
