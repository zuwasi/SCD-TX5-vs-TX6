"""Export DEMO-RUNBOOK.md to a print-ready ESL-styled PDF via headless Chrome."""

import subprocess
import tempfile
from pathlib import Path
from markdown_it import MarkdownIt

DEMOS_DIR = Path(r"C:\Projects\SCD-TX\demos")
SRC_MD = DEMOS_DIR / "DEMO-RUNBOOK.md"
OUT_PDF = DEMOS_DIR / "DEMO-RUNBOOK.pdf"
CHROME = Path(r"C:\Program Files\Google\Chrome\Application\chrome.exe")

CSS = """
@page {
  size: A4 portrait;
  margin: 15mm 15mm 16mm 15mm;
  @bottom-left {
    content: "ESL \\00B7  ThreadX 5.7 to 6.5.2 Training | Instructor Demo Runbook";
    font-family: "Segoe UI", Arial, sans-serif;
    font-size: 8pt;
    color: #64748B;
  }
  @bottom-right {
    content: "Page " counter(page) " of " counter(pages);
    font-family: "Segoe UI", Arial, sans-serif;
    font-size: 8pt;
    color: #64748B;
  }
}

* { box-sizing: border-box; }

body {
  font-family: "Segoe UI", Arial, sans-serif;
  font-size: 9.4pt;
  line-height: 1.44;
  color: #1E293B;
  margin: 0;
  padding: 0;
}

.banner {
  background: #14294B;
  color: #FFFFFF;
  padding: 14px 18px 13px 18px;
  border-radius: 6px;
  border-left: 6px solid #C8102E;
  margin-bottom: 12px;
}

.banner .overline {
  font-size: 8pt;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: #FCA5A5;
  margin-bottom: 3px;
}

.banner h1 {
  font-size: 15pt;
  line-height: 1.25;
  margin: 0 0 6px 0;
  color: #FFFFFF;
  font-weight: 700;
}

.banner .meta {
  font-size: 8.4pt;
  color: #CBD5E1;
  line-height: 1.4;
}

.banner .meta strong {
  color: #FFFFFF;
}

h2 {
  font-size: 12pt;
  color: #14294B;
  border-bottom: 2px solid #C8102E;
  padding-bottom: 3px;
  margin: 15px 0 7px 0;
  page-break-after: avoid;
  break-after: avoid;
}

h2 + p {
  page-break-after: avoid;
  break-after: avoid;
}

.act-block {
  margin-bottom: 4px;
}

h3 {
  font-size: 9.6pt;
  color: #C8102E;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  margin: 10px 0 4px 0;
  page-break-after: avoid;
  break-after: avoid;
}

p { margin: 4px 0 6px 0; }

ul, ol {
  margin: 3px 0 7px 0;
  padding-left: 19px;
}

li {
  margin-bottom: 3.5px;
}

li > p {
  margin: 2px 0 4px 0;
}

li > ul, li > ol {
  margin: 3px 0 4px 0;
}

hr {
  display: none;
}

code {
  font-family: "Cascadia Code", Consolas, "Courier New", monospace;
  font-size: 8.2pt;
  background: #F1F5F9;
  color: #0F172A;
  padding: 1px 4px;
  border-radius: 3px;
}

pre {
  background: #0F172A;
  color: #F8FAFC;
  padding: 7px 10px;
  border-radius: 5px;
  margin: 5px 0 7px 0;
  page-break-inside: avoid;
  break-inside: avoid;
  white-space: pre-wrap;
  word-break: break-word;
  border-left: 3px solid #38BDF8;
}

pre code {
  background: transparent;
  color: #F8FAFC;
  padding: 0;
  font-size: 8.1pt;
  line-height: 1.38;
}

blockquote {
  background: #F6F8FA;
  border: 1px solid #DDE3EA;
  border-left: 4px solid #14294B;
  border-radius: 4px;
  padding: 8px 12px;
  margin: 5px 0 10px 0;
  color: #334155;
  page-break-inside: avoid;
  break-inside: avoid;
}

blockquote p { margin: 4px 0; }
blockquote p:first-child { margin-top: 0; }
blockquote p:last-child { margin-bottom: 0; }
blockquote ul, blockquote ol {
  margin: 4px 0 5px 0;
  padding-left: 18px;
}
blockquote li { margin-bottom: 2.5px; }

table {
  width: 100%;
  border-collapse: collapse;
  margin: 7px 0 10px 0;
  font-size: 8.4pt;
  page-break-inside: avoid;
  break-inside: avoid;
}

th {
  background: #14294B;
  color: #FFFFFF;
  text-align: left;
  padding: 5.5px 8px;
  font-weight: 600;
  border: 1px solid #14294B;
}

th code {
  background: rgba(255, 255, 255, 0.16);
  color: #FFFFFF;
  font-size: 7.9pt;
  padding: 1px 4px;
}

td {
  padding: 5px 8px;
  border: 1px solid #DDE3EA;
  vertical-align: top;
}

td[style*="text-align:right"], th[style*="text-align:right"] {
  white-space: nowrap;
}

tr:nth-child(even) td {
  background: #F8FAFC;
}

.keep-together {
  page-break-inside: avoid;
  break-inside: avoid;
}
"""


def main() -> None:
    md_text = SRC_MD.read_text(encoding="utf-8")
    # Remove the raw metadata block under H1 since we render it cleanly in the header banner
    lines = md_text.splitlines()
    body_start = 0
    for i, line in enumerate(lines):
        if line.strip() == "---":
            body_start = i + 1
            break
    body_md = "\n".join(lines[body_start:])

    md = MarkdownIt("commonmark", {"typographer": False}).enable("table")
    body_html = md.render(body_md)

    html = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Instructor Demo Runbook \u2014 ThreadX 5.7 vs. Eclipse ThreadX 6.5.2</title>
<style>{CSS}</style>
</head>
<body>
  <div class="banner">
    <div class="overline">ESL Customer Training \u00b7 SCD</div>
    <h1>Instructor Demo Runbook: ThreadX 5.7 vs. Eclipse ThreadX 6.5.2</h1>
    <div class="meta">
      <strong>Stack:</strong> QEMU RISC-V (RV32 &amp; RV64) \u00b7 MSYS2 GCC 16.1 \u00b7 Parasoft C/C++test Standard 2026.2 (MISRA C:2025)<br>
      <strong>Deck:</strong> SCD-TX5-vs-TX6.pptx (after Slide 9) \u00b7 <strong>Folder:</strong> C:\\Projects\\SCD-TX\\demos \u00b7 <strong>Live time:</strong> ~20\u201325 min
    </div>
  </div>
  {body_html}
</body>
</html>
"""

    with tempfile.TemporaryDirectory() as tmp:
        html_path = Path(tmp) / "runbook.html"
        html_path.write_text(html, encoding="utf-8")
        cmd = [
            str(CHROME),
            "--headless=new",
            "--disable-gpu",
            "--no-pdf-header-footer",
            f"--print-to-pdf={OUT_PDF}",
            html_path.as_uri(),
        ]
        res = subprocess.run(cmd, capture_output=True, text=True, check=False)
        if res.returncode != 0 or not OUT_PDF.exists():
            raise RuntimeError(f"Chrome PDF export failed (rc={res.returncode}): {res.stderr}")
        print(f"Exported {OUT_PDF} ({OUT_PDF.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
