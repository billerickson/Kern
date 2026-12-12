"""uv run --with markdown==3.9 lab/book/site.py /path/to/empty-output"""
from html import escape
import json
from html.parser import HTMLParser
from pathlib import Path
import shutil
import sys
import markdown

BASE = Path(__file__).resolve().parent
OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
if any(OUT.iterdir()):
    raise SystemExit("choose an empty output directory")
REPO = "https://github.com/billerickson/Kern"
# ID, slug, group, title, abstract, related records.
records = [
    ("11", "tap", "Article", "What happens when you tap Sign?",
     "Follow 120 bytes from the SD card to a mined transaction, including a failed save.", "start port replay order"),
    ("12", "order", "Article", "Do the small signatures have to go first?",
     "Explore six spends from one address and see when a one-time leaf gets used.", "compact identity tap queue"),
    ("01", "start", "Guide", "Sign a disposable test spend",
     "Move one request across the air gap and check the signed transaction.", "build replay port tap"),
    ("02", "build", "Guide", "Boot the 4.3-inch board",
     "Identify the silicon, verify the package and plan a return to stock.", "start forks queue"),
    ("03", "replay", "Test", "One byte changed the verdict",
     "Reproduce the simulator run and the two results from a private node.", "network port compact queue"),
    ("10", "compact", "Test", "Two compact spends, then stateless",
     "Use both one-time leaves on one U1 address and compare fees after exhaustion.", "identity replay order queue"),
    ("04", "port", "Design", "What belongs in a Kern port?",
     "Follow the 120-byte request through review, signature and export.", "identity network replay"),
    ("09", "identity", "Test", "Verification can outlive a signing rule",
     "Compare the legacy U0 example with R1 depth-one signing and recovery.", "port seed replay compact"),
    ("05", "network", "Research", "Two rules for one address format",
     "Compare Delving and HashCover, then reconstruct a spend from block 1100.", "replay port seed"),
    ("06", "seed", "Research", "Inside the SeedSigner prototype",
     "Trace the C port, the coordinator and a mismatch between fixture sets.", "port forks queue"),
    ("07", "forks", "Research", "What was already in Kern?",
     "Survey 190 branches and study the upstream SLH-DSA benchmark.", "seed build port"),
    ("08", "queue", "Open", "Questions for the next run",
     "Review the evidence, take a small task or report a hardware result.", "identity replay forks"),
]
by_slug = {r[1]: r for r in records}
logo = '''<svg width="34" height="34" viewBox="0 0 32 32" fill="none" stroke="currentColor" stroke-width="2.5" aria-hidden="true"><path d="M6 5v22M6 16h8l10-10M14 16l10 10"/><path stroke="#b64a26" d="M21 3h6v6h-6zM21 23h6v6h-6z"/></svg>'''
def page(slug, title, body):
    header = f"""<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{escape(title)} · Kern × SHRINCS</title>
<link rel="icon" href="data:,"><link rel="stylesheet" href="style.css"></head>
<body><header><div class="shell bar"><a class="brand" href="./">{logo}Kern × SHRINCS</a>
<nav><a href="./#records">Notebook</a><a href="queue.html">Open questions</a><a href="{REPO}">GitHub ↗</a></nav></div></header>"""
    footer = f"""<footer class="shell"><span>Independent research · 12 Dec 2026</span>
<a href="{REPO}/issues">Issue tracker ↗</a><a href="https://shrincs.review/">SHRINCS Review ↗</a></footer></body></html>"""
    (OUT / (slug + ".html")).write_text(header + body + footer)

def row(record):
    num, slug, group, title, desc, _ = record
    return f'''<a class="row" href="{slug}.html" data-group="{group}">
<span class="tag">{num} / {group}</span><span><strong>{title}</strong><small>{desc}</small></span>
<span class="arrow">↗</span></a>'''

def mixed_spends():
    path = BASE.parent / "stateful/regtest/results/mixed-first.json"
    spends = json.loads(path.read_text())["spends"]
    rows = []
    for i, (tx, leaf) in enumerate(zip(spends, [None, 1, None, 0, None, None], strict=True), 1):
        if tx["leaf"] != leaf:
            raise ValueError(f"Unexpected leaf in spend {i}")
        mode = "Stateless" if leaf is None else f"Compact · leaf {leaf}"
        amount, fee = tx["input_sats"], tx["fee"]
        before, after = escape(tx["before"]), escape(tx["after"])
        expanded = " open" if i == 1 else ""
        rows.append(f"""<details{expanded}>
<summary>{i} · {mode}<strong>{amount-fee:,} sats left</strong></summary>
<p>Counter {before} → {after}<br>
{amount:,} in − {fee:,} fee = {amount-fee:,} test sats out<br>
{tx['signature_bytes']:,} signature bytes · {tx['vsize']:,} vB</p></details>""")
    return '<div class="spends">' + "".join(rows) + '</div>'


