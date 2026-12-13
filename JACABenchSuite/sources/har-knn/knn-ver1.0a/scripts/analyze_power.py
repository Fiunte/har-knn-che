#!/usr/bin/env python3
"""
analyze_power.py - joins the run_power.sh log with the HWiNFO CSV.

For every run in the log it cuts the HWiNFO samples between the run's start
and end time and computes power, energy per pass, inferences/mJ, temperature,
clocks and throttling flags. Then it summarises the 3 rounds per configuration.

usage:
  python3 analyze_power.py HWINFO.csv [--runs results_power_s1.csv]
         [--configs configs_s1.txt] [--out power_s1] [--baseline V0]
         [--offset SECONDS] [--trim-start 2] [--trim-end 1] [--idle-w WATTS]

--offset = (Windows clock) - (WSL clock) in seconds. If you leave it out the
script estimates it from the power edges at each run start and falls back to
+1.0 s (your measured value) if the estimate looks unreliable.

Only the python3 standard library is needed.
"""
import argparse
import csv
import os
import re
import statistics as st
import sys
from bisect import bisect_left, bisect_right
from datetime import datetime

EPOCH = datetime(2000, 1, 1)
NAN = float('nan')
DEFAULT_OFFSET = 1.0  # WSL clock ~1 s behind the Windows clock


def isnum(x):
    return x == x


def med(xs):
    xs = [x for x in xs if isnum(x)]
    return st.median(xs) if xs else NAN


def mean(xs):
    xs = [x for x in xs if isnum(x)]
    return sum(xs) / len(xs) if xs else NAN


def fmt(x, nd=1):
    return '' if not isnum(x) else f'{x:.{nd}f}'


# ---------------------------------------------------------------- timestamps
def parse_wsl(s):
    """'2026-11-12 02:34:06.601435104' -> seconds since 2000-01-01 (naive local time).
    The fraction can have any number of digits (your `date` prints 8-9)."""
    d, t = s.strip().split(' ')
    hms, _, frac = t.partition('.')
    h, m, sec = (int(x) for x in hms.split(':'))
    frac = int((frac + '000000')[:6]) / 1e6
    day = (datetime.strptime(d, '%Y-%m-%d') - EPOCH).total_seconds()
    return day + h * 3600 + m * 60 + sec + frac


DATE_FORMATS = ['%d.%m.%Y', '%d/%m/%Y', '%Y-%m-%d', '%d-%m-%Y', '%m/%d/%Y', '%Y/%m/%d']


class HwClock:
    def __init__(self, fmt_=None):
        self.fmt = fmt_
        self.days = {}

    def day(self, ds):
        if ds in self.days:
            return self.days[ds]
        for f in ([self.fmt] if self.fmt else DATE_FORMATS):
            try:
                v = (datetime.strptime(ds, f) - EPOCH).total_seconds()
            except ValueError:
                continue
            self.fmt = f  # lock the format once one works
            self.days[ds] = v
            return v
        self.days[ds] = None
        return None

    def ts(self, ds, tm):
        d = self.day(ds.strip())
        if d is None:
            return None
        try:
            h, m, s = tm.strip().split(':')
            return d + int(h) * 3600 + int(m) * 60 + float(s)
        except ValueError:
            return None


# ------------------------------------------------------------- run log parse
def read_runs(path):
    runs, marks = [], {}
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or line.startswith('#'):
                continue
            p = line.split('|')
            if p[0] in ('IDLE_START', 'IDLE_END', 'IDLE2_START', 'IDLE2_END'):
                marks[p[0]] = parse_wsl(p[1])
                continue
            if len(p) < 10 or not p[0].isdigit():
                continue
            kv = dict(x.split('=', 1) for x in p[9].split() if '=' in x)
            try:
                r = dict(round=int(p[0]), tag=p[1], bin=p[2], T=int(p[3]),
                         t0=parse_wsl(p[7]), t1=parse_wsl(p[8]),
                         passes=int(kv['passes']), median_s=float(kv['median_s']),
                         mean_s=float(kv['mean_s']), sd_s=float(kv['sd_s']),
                         thr=float(kv['throughput']), checksum=kv.get('checksum', ''))
            except (KeyError, ValueError):
                print(f'WARNING: could not parse run line: {line[:90]}...', file=sys.stderr)
                continue
            r['n_inf'] = round(r['thr'] * r['median_s'])  # inferences per pass (3163 for WISDM)
            runs.append(r)
    return runs, marks


