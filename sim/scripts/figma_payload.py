#!/usr/bin/env python3
"""Build a use_figma script for one Figma build task.

    python3 scripts/figma_payload.py TASK [--theme acs]

Writes out/figma/TASK.js: `const LOCK` (Figma ids from figma.lock.json),
`const TREE` (the simulator's tree dumps in out/tree/), scripts/figma/lib.js,
then scripts/figma/TASK.js. Claude Code sends that file with use_figma.
"""
import json
import os
import sys

SIM = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOCK = os.path.join(SIM, "figma.lock.json")
TREE = os.path.join(SIM, "out", "tree")
OUT = os.path.join(SIM, "out", "figma")


def regions(dump):
    """Split a screen dump into the regions every screen has (see initalizeOneScreen)."""
    kids = dump["screen"].get("children", [])
    return {"theme": dump["theme"], "nav": kids[1], "statusBar": kids[2], "main": kids[3], "overlays": kids[4:]}


def squeeze(js):
    """Drop comment lines and indentation: use_figma takes at most 50000 characters."""
    keep = (l.strip() for l in js.splitlines())
    return "\n".join(l for l in keep if l and not l.startswith("//"))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    task = sys.argv[1]
    lock = json.load(open(LOCK))
    body = open(os.path.join(SIM, "scripts", "figma", task + ".js")).read()
    # The task's first line names the dumps it reads: "// trees: home mining".
    first = body.splitlines()[0]
    names = first.split(":", 1)[1].split() if first.startswith("// trees:") else []
    tree = {n: regions(json.load(open(os.path.join(TREE, n + ".json")))) for n in names}
    lib = open(os.path.join(SIM, "scripts", "figma", "lib.js")).read()
    lib, body = squeeze(lib), squeeze(body)
    js = "const LOCK = %s;\nconst TREE = %s;\n%s\n// ---- task: %s ----\n%s" % (
        json.dumps(lock, separators=(",", ":")), json.dumps(tree, separators=(",", ":"), ensure_ascii=False), lib, task, body)
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, task + ".js")
    open(path, "w").write(js)
    print("%s (%d chars)" % (path, len(js)))
    if len(js) > 50000:
        sys.exit("figma_payload.py: over the 50000-character use_figma limit")


if __name__ == "__main__":
    main()
