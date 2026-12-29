#!/usr/bin/env python3
"""Import ZIP-matched frozen Git trees into Luma_GPT; never execute source files."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

def git(*args, input=None):
    return subprocess.check_output(["git", *args], input=input)
def text(*args):
    return git(*args).decode("utf-8").strip()
def require(ok, message):
    if not ok:
        raise ValueError(message)
def inventory(tree):
    raw = git("ls-tree", "-r", "-l", "-z", tree)
    entries = []
    for row in raw.split(b"\0"):
        if not row:
            continue
        meta, path_b = row.split(b"\t", 1)
        mode, kind, sha, size = meta.decode("ascii").split()
        path = path_b.decode("utf-8")
        require(kind == "blob" and mode == "100644", f"unexpected tree entry: {path}")
        require(not any(c in path for c in "\t\r\n") and all(p not in ("", ".", "..") for p in path.split("/")), "unsafe path")
        content = git("cat-file", "blob", sha)
        require(len(content) == int(size), "blob length mismatch")
        require(hashlib.sha1(b"blob " + str(len(content)).encode("ascii") + b"\0" + content).hexdigest() == sha, "blob SHA1 mismatch")
        content.decode("utf-8")
        entries.append((path, mode, sha, int(size), hashlib.sha256(content).hexdigest()))
    require(len({e[0] for e in entries}) == len(entries), "duplicate path")
    digest = hashlib.sha256()
    for path, mode, sha, size, sha256 in sorted(entries):
        digest.update(f"{path}\t{mode}\t{sha}\t{size}\t{sha256}\n".encode("utf-8"))
    return {"files": len(entries), "bytes": sum(e[3] for e in entries), "content_manifest_sha256": digest.hexdigest()}
def verify(tree, snap):
    require(tree == snap["tree_sha1"], f"{snap['key']}: wrong tree")
    actual = inventory(tree)
    require(all(actual[k] == snap[k] for k in actual), f"{snap['key']}: manifest mismatch")
    return {"key": snap["key"], "tree_sha1": tree, **actual}
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--manifest", default="review/baseline/manifest.json")
    ap.add_argument("--verify-only", action="store_true")
    args = ap.parse_args()
    m = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
    require(m["baseline_id"] == "LB-2026-12-29-01", "wrong baseline")
    require(m["source_repository"] == "decopa-eng/Luma" and m["destination_repository"] == "decopa-eng/Luma_GPT", "wrong repository")
    require([s["key"] for s in m["snapshots"]] == ["dev","main","validation"], "wrong snapshots")
    for s in m["snapshots"]:
        require(s["destination"] == f"sources/{m['baseline_id']}/{s['key']}", "unsafe destination")
        for k, n in (("upstream_commit",40),("tree_sha1",40),("content_manifest_sha256",64),("archive_sha256",64)):
            require(len(s[k]) == n and all(c in "0123456789abcdef" for c in s[k]), f"bad {k}")
    results = []
    if args.verify_only:
        for s in m["snapshots"]:
            results.append(verify(text("rev-parse", "HEAD:" + s["destination"]), s))
    else:
        require(not git("status","--porcelain"), "workspace not clean")
        require(not git("ls-tree","HEAD",f"sources/{m['baseline_id']}"), "baseline already exists; verify-only instead")
        # All fetches are public, fixed commits, and checked before staging anything.
        for s in m["snapshots"]:
            subprocess.run(["git","fetch","--no-tags","--depth=1","https://github.com/decopa-eng/Luma.git",s["upstream_commit"]],check=True)
            results.append(verify(text("rev-parse",s["upstream_commit"]+"^{tree}"),s))
        for s in m["snapshots"]:
            git("read-tree", "--prefix="+s["destination"]+"/", s["tree_sha1"])
        staged = text("write-tree")
        for s in m["snapshots"]:
            require(text("rev-parse",staged+":"+s["destination"])==s["tree_sha1"],"staged subtree mismatch")
        # No source checkout or source script execution; git commit-tree preserves exact index.
        parent = text("rev-parse","HEAD")
        commit = text("commit-tree",staged,"-p",parent,"-m","Import three verified immutable LUMA source snapshots")
        git("update-ref","HEAD",commit,parent)
        print("IMPORT_COMMIT="+commit)
    print(json.dumps({"status":"PASS","baseline":m["baseline_id"],"snapshots":results,"source_executed":False},indent=2))

if __name__ == "__main__":
    main()