# ------------------------------------------------------------- HWiNFO parse
THERMAL_FLAGS = (
    ['Core Thermal Throttling (avg) [Yes/No]'] +
    [f'Core {c} Thermal Throttling [Yes/No]' for c in range(8)] +
    ['Core Critical Temperature (avg) [Yes/No]',
     'Package/Ring Thermal Throttling [Yes/No]',
     'Package/Ring Critical Temperature [Yes/No]',
     'IA: PROCHOT [Yes/No]', 'IA: Thermal Event [Yes/No]',
     'IA: Running Average Thermal Limit [Yes/No]', 'IA: VR Thermal Alert [Yes/No]'])
POWER_FLAGS = [
    'Core Power Limit Exceeded (avg) [Yes/No]',
    'Package/Ring Power Limit Exceeded [Yes/No]',
    'IA: VR TDC [Yes/No]',
    'IA: Electrical Design Point/Other (ICCmax,PL4,SVID,DDR RAPL) [Yes/No]',
    'IA: Package-Level RAPL/PBM PL1 [Yes/No]',
    'IA: Package-Level RAPL/PBM PL2,PL3 [Yes/No]']
THREAD_CLK = [f'Core {c} T{t} Effective Clock [MHz]' for c in range(8) for t in range(2)]


def load_hwinfo(path, datefmt):
    enc = 'latin-1'
    for e in ('utf-8-sig', 'cp1252', 'latin-1'):
        try:
            with open(path, encoding=e) as f:
                f.readline()
            enc = e
            break
        except UnicodeDecodeError:
            continue
    f = open(path, encoding=enc, errors='replace', newline='')
    rd = csv.reader(f)
    header = next(rd)
    # drop every non-ASCII char so '[°C]' and mojibake both become '[C]'
    names = [re.sub(r'[^\x20-\x7e]', '', h).strip() for h in header]
    idx = {}
    for i, n in enumerate(names):  # first occurrence wins (some names repeat)
        idx.setdefault(n, i)

    def need(name):
        if name not in idx:
            print(f'WARNING: HWiNFO column missing: {name}', file=sys.stderr)
            return None
        return idx[name]

    i_date, i_time = idx.get('Date', 0), idx.get('Time', 1)
    i_pkg, i_ia = need('CPU Package Power [W]'), idx.get('IA Cores Power [W]')
    i_pt, i_ct = need('CPU Package [C]'), idx.get('Core Max [C]')
    i_eff, i_clk = idx.get('Average Effective Clock [MHz]'), idx.get('Core Clocks (avg) [MHz]')
    i_use = idx.get('Total CPU Usage [%]')
    i_thr = [idx[n] for n in THREAD_CLK if n in idx]
    tf = [(n, idx[n]) for n in THERMAL_FLAGS if n in idx]
    pf = [(n, idx[n]) for n in POWER_FLAGS if n in idx]
    allf = tf + pf
    if i_pkg is None:
        sys.exit('ERROR: no "CPU Package Power [W]" column - is this the right HWiNFO log?')
    need_max = max([i for i in [i_date, i_time, i_pkg, i_ia, i_pt, i_ct, i_eff, i_clk, i_use]
                    if i is not None] + i_thr + [i for _, i in allf])

    clock = HwClock(datefmt)
    keys = ('ts', 'pkg_w', 'ia_w', 'pkg_t', 'core_t', 'eff', 'clk', 'busy', 'use', 'mask')
    S = {k: [] for k in keys}
    skipped = 0

    def num(row, i):
        if i is None:
            return NAN
        try:
            return float(row[i])
        except ValueError:
            return NAN

    for row in rd:
        if len(row) <= need_max:
            skipped += 1
            continue
        t = clock.ts(row[i_date], row[i_time])
        if t is None:
            skipped += 1
            continue
        mask = 0
        for bit, (_, i) in enumerate(allf):
            if row[i] == 'Yes':
                mask |= 1 << bit
        busy = [num(row, i) for i in i_thr]
        busy = [b for b in busy if isnum(b)]
        S['ts'].append(t)
        S['pkg_w'].append(num(row, i_pkg))
        S['ia_w'].append(num(row, i_ia))
        S['pkg_t'].append(num(row, i_pt))
        S['core_t'].append(num(row, i_ct))
        S['eff'].append(num(row, i_eff))
        S['clk'].append(num(row, i_clk))
        S['busy'].append(max(busy) if busy else NAN)
        S['use'].append(num(row, i_use))
        S['mask'].append(mask)
    f.close()
    if not S['ts']:
        sys.exit('ERROR: no usable rows in the HWiNFO file (date/time format? use --datefmt)')
    order = sorted(range(len(S['ts'])), key=S['ts'].__getitem__)
    if order != list(range(len(order))):
        print('NOTE: HWiNFO rows were not in time order; sorted them.', file=sys.stderr)
        S = {k: [v[i] for i in order] for k, v in S.items()}
    info = dict(encoding=enc, datefmt=clock.fmt, skipped=skipped, n=len(S['ts']),
                nthermal=len(tf), flagnames=[n.replace(' [Yes/No]', '') for n, _ in allf])
    return S, info


