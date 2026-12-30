"""Attach one approved main build to an existing tag, without rebuilding it."""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


def gh(*args):
    # GH_REPO is explicit in the workflow. The artifact directory has no checkout.
    return subprocess.check_output(["gh", *args], text=True)


def api(path, *flags):
    return json.loads(gh("api", f"repos/{os.environ['GH_REPO']}/{path}", *flags))


def check_origin(run_id, tag):
    run = api(f"actions/runs/{run_id}")
    if (run["path"] != ".github/workflows/release.yml" or run["event"] != "push"
            or run["head_branch"] != "main" or run["conclusion"] != "success"):
        raise ValueError("The candidate must be a successful main push of release.yml")

    ref = api(f"git/ref/tags/{tag}")["object"]
    # Resolve annotated tags as well as lightweight tags.
    while ref["type"] == "tag":
        ref = api(f"git/tags/{ref['sha']}")["object"]
    if ref["type"] != "commit" or ref["sha"] != run["head_sha"]:
        raise ValueError("The tag must point to the approved build commit")
    return run["head_sha"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_assets(stage, tag, commit, approved):
    # SHA256SUMS is the only file outside its own inventory. Bind it to the
    # independent digest recorded at hardware approval before trusting any entry.
    checksums = stage / "SHA256SUMS"
    if digest(checksums) != approved:
        raise ValueError("SHA256SUMS differs from the approved candidate")

    base = "cardputer-chess-" + tag[1:]
    aliases = ("firmware.bin", f"{base}-m5launcher.bin")
    required = {
        "release-manifest.json", *aliases, f"{base}-app.bin",
        f"{base}-m5-burner.bin", f"{base}-debug.zip",
        f"{base}-cardputer-advance-flash-bundle.zip",
    }
    if {p.name for p in stage.iterdir()} != required | {"SHA256SUMS"}:
        raise ValueError("Downloaded files differ from the release inventory")
    hashes = {"SHA256SUMS": approved}
    for line in checksums.read_text().splitlines():
        expected, name = line.split()
        if name not in required or name in hashes or digest(stage / name) != expected:
            raise ValueError(f"Invalid or changed candidate file: {name}")
        hashes[name] = expected
    if set(hashes) != required | {"SHA256SUMS"}:
        raise ValueError("Incomplete SHA256SUMS inventory")
    for alias in aliases:
        if hashes[alias] != hashes[f"{base}-app.bin"]:
            raise ValueError(f"Inconsistent {alias} compatibility alias")
    firmware = json.loads((stage / "release-manifest.json").read_text())["firmware"]
    if (firmware["gitCommit"] != commit or firmware["tagCandidate"] != tag
            or firmware["version"] != tag[1:]):
        raise ValueError("Manifest does not match the approved commit and tag")
    return hashes


def attach(stage, tag, channel, hashes):
    # The releases-by-tag endpoint omits drafts. Listing releases with write
    # access includes drafts and a failed lookup must never imply creation.
    pages = api("releases?per_page=100", "--paginate", "--slurp")
    matches = [r for page in pages for r in page if r["tag_name"] == tag]
    pending = dict(hashes)
    preview = channel == "prerelease"
    if matches:
        release = matches[0]
        if len(matches) != 1 or release["prerelease"] != preview or (
                not release["draft"] and not preview):
            raise ValueError("Existing release does not match the requested channel")
        # A retry can finish a partial upload, but must never replace assets.
        for asset in release["assets"]:
            name = asset["name"]
            if name not in pending or asset.get("digest") != "sha256:" + pending[name]:
                raise ValueError(f"Existing asset differs from approved bytes: {name}")
            del pending[name]
        if not release["draft"]:
            if pending:
                raise ValueError("Cannot add missing files to a published prerelease")
            return
    else:
        # Keep both channels private until every file has uploaded. A failed
        # preview upload can then be retried against its own draft.
        flags = ["--draft", "--prerelease"] if preview else ["--draft"]
        gh("release", "create", tag, "--verify-tag", *flags, "--title", tag,
           "--notes", "Cardputer Advance firmware. Review hardware evidence before publishing.")
    if pending:
        gh("release", "upload", tag, *(str(stage / name) for name in sorted(pending)))
    if preview:
        gh("release", "edit", tag, "--verify-tag", "--prerelease", "--draft=false")


def promote(tag, channel, run_id, approved):
    if not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+", tag) or channel not in {"draft", "prerelease"}:
        raise ValueError("Select a vX.Y.Z tag and a non-final release channel")
    if not re.fullmatch(r"[1-9][0-9]*", run_id) or not re.fullmatch(r"[0-9a-f]{64}", approved):
        raise ValueError("Supply the approved candidate run ID and SHA-256 of SHA256SUMS")
    commit = check_origin(run_id, tag)
    with tempfile.TemporaryDirectory(prefix="candidate-") as directory:
        artifact = f"cardputer-chess-{tag[1:]}-cardputer-advance"
        gh("run", "download", run_id, "--name", artifact, "--dir", directory)
        stage = Path(directory)
        hashes = verify_assets(stage, tag, commit, approved)
        attach(stage, tag, channel, hashes)
    print(f"Verified {tag} {channel} from run {run_id}, commit {commit}")


if __name__ == "__main__":
    promote(os.environ["RELEASE_TAG"], os.environ["RELEASE_CHANNEL"],
            os.environ["CANDIDATE_RUN_ID"], os.environ["CANDIDATE_SHA256"])
