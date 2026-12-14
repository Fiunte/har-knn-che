#!/usr/bin/env python3
"""Part III Advisor roofline figures: Intel Advisor's own roofline pages (HTML, written on the desktop by
JACABenchSuite/.../knn-ver1.0a/scripts/advisor_cp3.sh) rendered with headless Chrome, plus labels on the hot dots.
Dot names, positions and self times come from the rooflineData JSON inside each HTML page (printed below);
the label positions are pixel coordinates in the 2000x1400 render (window 1000x700 at device scale 2).
Run from the repo root: python3 report/media/generators/advisor_figs.py
"""
import json, os, subprocess, tempfile
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.image as mpimg

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SRC = os.path.join(ROOT, "JACABenchSuite/sources/har-knn/knn-ver1.0a/results/profiling/advisor_cp3")
OUT = os.path.join(ROOT, "report/media")
CROP_TOP = 168  # drop the path bar and the "Performance Metrics Summary" bar; keep the toolbar (Cores: N)

# run -> list of (label, dot pixel x, dot pixel y, text pixel x, text pixel y)
LABELS = {
    "adv_cp3_blksortf_T1": [
        ("blk_block distance loop\n(knn_blk.h:259, vectorised)", 1237, 479, 760, 330),
        ("blk_visit", 1241, 501, 1330, 610),
        ("blk_scan loop (knn_blk.h:475)", 719, 985, 760, 1090),
    ],
    "adv_cp3_blksortf_T6": [
        ("blk_block distance loop\n(knn_blk.h:259, vectorised)", 1147, 433, 1250, 560),
        ("blk_visit", 1087, 499, 880, 610),
        ("blk_thr loop (knn_blk.h:324)", 737, 959, 760, 1080),
    ],
    "adv_cp3_fx16blkea_T6": [
        ("fxb_block distance loop\n(knn_fx.c:566, 4 doubles per AVX2 op)", 991, 537, 1180, 760),
    ],
}


def obj_at(s, i):
    d, ins, esc = 0, False, False
    for j in range(i, len(s)):
        c = s[j]
        if ins:
            if esc: esc = False
            elif c == "\\": esc = True
            elif c == '"': ins = False
        elif c == '"': ins = True
        elif c == "{": d += 1
        elif c == "}":
            d -= 1
            if d == 0: return s[i:j + 1]


def dots(run):
    s = open(os.path.join(SRC, run + "_roofline.html"), encoding="utf-8", errors="replace").read()
    rd = json.loads(obj_at(s, s.find('{"rooflineData":')))["rooflineData"]
    print(f"{run}: {rd['measureY']}, total self time {rd['selfTime']:.3f} s")
    for L in rd["loops"]:
        print(f"   {L['name'][:55]:55s} AI {10**L['x']:.3f}  perf {10**L['y']:7.2f}  "
              f"self {L['selfTime']:.3f} s ({100*L['selfTime']/rd['selfTime']:.0f}%)")


def render(run, png):
    subprocess.run(["google-chrome", "--headless=new", "--disable-gpu", "--no-sandbox", "--hide-scrollbars",
                    "--force-device-scale-factor=2", "--window-size=1000,700", "--virtual-time-budget=8000",
                    "--screenshot=" + png, "file://" + os.path.join(SRC, run + "_roofline.html")],
                   check=True, capture_output=True)


def figure(run):
    dots(run)
    with tempfile.TemporaryDirectory() as td:
        png = os.path.join(td, "r.png")
        render(run, png)
        im = mpimg.imread(png)[CROP_TOP:]
    h, w = im.shape[:2]
    fig = plt.figure(figsize=(7.0, 7.0 * h / w))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.imshow(im, interpolation="lanczos")
    ax.set_axis_off()
    for text, x, y, tx, ty in LABELS.get(run, []):
        ax.annotate(text, (x, y - CROP_TOP), (tx, ty - CROP_TOP), fontsize=7.5, color="#1a1a1a",
                    family="DejaVu Sans", fontweight="bold", va="center",
                    bbox=dict(boxstyle="round,pad=0.25", fc="white", ec="#555555", lw=0.6),
                    arrowprops=dict(arrowstyle="-", color="#333333", lw=0.8, shrinkA=0, shrinkB=9))
    out = os.path.join(OUT, run + "_roofline.png")
    fig.savefig(out, dpi=280)
    plt.close(fig)
    print("wrote", out)


if __name__ == "__main__":
    for run in ("adv_cp3_blksortf_T1", "adv_cp3_blksortf_T6", "adv_cp3_fx16blkea_T6"):
        if run in LABELS:
            figure(run)