# ------------------------------------------------------------------ analysis
class Slicer:
    def __init__(self, S, info):
        self.S, self.ts, self.info = S, S['ts'], info

    def rng(self, a, b):
        return bisect_left(self.ts, a), bisect_right(self.ts, b)

    def vals(self, key, a, b):
        lo, hi = self.rng(a, b)
        return [x for x in self.S[key][lo:hi] if isnum(x)]

    def mean_in(self, key, a, b):
        v = self.vals(key, a, b)
        return sum(v) / len(v) if v else NAN

    def energy(self, a, b):
        """Joules in [a,b]. HWiNFO reports power averaged over the poll interval that ENDS
        at the row's timestamp, so row i covers (ts[i-1], ts[i]]. Returns (J, covered_fraction)."""
        ts, P = self.ts, self.S['pkg_w']
        n = len(ts)
        i, E, cov = bisect_left(ts, a), 0.0, 0.0
        while i < n:
            lo = ts[i - 1] if i > 0 else ts[i]
            s, e = max(lo, a), min(ts[i], b)
            if e > s and isnum(P[i]):
                E += P[i] * (e - s)
                cov += e - s
            if ts[i] >= b:
                break
            i += 1
        return E, cov / (b - a) if b > a else NAN

    def estimate_offset(self, runs):
        """Slide the run starts over the power trace and keep the shift where the
        idle->load step at each run start is sharpest (the 30 s cooldown precedes each start)."""
        cands = [x / 20 for x in range(-60, 121)]  # -3.0 .. +6.0 s in 0.05 s steps
        sc = []
        for d in cands:
            tot, n = 0.0, 0
            for r in runs:
                a = r['t0'] + d
                pre, post = self.mean_in('pkg_w', a - 3.0, a - 0.15), self.mean_in('pkg_w', a + 0.15, a + 3.0)
                if isnum(pre) and isnum(post):
                    tot += post - pre
                    n += 1
            sc.append(tot / n if n else NAN)
        valid = [s for s in sc if isnum(s)]
        if not valid:
            return NAN, NAN, (NAN, NAN)
        best = max(valid)
        k = sc.index(best)
        thr = 0.97 * best
        lo = hi = k
        while lo > 0 and isnum(sc[lo - 1]) and sc[lo - 1] >= thr:
            lo -= 1
        while hi < len(sc) - 1 and isnum(sc[hi + 1]) and sc[hi + 1] >= thr:
            hi += 1
        return (cands[lo] + cands[hi]) / 2, best, (cands[lo], cands[hi])