search = {}
for num, slug, group, title, desc, links in records:
    source = (BASE / (slug + ".md")).read_text()
    md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "sane_lists"])
    html = md.convert(source)
    if slug == "order":
        marker = "<!-- mixed-spends -->"
        if html.count(marker) != 1:
            raise ValueError("Missing or duplicated spend sequence")
        html = html.replace(marker, mixed_spends())
    html = html.replace("<table>", '<div class="table"><table>').replace("</table>", "</table></div>")
    toc = "".join(f'<a href="#{t["id"]}">{t["name"]}</a>' for t in md.toc_tokens[0]["children"])
    related = "".join(row(by_slug[x]) for x in links.split())
    page(slug, title, f'''<main class="shell reading"><aside><a href="./#records">← All records</a>
<div class="toc">{toc}</div><a href="{REPO}/blob/master/lab/book/{slug}.md">View source ↗</a></aside>
<article><div class="tag">{num} / {group} &nbsp; · &nbsp; 12 December 2026</div>{html}
<section><h2>Connected records</h2>{related}</section></article></main>''')
    search[slug] = source.lower()

rows = "".join(row(r) for r in records)
options = "".join(f'<option>{x}</option>' for x in dict.fromkeys(r[2] for r in records))
page("index", "Research notebook", f'''<main class="shell">
<section class="hero"><div><p class="tag">ESP32-P4 &nbsp; / &nbsp; SHRINCSnet &nbsp; / &nbsp; Lab 0.2</p>
<h1>Signing with<br>SHRINCS on Kern<span>.</span></h1>
<p class="intro">Follow a test spend through an air-gapped signer, compare signature sizes and explore the evidence behind each decision.</p>
<div class="actions"><a class="primary" href="start.html">Try the signing flow →</a><a href="build.html">Get firmware ↓</a></div>
</div><div class="plate"><div class="platehead"><span>Test 03</span><span>Private regtest</span></div>
<h2>One bit flipped</h2>
<div class="bits" aria-label="Byte at offset 145, before and after">0001 100<span>0</span> &nbsp;→&nbsp; 0001 100<b>1</b></div>
<div class="result"><span>Original signature</span><strong>✓ Accepted</strong></div>
<div class="result"><span>Changed signature</span><strong>× Rejected</strong></div>
<a href="replay.html">Inspect the node results ↗</a></div></section>
<div class="status"><strong>Test coins only</strong><span>U1 firmware built for Waveshare 4.3 pre-v3. Hardware boot and live signet relay remain unverified.</span></div>
<section id="records"><div class="tools"><h2>Research notebook</h2><div class="filters">
<input type="search" aria-label="Search records" placeholder="Search records…" id="query"><select aria-label="Filter by type" id="group"><option value="">All types</option>{options}</select></div></div>
<div id="list">{rows}</div><p hidden id="empty" role="status">No matching records. Try another word or clear the filter.</p></section>
</main><script src="search.js"></script>''')

(OUT / "search.js").write_text("const content = " + json.dumps(search) + ";\n" + (BASE / "filter.js").read_text())
for name in ("branches.json", "style.css"):
    shutil.copyfile(BASE / name, OUT / name)
(OUT / "screens").mkdir()
for p in (BASE / "screens").glob("*.png"):
    shutil.copyfile(p, OUT / "screens" / p.name)
(OUT / ".nojekyll").touch()

class Links(HTMLParser):
    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        for key in ("href", "src"):
            link = attrs.get(key, "")
            if not link or link.startswith(("https://", "data:")):
                continue
            url, _, anchor = link.partition("#")
            dest = OUT / url if url else path
            if dest.is_dir():
                dest /= "index.html"
            if not dest.is_file() or (anchor and f'id="{anchor}"' not in dest.read_text()):
                raise ValueError(f"{path.name} broken link {link}")
for path in OUT.glob("*.html"):
    Links().feed(path.read_text())
print("Checked internal links and anchors for", len(records) + 1, "pages")
