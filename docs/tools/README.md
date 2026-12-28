# Manual build tools

They make the PDF files in [`docs/pdf/`](../pdf/) from the Markdown manuals in
[`docs/manuals/`](../manuals/README.md), and the wiki pages and Word files that
are published on nexus2. The Markdown is the master: never edit a result.

**Whenever a manual changes, make the PDFs again and commit them in the same
pull request** (John, 2026-12-28). The rest of the rule is in `AGENTS.md`,
"Manuals and PDFs".

## Requirements

Python 3, pandoc, `pip install weasyprint python-docx`, and the fonts DejaVu and
Inter (Debian and Ubuntu: `fonts-dejavu fonts-inter`). `build_pdfs.py` stops if a
font is missing.

## Building

From the top of the repository:

```sh
python3 docs/tools/build_pdfs.py docs/manuals docs/pdf     # the PDFs, about 20 seconds
git status --short docs/pdf                                # only the changed manuals
```

The same text gives the same file, so git shows only the manuals that changed.
Another WeasyPrint version can change every file; the present ones are made with
WeasyPrint 70.0. Look at the changed pages before you commit.

For nexus2 also:

```sh
python3 docs/tools/build_wiki.py docs/manuals OUTDIR/wiki       # flat pages for a wiki
python3 docs/tools/build_pdfs.py docs/manuals OUTDIR/docx docx  # Word files
```

A new manual needs a line in `MAN` of both scripts and in
`docs/manuals/README.md`. A new `release-1.NN-bulletin.md` is found by itself, but
it needs its two lines in that README.

## Quick start guides

They belong to the board packages in
[TurboDOS_Z80](https://github.com/TurboDOS/TurboDOS_Z80), whose
`package/mkpackage.py` uses `build_pdfs.py` from here:

```sh
DOCTOOLS=.../TurboDOS86/docs/tools package/mkpackage.py --guide Min-Ez
```

## Publishing on nexus2

`/home/jrl/turbodos_docs` has `markdown/` (a copy of `docs/manuals/`), `pdf/` (the
PDFs and the quick start guides), `wiki/`, `docx/` and `tools/` (a copy of this
folder, beside the older scripts that converted the WordStar files). After the
merge, copy the changed files there from the default branch. pandoc and WeasyPrint
are not installed on nexus2, so build them elsewhere.