def analyse_run(sl, r, off, tr_s, tr_e, idle_w):
    a, b = r['t0'] + off, r['t1'] + off
    lo_t, hi_t = a + tr_s, b - tr_e
    P = sl.vals('pkg_w', lo_t, hi_t)
    out = dict(round=r['round'], tag=r['tag'], bin=r['bin'], T=r['T'], passes=r['passes'],
               median_s=r['median_s'], mean_s=r['mean_s'], sd_s=r['sd_s'], thr_med=r['thr'],
               n_inf=r['n_inf'], wall_s=r['t1'] - r['t0'], samples=len(P))
    p = mean(P)
    out['P_W'] = p
    out['P_sd_W'] = st.pstdev(P) if len(P) > 1 else NAN
    E_J, cov = sl.energy(a, b)
    out['cover_pct'] = 100 * cov
    out['E_med_mJ'] = p * r['median_s'] * 1000                 # plateau power x median pass time
    out['E_int_mJ'] = E_J / r['passes'] * 1000 if r['passes'] else NAN  # measured energy / passes
    out['E_act_mJ'] = (p - idle_w) * r['median_s'] * 1000 if isnum(idle_w) else NAN
    out['inf_mJ_med'] = r['n_inf'] / out['E_med_mJ']
    out['inf_mJ_int'] = r['n_inf'] / out['E_int_mJ'] if out['E_int_mJ'] else NAN
    out['inf_mJ_act'] = r['n_inf'] / out['E_act_mJ'] if isnum(out['E_act_mJ']) and out['E_act_mJ'] > 0 else NAN
    out['pre_idle_W'] = sl.mean_in('pkg_w', a - 15, a - 2)
    out['Tpre_C'] = sl.mean_in('pkg_t', a - 2, a)
    out['Tavg_C'] = mean(sl.vals('pkg_t', lo_t, hi_t))
    tp = sl.vals('pkg_t', a, b)
    out['Tpk_C'] = max(tp) if tp else NAN
    cm = sl.vals('core_t', a, b)
    out['TcoreMax_C'] = max(cm) if cm else NAN
    out['clk_eff_MHz'] = mean(sl.vals('eff', lo_t, hi_t))
    out['clk_busy_MHz'] = mean(sl.vals('busy', lo_t, hi_t))
    out['clk_avg_MHz'] = mean(sl.vals('clk', lo_t, hi_t))   # HWiNFO 'Core Clocks (avg)': mean core clock
    out['cpu_use_pct'] = mean(sl.vals('use', lo_t, hi_t))
    lo, hi = sl.rng(a, b)
    masks = sl.S['mask'][lo:hi]
    nt = sl.info['nthermal']
    tmask = (1 << nt) - 1
    n = max(len(masks), 1)
    out['thermal_pct'] = 100 * sum(1 for m in masks if m & tmask) / n
    out['powerlim_pct'] = 100 * sum(1 for m in masks if m >> nt) / n
    det = []
    for bit, name in enumerate(sl.info['flagnames']):
        c = sum(1 for m in masks if m >> bit & 1)
        if c:
            det.append(f'{name}:{100 * c / n:.0f}%')
    out['flags'] = ' '.join(det)
    return out


RUN_COLS = ['round', 'tag', 'bin', 'T', 'passes', 'median_s', 'mean_s', 'sd_s', 'thr_med', 'n_inf',
            'wall_s', 'samples', 'cover_pct', 'P_W', 'P_sd_W', 'E_med_mJ', 'E_int_mJ', 'E_act_mJ',
            'inf_mJ_med', 'inf_mJ_int', 'inf_mJ_act', 'pre_idle_W', 'Tpre_C', 'Tavg_C', 'Tpk_C',
            'TcoreMax_C', 'clk_eff_MHz', 'clk_busy_MHz', 'cpu_use_pct', 'thermal_pct', 'powerlim_pct', 'flags',
            'clk_avg_MHz']


def summarise(rows, order, base):
    by = {}
    for r in rows:
        by.setdefault(r['tag'], []).append(r)
    tags = [t for t in order if t in by] + sorted(t for t in by if t not in order)
    res = []
    for t in tags:
        g = by[t]
        s = dict(tag=t, T=g[0]['T'], n=len(g))
        for k in ('median_s', 'mean_s', 'thr_med', 'P_W', 'E_med_mJ', 'E_int_mJ', 'E_act_mJ',
                  'inf_mJ_med', 'inf_mJ_int', 'inf_mJ_act', 'Tpk_C', 'clk_eff_MHz', 'clk_busy_MHz', 'cpu_use_pct',
                  'clk_avg_MHz'):
            s[k] = med([x[k] for x in g])
        s['Tpk_C'] = max(x['Tpk_C'] for x in g if isnum(x['Tpk_C'])) if any(isnum(x['Tpk_C']) for x in g) else NAN
        e = [x['E_med_mJ'] for x in g if isnum(x['E_med_mJ'])]
        s['E_spread_pct'] = 100 * (max(e) - min(e)) / st.median(e) if len(e) > 1 else NAN
        s['thermal_pct'] = max(x['thermal_pct'] for x in g)
        s['powerlim_pct'] = max(x['powerlim_pct'] for x in g)
        res.append(s)
    b = next((s for s in res if s['tag'] == base), None)
    for s in res:
        s['speedup'] = b['median_s'] / s['median_s'] if b else NAN
        s['E_gain'] = b['E_med_mJ'] / s['E_med_mJ'] if b else NAN
        s['E_int_gain'] = b['E_int_mJ'] / s['E_int_mJ'] if b else NAN
    return res


