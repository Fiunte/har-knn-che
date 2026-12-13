# report/

| File | Content |
|---|---|
| `Final_Report.pdf` | **the report**: title page, contents, overview (summary, goals table, negative results, extensions, repository), then Parts I–III |
| `final_report.md` | source of the overview |
| `checkpoint1.md`, `checkpoint2.md`, `checkpoint3.md` | sources of Parts I–III (also rendered alone as `Checkpoint<N>_Report.pdf`) |
| `media/` | figures and screenshots (`media/generators/`: the scripts that draw the plots) |
| `make_final.py` | builds `Final_Report.pdf` (two passes, so the contents get page numbers) |
| `make_pdf.py` | markdown → HTML → PDF with headless Chrome |

Rebuild: `python3 report/make_final.py` (needs Python `markdown`, Google Chrome and poppler-utils).
