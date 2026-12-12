#!/usr/bin/env python3
"""Organize the releases page: delete every g100-NN pre-release (they were all
--prerelease, all named the same, none ever Latest; the wall the player had to
guess from). Keeps any vX.Y.Z release the new CI makes. DRY_RUN=1 lists only.
The token comes from the environment (GITHUB_TOKEN), never from a file."""
import json, os, sys, urllib.request

TOKEN = os.environ.get("GITHUB_TOKEN", "")
if not TOKEN:
    sys.exit("GITHUB_TOKEN is not set: nothing to do (the token is never stored in the repo)")
REPO = "Kesurage/4u-native"
DRY = os.environ.get("DRY_RUN") == "1"

def gh(path, data=None, method="GET"):
    req = urllib.request.Request("https://api.github.com" + path,
        headers={"Authorization": "token " + TOKEN, "Accept": "application/vnd.github+json"},
        data=json.dumps(data).encode() if data else None, method=method)
    with urllib.request.urlopen(req) as r:
        return json.load(r) if r.status != 204 else {}

page, killed, kept = 1, 0, []
while True:
    rs = gh("/repos/%s/releases?per_page=100&page=%d" % (REPO, page))
    if not rs: break
    for r in rs:
        if r["tag_name"].startswith("g100-"):
            if DRY:
                print("would delete %-9s %s" % (r["tag_name"], r["name"]))
            else:
                try:
                    gh("/repos/%s/releases/%s" % (REPO, r["id"]), method="DELETE")
                    print("deleted  %-9s" % r["tag_name"])
                    killed += 1
                except Exception as e:
                    print("FAILED   %-9s %s" % (r["tag_name"], e))
        else:
            kept.append((r["tag_name"], r.get("draft"), r.get("prerelease")))
            print("kept     %-9s" % r["tag_name"])
    page += 1
print("--- deleted: %d | kept: %s" % (killed, kept))