SUM_COLS = [('tag', 'tag', 13, None), ('T', 'T', 2, 0), ('n', 'n', 1, 0),
            ('median_s', 's/pass', 7, 4), ('thr_med', 'inf/s', 8, 0), ('speedup', 'speedup', 7, 2),
            ('P_W', 'P(W)', 6, 1), ('E_med_mJ', 'E_med(mJ)', 9, 1), ('E_int_mJ', 'E_int(mJ)', 9, 1),
            ('inf_mJ_med', 'inf/mJ', 7, 2), ('inf_mJ_int', 'inf/mJ_int', 10, 2), ('inf_mJ_act', 'inf/mJ_act', 10, 2),
            ('E_gain', 'E_gain', 6, 2), ('E_spread_pct', 'spread%', 7, 1), ('Tpk_C', 'Tpk', 4, 0),
            ('clk_busy_MHz', 'clkBusy', 7, 0), ('thermal_pct', 'thr%', 4, 1), ('powerlim_pct', 'PL%', 5, 1),
            ('clk_avg_MHz', 'clkAvg', 6, 0)]


def table_text(res):
    lines = [' '.join(h.rjust(w) if k != 'tag' else h.ljust(w) for k, h, w, _ in SUM_COLS)]
    for s in res:
        cells = []
        for k, _, w, nd in SUM_COLS:
            v = s[k]
            cells.append(str(v).ljust(w) if k == 'tag' else (fmt(v, nd) if nd is not None else str(v)).rjust(w))
        lines.append(' '.join(cells))
    return '\n'.join(lines)


