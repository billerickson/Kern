# Publishing the research notebook

Run `uv run --no-project --with markdown==3.9 lab/book/site.py /path/to/new-output` from the repository. The generator checks internal links and anchors. Add records to the registry in site.py with a stable ID and related records. Keep findings dated, label host and device evidence, and link the issue, change, pinned sources and next falsifiable check.

Preview with a local static server. Review the generated diff in a separate gh-pages worktree. Publish only the generated files to the fork's gh-pages branch, keeping .nojekyll. Verify the GitHub Pages build commit and compare normal public URLs to the generated output. Test filtering, navigation and both narrow and wide screens. Keep the inherited upstream deployment workflow off this site.
