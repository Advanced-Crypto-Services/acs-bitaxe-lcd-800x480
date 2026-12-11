#!/usr/bin/env python3
"""Track whether the Figma file "ACS Bitaxe V2" still matches the code.

    python3 scripts/figma_sync.py --check    exit 1 if Figma needs a re-sync
    python3 scripts/figma_sync.py --accept   record the current inputs as synced

The Figma build reads three inputs: the theme tokens in main/UIThemes.cpp, the
LVGL tree dumps in out/tree/ (make figma-tree), and the builder scripts in
scripts/figma/. figma.lock.json stores a hash of each input from the last sync,
next to the Figma ids. If an input changes, the Figma file is out of date.
"""
import hashlib
import json
import os
import sys

SIM = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(SIM, "scripts"))
import design_system  # noqa: E402  (parse_themes reads main/UIThemes.cpp)

LOCK = os.path.join(SIM, "figma.lock.json")
TREE = os.path.join(SIM, "out", "tree")
BUILDER = os.path.join(SIM, "scripts", "figma")
STATES = ["home", "mining", "activity", "bitcoin", "settings", "overheat", "block-found", "slots", "slots-jackpot"]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inputs():
    out = {"themes": digest(json.dumps(design_system.parse_themes(), sort_keys=True).encode())}
    for s in STATES:
        path = os.path.join(TREE, s + ".json")
        if not os.path.exists(path):
            sys.exit("figma_sync.py: %s is missing; run make figma-tree" % path)
        out["tree/" + s] = digest(open(path, "rb").read())
    for f in sorted(os.listdir(BUILDER)):
        if f.endswith(".js"):
            out["builder/" + f] = digest(open(os.path.join(BUILDER, f), "rb").read())
    return out


def main():
    lock = json.load(open(LOCK))
    now = inputs()
    if "--accept" in sys.argv:
        lock["inputs"] = now
        with open(LOCK, "w") as f:
            json.dump(lock, f, indent=1)
            f.write("\n")
        print("[figma] lock updated: %s (commit it)" % LOCK)
        return
    old = lock.get("inputs", {})
    changed = sorted(k for k in set(now) | set(old) if now.get(k) != old.get(k))
    if changed:
        print("[figma] OUT OF DATE: %d inputs changed since the last Figma sync:" % len(changed))
        for k in changed:
            print("  " + k)
        print("Update the Figma file (see 'Figma file' in sim/README.md), then run make figma-accept.")
        sys.exit(1)
    print("[figma] in sync with %s" % lock.get("url", "the Figma file"))


if __name__ == "__main__":
    main()