# ---------------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('hwinfo')
    ap.add_argument('--runs', default='results_power_s1.csv')
    ap.add_argument('--configs', default='configs_s1.txt', help='only used to order the summary table')
    ap.add_argument('--out', default='power_s1')
    ap.add_argument('--baseline', default='V0')
    ap.add_argument('--offset', type=float, default=None)
    ap.add_argument('--trim-start', type=float, default=2.0)
    ap.add_argument('--trim-end', type=float, default=1.0)
    ap.add_argument('--idle-w', type=float, default=None, help='override the idle package power (W)')
    ap.add_argument('--datefmt', default=None, help="HWiNFO date format, e.g. '%%d.%%m.%%Y' (auto by default)")
    a = ap.parse_args()

    runs, marks = read_runs(a.runs)
    if not runs:
        sys.exit(f'ERROR: no runs found in {a.runs}')
    S, info = load_hwinfo(a.hwinfo, a.datefmt)
    sl = Slicer(S, info)
    ts = S['ts']
    dts = [y - x for x, y in zip(ts, ts[1:])]
    print(f'HWiNFO: {info["n"]} rows ({info["skipped"]} skipped), encoding={info["encoding"]}, '
          f'date format={info["datefmt"]}, median poll interval {1000 * st.median(dts):.0f} ms, '
          f'span {ts[-1] - ts[0]:.0f} s')
    print(f'Runs:   {len(runs)} runs, tags: {len({r["tag"] for r in runs})}, '
          f'checksums: {len({r["checksum"] for r in runs})}')

    # ---- clock offset
    auto, contrast, (olo, ohi) = sl.estimate_offset(runs)
    if a.offset is not None:
        off, why = a.offset, 'fixed with --offset'
    elif isnum(auto) and contrast > 5 and abs(auto - DEFAULT_OFFSET) <= 1.5:
        off, why = auto, 'estimated from the power edges'
    else:
        off, why = DEFAULT_OFFSET, 'fallback: estimate not reliable'
    print(f'Offset: Windows - WSL = {off:+.2f} s ({why}). '
          f'Estimate was {fmt(auto, 2)} s (flat region {fmt(olo, 2)}..{fmt(ohi, 2)}, edge contrast {fmt(contrast, 1)} W); '
          f'you measured about +1.0 s.')

    # ---- coverage of the HWiNFO log
    t_first = marks.get('IDLE_START', runs[0]['t0']) + off
    t_last = marks.get('IDLE2_END', runs[-1]['t1']) + off
    if ts[0] > t_first or ts[-1] < t_last:
        print('WARNING: the HWiNFO log does not cover the whole session '
              f'(log {ts[0]:.0f}..{ts[-1]:.0f}, session {t_first:.0f}..{t_last:.0f}).')

    # ---- idle references
    pre = [sl.mean_in('pkg_w', r['t0'] + off - 15, r['t0'] + off - 2) for r in sorted(runs, key=lambda r: r['t0'])]
    idle_cool = med(pre)
    idle1 = sl.mean_in('pkg_w', marks['IDLE_START'] + off + 10, marks['IDLE_END'] + off) if 'IDLE_END' in marks else NAN
    idle2 = sl.mean_in('pkg_w', marks['IDLE2_START'] + off + 10, marks['IDLE2_END'] + off) if 'IDLE2_END' in marks else NAN
    idle_w = a.idle_w if a.idle_w is not None else idle_cool
    print(f'Idle package power: cooldown windows (median of {len(pre)}) {fmt(idle_cool)} W | '
          f'start idle {fmt(idle1)} W | end idle {fmt(idle2)} W -> using {fmt(idle_w)} W for idle-subtracted numbers')

    rows = [analyse_run(sl, r, off, a.trim_start, a.trim_end, idle_w) for r in sorted(runs, key=lambda r: r['t0'])]

    order = []
    if os.path.exists(a.configs):
        with open(a.configs, encoding='utf-8') as f:
            order = [ln.split('|')[0] for ln in f if '|' in ln]
    summary = summarise(rows, order, a.baseline)

    with open(f'{a.out}_runs.csv', 'w', newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(RUN_COLS)
        for r in rows:
            w.writerow([fmt(r[c], 4) if isinstance(r[c], float) else r[c] for c in RUN_COLS])
    with open(f'{a.out}_summary.csv', 'w', newline='') as f:
        keys = [k for k, _, _, _ in SUM_COLS] + ['mean_s', 'E_act_mJ', 'E_int_gain', 'clk_eff_MHz', 'cpu_use_pct']
        w = csv.writer(f, lineterminator='\n')
        w.writerow(keys)
        for s in summary:
            w.writerow([fmt(s[k], 4) if isinstance(s[k], float) else s[k] for k in keys])

    bad_cov = [r for r in rows if isnum(r['cover_pct']) and r['cover_pct'] < 90]
    hot = [r for r in rows if r['thermal_pct'] > 0 or r['powerlim_pct'] >= 5]
    text = []
    text.append(f'offset used {off:+.2f} s | idle {fmt(idle_w)} W | trim {a.trim_start}s start / {a.trim_end}s end | '
                f'baseline {a.baseline}')
    text.append(table_text(summary))
    text.append('')
    text.append('E_med = plateau power x median pass time | E_int = measured energy of the whole run / passes | '
                'inf/mJ_act = idle-subtracted | E_gain = E_med(baseline)/E_med | spread% = (max-min)/median of E_med over rounds')
    text.append(f'runs with HWiNFO coverage <90%: {len(bad_cov)} | runs with thermal throttling or >=5% power-limit samples: {len(hot)}')
    for r in hot:
        text.append(f'  round {r["round"]} {r["tag"]}: thermal {r["thermal_pct"]:.1f}% powerlim {r["powerlim_pct"]:.1f}% {r["flags"]}')
    block = '\n'.join(text)
    print()
    print(block)
    with open(f'{a.out}_summary.txt', 'w') as f:
        f.write(f'HWiNFO rows {info["n"]}, offset {off:+.2f} s ({why}); estimate {fmt(auto, 2)} '
                f'[{fmt(olo, 2)}..{fmt(ohi, 2)}] contrast {fmt(contrast, 1)} W\n')
        f.write(f'idle: cooldown {fmt(idle_cool)} W, start {fmt(idle1)} W, end {fmt(idle2)} W\n')
        f.write(block + '\n')
    print(f'\nWrote {a.out}_runs.csv, {a.out}_summary.csv, {a.out}_summary.txt')


if __name__ == '__main__':
    main()
