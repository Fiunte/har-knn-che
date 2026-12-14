#!/usr/bin/env python3
"""Markdown report -> styled HTML -> PDF with headless Chrome (A4).
Usage: python3 report/make_pdf.py report/checkpoint2.md report/Checkpoint2_Report.pdf
Handles the pandoc-style figure syntax used in the reports: ![caption](src){width=NN%}"""
import html, os, re, subprocess, sys, tempfile
import markdown

src, out = sys.argv[1], sys.argv[2]
base = os.path.dirname(os.path.abspath(src))
text = open(src, encoding="utf-8").read()

def figure(m):
    cap, path, width = m.group(1), m.group(2), m.group(3) or "95%"
    cap_html = re.sub(r"`([^`]+)`", r"<code>\1</code>", html.escape(cap))   # inline code in captions
    return (f'\n<figure><img src="{html.escape(path)}" style="width:{width}">'
            f'<figcaption>{cap_html}</figcaption></figure>\n')
text = re.sub(r'!\[([^\]]*)\]\(([^)\s]+)\)(?:\{width=([0-9.]+%)\})?', figure, text)

# python-markdown needs a blank line before a list and 4 spaces per nesting level; the reports use GitHub style
# (a list right after its paragraph, 2 spaces per level). Rewrite list lines outside code blocks accordingly.
LIST = re.compile(r"^( *)([-*]|\d+\.) +")
fixed, in_code = [], False
for line in text.split("\n"):
    if line.startswith("```"):
        in_code = not in_code
    q = "" if in_code else re.match(r"^(> ?)?", line).group(0)          # the same rule inside a "> " box
    core = line[len(q):]
    m = None if in_code else LIST.match(core)
    if m and q:
        prev = fixed[-1][len(q):] if fixed and fixed[-1].startswith(q.strip()) else ""
        if prev.strip() and not LIST.match(prev.lstrip(" ")) and not prev.startswith(" "):
            fixed.append(">")
        fixed.append(q + " " * (2 * len(m.group(1))) + core[len(m.group(1)):])
        continue
    if m:
        line = " " * (2 * len(m.group(1))) + line[len(m.group(1)):]      # 2 spaces per level -> 4
        prev = fixed[-1] if fixed else ""
        if prev.strip() and not LIST.match(prev) and not prev.startswith((" ", "|", ">")):
            fixed.append("")                                                  # list directly after a paragraph
    fixed.append(line)
text = "\n".join(fixed)
body = markdown.markdown(text, extensions=["tables", "fenced_code", "sane_lists", "attr_list"])
body = body.replace("<p><strong>Table", '<p class="tcap"><strong>Table')   # keep table captions with their table
css = """
@page { size: A4; margin: 16mm 15mm 18mm 15mm;
        @bottom-center { content: counter(page) " / " counter(pages); font-size: 8pt; color: #666; } }
body { font-family: "DejaVu Sans", Arial, sans-serif; font-size: 9.4pt; line-height: 1.42; color: #111; }
h1 { font-size: 18pt; margin: 0 0 6pt; }
h2 { font-size: 13.5pt; margin: 16pt 0 6pt; border-bottom: 1px solid #bbb; padding-bottom: 2pt; break-after: avoid; }
h3 { font-size: 11pt; margin: 12pt 0 4pt; break-after: avoid; }
p { margin: 4pt 0 6pt; text-align: justify; }
ul { margin: 4pt 0 6pt 0; padding-left: 16pt; } li { margin: 2pt 0; }
blockquote { margin: 6pt 0; padding: 4pt 10pt; border-left: 3px solid #2a78d6; background: #f3f6fb; }
code { font-family: "DejaVu Sans Mono", monospace; font-size: 8.4pt; background: #f2f2f0; padding: 0 2px; border-radius: 2px; }
pre { background: #f2f2f0; padding: 6pt 8pt; font-size: 7.8pt; line-height: 1.3; white-space: pre; overflow: hidden; break-inside: avoid; }
pre code { background: none; padding: 0; }
table { border-collapse: collapse; width: 100%; margin: 6pt 0 10pt; font-size: 8.3pt; break-inside: avoid; }
thead { display: table-header-group; }
.tcap { break-after: avoid; margin-top: 8pt; }
tr { break-inside: avoid; }
th, td { border: 1px solid #c9c9c4; padding: 3pt 5pt; vertical-align: top; text-align: left; }
th { background: #ecebe7; }
figure { margin: 8pt 0 10pt; text-align: center; break-inside: avoid; }
figure img { max-width: 100%; }
figcaption { font-size: 8.3pt; color: #333; text-align: justify; margin-top: 4pt; }
hr { border: none; border-top: 1px solid #ddd; margin: 12pt 0; }
.pagebreak { break-before: page; }
h1.part { font-size: 20pt; margin: 0 0 4pt; padding-bottom: 4pt; border-bottom: 2px solid #2a78d6; }
.titlepage { text-align: left; padding-top: 70mm; }
.titlepage .t1 { font-size: 24pt; font-weight: bold; line-height: 1.2; margin-bottom: 10pt; }
.titlepage .t2 { font-size: 13pt; color: #333; margin-bottom: 40pt; }
.titlepage p { text-align: left; font-size: 10.5pt; margin: 3pt 0; }
table.toc { border: none; font-size: 9.4pt; break-inside: auto; }
table.toc td { border: none; padding: 1.2pt 4pt; }
table.toc tr.l1 td { font-weight: bold; padding-top: 7pt; }
table.toc td.pg { text-align: right; width: 12mm; }
table.toc a { color: #111; text-decoration: none; }
"""
page = f'<!doctype html><html><head><meta charset="utf-8"><base href="file://{base}/"><style>{css}</style></head><body>{body}</body></html>'
with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as f:
    f.write(page)
    tmp = f.name
subprocess.run(["google-chrome", "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                f"--print-to-pdf={os.path.abspath(out)}", f"file://{tmp}"],
               check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
os.unlink(tmp)
print("wrote", out)
