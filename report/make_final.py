#!/usr/bin/env python3
"""make_final.py - the complete final report as ONE PDF: title page, contents (with page numbers), the overview
(final_report.md: summary, goals table, did-not-improve list), then the three checkpoint reports as Parts I-III.
Two passes through make_pdf.py: the first locates every heading in the PDF (pdftotext), the second prints the
contents with those page numbers. Usage (repo root): python3 report/make_final.py  -> report/Final_Report.pdf"""
import html, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Final_Report.pdf")
TMP = os.path.join(HERE, ".final_combined.md")
TITLE = "HAR-kNN on a PC, an ARM Cortex-A9 and an FPGA"
SUB = "Final Report"
PARTS = [("final_report.md", "Overview: Summary, Goals Table and Conclusions", None),
         ("checkpoint1.md", "Part I. Checkpoint 1: the PC (profiling, compiler flags, code transformations, OpenMP)", "I"),
         ("checkpoint2.md", "Part II. Checkpoint 2: ARM against ARM + FPGA on the ZedBoard (float)", "II"),
         ("checkpoint3.md", "Part III. Checkpoint 3: fixed point on the CPU and the FPGA, ARM optimisations, energy", "III")]


def plain(t):
    """heading text as it appears in the PDF: no markdown markup."""
    t = re.sub(r"`([^`]*)`", r"\1", t)
    t = re.sub(r"\*+([^*]+)\*+", r"\1", t)
    return re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", t).strip()


def part_text(fname, title, tag, toc):
    s = open(os.path.join(HERE, fname), encoding="utf-8").read()
    if tag:                                              # drop the checkpoint's own title and course/author lines
        s = re.sub(r"\A# [^\n]*\n(\s*\*\*(Course|Project|Authors):\*\*[^\n]*\n)*", "", s)
    pid = "p" + (tag or "0").lower()
    out, in_code, n = [], False, 0
    toc.append((1, title, pid))
    for line in s.split("\n"):
        if line.startswith("```"):
            in_code = not in_code
        m = None if in_code else re.match(r"^(##) (.+?)\s*$", line)
        if m:
            n += 1
            hid = f"{pid}-{n}"
            toc.append((2, plain(m.group(2)), hid))
            line = f"## {m.group(2)} {{#{hid}}}"
        out.append(line)
    head = f'<div class="pagebreak"></div>\n\n<h1 class="part" id="{pid}">{html.escape(title)}</h1>\n\n'
    return head + "\n".join(out)


def build(pages):
    toc, parts = [], []
    for f, t, tag in PARTS:
        parts.append(part_text(f, t, tag, toc))
    rows = []
    for i, (lvl, text, hid) in enumerate(toc):
        pg = str(pages[i]) if pages and pages[i] else "&nbsp;&nbsp;"
        ind = ' style="padding-left:14pt"' if lvl == 2 else ""
        rows.append(f'<tr class="l{lvl}"><td{ind}><a href="#{hid}">{html.escape(text)}</a></td>'
                    f'<td class="pg">{pg}</td></tr>')
    title = (f'<div class="titlepage"><div class="t1">{TITLE}</div><div class="t2">{SUB}</div>'
             '<p><b>Course:</b> Efficient Heterogeneous Computing (M.EIC033), M.Sc. in Informatics and Computing '
             'Engineering, FEUP, 2026/27</p>'
             '<p><b>Project:</b> HAR-kNN (JACA Benchmark Suite), WISDM and PAMAP2 scenarios</p>'
             '<p><b>Author:</b> Luís Pedro Neto Fiunte (up202208819)</p>'
             '<p><b>Repository:</b> <a href="https://github.com/Fiunte/har-knn-che">https://github.com/Fiunte/har-knn-che</a></p>'
             '<p><b>Date:</b> December 2026</p></div>')
    contents = ('<div class="pagebreak"></div>\n\n<h2>Contents</h2>\n\n<table class="toc">' + "".join(rows) +
                "</table>")
    doc = title + "\n\n" + contents + "\n\n" + "\n\n".join(parts) + "\n"
    open(TMP, "w", encoding="utf-8").write(doc)
    subprocess.run([sys.executable, os.path.join(HERE, "make_pdf.py"), TMP, OUT], check=True,
                   stdout=subprocess.DEVNULL)
    return toc


def norm(t):
    return re.sub(r"\s+", " ", t).strip().lower()


def locate(toc):
    """page of every heading, searched in document order after the contents pages."""
    n = int(re.search(r"Pages:\s+(\d+)", subprocess.run(["pdfinfo", OUT], capture_output=True, text=True).stdout)
            .group(1))
    text = [norm(subprocess.run(["pdftotext", "-f", str(p), "-l", str(p), OUT, "-"], capture_output=True,
                                text=True).stdout) for p in range(1, n + 1)]
    start = next(p for p in range(n) if norm(PARTS[0][1])[:40] in text[p] and "contents" not in text[p][:40])
    pages, p = [], start
    for lvl, t, _ in toc:
        q = n
        for key in (norm(t)[:34], norm(t)[:16]):            # short key: code font may break the long one
            q = p
            while q < n and key not in text[q]:
                q += 1
            if q < n:
                break
        if q == n:
            print("not found:", t)
            pages.append(None)
            continue
        pages.append(q + 1)
        p = q
    return pages, n


toc = build(None)
pages, n = locate(toc)
build(pages)
pages2, n2 = locate(toc)
os.unlink(TMP)
print(f"wrote {OUT}: {n2} pages, {len(toc)} contents entries" +
      ("" if pages2 == pages else " (WARNING: page numbers moved in pass 2)"))
