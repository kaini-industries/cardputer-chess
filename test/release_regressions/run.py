#!/usr/bin/env python3
"""Offline release regressions. No network, publishing, or PlatformIO needed."""

from configparser import ConfigParser
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / ".github/scripts"))
import promote_release as release

CONFIG = ConfigParser(interpolation=None)
CONFIG.read(ROOT / "platformio.ini")
VERSION = CONFIG["env:cardputer-adv"]["custom_firmware_version"]
TAG = f"v{VERSION}"
COMMIT = "12345678" * 5
BASE = f"cardputer-chess-{VERSION}"
LAUNCHER = f"{BASE}-m5launcher.bin"
WORKFLOW = (ROOT / ".github/workflows/release.yml").read_text()


def sha(data):
    return hashlib.sha256(data).hexdigest()


class PackagingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.packaging = runpy.run_path(str(ROOT / "post_build.py"),
                                       init_globals={"Import": Mock(), "env": Mock()})

    def test_version_and_installation_agree(self):
        installation = (ROOT / "README.md").read_text().split("## Installation", 1)[1]
        artifacts = installation.split("### Release Artifacts", 1)[1]
        versions = re.findall(r"cardputer-chess-([0-9]+\.[0-9]+\.[0-9]+)", artifacts)
        self.assertEqual(set(versions), {VERSION})
        self.assertIn(f"{BASE}-m5-burner.bin", artifacts)
        self.assertIn(LAUNCHER, artifacts)
        launcher = installation.partition("### M5Launcher\n")[2].partition("\n### ")[0]
        self.assertIn(LAUNCHER, launcher)
        self.assertIn(LAUNCHER, (ROOT / f"docs/releases/{TAG}.md").read_text())
        procedure = "M5LAUNCHER_HARDWARE_TEST.md"
        self.assertIn(procedure, (ROOT / "docs/RELEASE_CHECKLIST.md").read_text())
        self.assertIn(LAUNCHER, (ROOT / "docs" / procedure).read_text())

    def test_m5burner_listing_matches_release_notes(self):
        readme = (ROOT / "README.md").read_text()
        catalog = readme.partition("### M5Burner\n")[2].partition("\n### ")[0]
        listing = "https://burner.m5stack.com/?firmware=1897200000000000935&source=explore"
        self.assertIn(f"]({listing})", catalog)
        # The verified M5Burner listing can lag behind the current build.
        verified = re.search(r"/download/v(\d+\.\d+\.\d+)/cardputer-chess-\1-m5-burner\.bin", catalog)
        self.assertIsNotNone(verified)
        catalog_tag = f"v{verified.group(1)}"
        self.assertIn(f"**{catalog_tag}**", catalog)
        notes = (ROOT / f"docs/releases/{catalog_tag}.md").read_text()
        cover = "img/m5burner-queen.png"
        self.assertTrue((ROOT / cover).is_file())
        self.assertIn(f"]({cover})]({listing})", readme)
        self.assertIn(f"](../../{cover})]({listing})", notes)
        digest = re.search(r"Factory image SHA-256 `[0-9a-f]{64}`", catalog)
        self.assertIsNotNone(digest)
        self.assertIn(digest.group(0), notes)

    def test_build_output_is_ignored(self):
        alias = "bin/cardputer-adv/firmware.bin"
        self.assertIn("/" + alias, (ROOT / ".gitignore").read_text().splitlines())
        if (ROOT / ".git").exists():
            tracked = subprocess.check_output(["git", "ls-files", "--", alias], cwd=ROOT)
            self.assertFalse(tracked)

    def test_stale_application_rejected_before_alias_creation(self):
        verify = self.packaging["_check_application_version"]
        with tempfile.TemporaryDirectory() as folder:
            app = Path(folder) / "firmware.bin"
            app.write_bytes(b"image" + TAG.encode() + b"\0")
            verify(app, TAG)
            for content in [b"v0.0.0\0", TAG.encode() + b"0\0"]:
                app.write_bytes(content)
                with self.assertRaisesRegex(RuntimeError, "version label"):
                    verify(app, TAG)

    def test_launcher_is_the_app_in_staging_manifest_and_checksums(self):
        # Exercise the actual packager with tiny build outputs and a stand-in for esptool.
        def merge_images(command):
            output = command.index("-o") + 1
            with Path(command[output]).open("wb") as merged:
                for offset, component in zip(command[output + 1::2], command[output + 2::2]):
                    merged.seek(int(offset, 0))
                    merged.write(Path(component).read_bytes())

        with tempfile.TemporaryDirectory() as folder:
            project = Path(folder)
            build = project / "build"
            for name in ("partitions_8MB.csv", "src/chess_net_protocol.h"):
                (project / name).parent.mkdir(parents=True, exist_ok=True)
                (project / name).write_bytes((ROOT / name).read_bytes())
            for name in ("tools/partitions/boot_app0.bin", "esptool.py", "build/bootloader.bin",
                         "build/partitions.bin", "build/firmware.elf", "build/firmware.map"):
                (project / name).parent.mkdir(parents=True, exist_ok=True)
                (project / name).write_bytes(name.encode())
            application = b"app" + TAG.encode() + b"\0"
            (build / "firmware.bin").write_bytes(application)
            env = Mock()
            env.subst.side_effect = {"$PROJECT_DIR": folder, "$BUILD_DIR": str(build),
                                     "$PIOENV": "cardputer-adv", "$PYTHONEXE": sys.executable}.__getitem__
            env.GetProjectOption.side_effect = CONFIG["env:cardputer-adv"].get
            env.PioPlatform().get_package_dir.return_value = folder
            with (patch.object(subprocess, "check_call", merge_images),
                  patch.dict(os.environ, RELEASE_TAG=TAG), patch("builtins.print")):
                self.packaging["build_release_artifacts"](None, None, env)

            stage = project / "release" / BASE
            self.assertEqual((project / "firmware" / LAUNCHER).read_bytes(), application)
            with zipfile.ZipFile(stage / f"{BASE}-cardputer-advance-flash-bundle.zip") as bundle:
                self.assertIn(LAUNCHER, bundle.read("FLASHING.md").decode())
            manifest = json.loads((stage / "release-manifest.json").read_text())
            checksums = (stage / "SHA256SUMS").read_text().splitlines()
            for name in (f"{BASE}-app.bin", LAUNCHER, "firmware.bin"):
                self.assertEqual((stage / name).read_bytes(), application)
                self.assertIn({"file": name, "sizeBytes": len(application), "sha256": sha(application)},
                              manifest["releaseArtifacts"])
                self.assertIn(f"{sha(application)}  {name}", checksums)
            self.assertNotIn(LAUNCHER, [image["file"] for image in manifest["flash"]["images"]])

    def test_workflow_separates_promotion_from_build(self):
        build, promote = WORKFLOW.split("  attach-release-assets:")
        self.assertIn("if: github.event_name != 'workflow_dispatch' || inputs.release_channel == 'ci-only'", build)
        self.assertIn("GH_REPO: ${{ github.repository }}", promote)
        self.assertIn("actions: read", promote)
        self.assertIn("python3 .github/scripts/promote_release.py", promote)
        self.assertNotIn("needs: build", promote)
        self.assertNotIn("pio run", promote)


class PromotionTests(unittest.TestCase):
    def setUp(self):
        self.run_info = {"event": "push", "head_branch": "main", "head_sha": COMMIT,
                         "path": ".github/workflows/release.yml", "conclusion": "success"}
        self.tag_ref = {"type": "commit", "sha": COMMIT}
        self.manifest = {"firmware": {"version": VERSION, "tagCandidate": TAG,
                                      "gitCommit": COMMIT}}
        self.files = {
            "release-manifest.json": json.dumps(self.manifest).encode(),
            "firmware.bin": b"app", f"{BASE}-app.bin": b"app", LAUNCHER: b"app",
            f"{BASE}-m5-burner.bin": b"factory", f"{BASE}-debug.zip": b"debug",
            f"{BASE}-cardputer-advance-flash-bundle.zip": b"flash bundle",
        }
        self.signoff()
        self.existing = []
        self.created = []
        self.uploaded = {}
        self.published = False
        environment = patch.dict(os.environ, GH_REPO="example/project")
        environment.start()
        self.addCleanup(environment.stop)
        command = patch.object(release, "gh", self.gh)
        command.start()
        self.addCleanup(command.stop)

    def signoff(self):
        self.files["SHA256SUMS"] = "".join(
            f"{sha(content)}  {name}\n" for name, content in self.files.items()
            if name != "SHA256SUMS").encode()
        self.approved = sha(self.files["SHA256SUMS"])

    def gh(self, *args):
        if args[0] == "api":
            endpoint = args[1]
            self.assertTrue(endpoint.startswith("repos/example/project/"))
            if endpoint.endswith("/actions/runs/42"):
                return json.dumps(self.run_info)
            if endpoint.endswith("/git/ref/tags/" + TAG):
                return json.dumps({"object": self.tag_ref})
            if endpoint.endswith("/git/tags/tag-object"):
                return json.dumps({"object": {"type": "commit", "sha": COMMIT}})
            if endpoint.endswith("/releases?per_page=100"):
                self.assertEqual(args[2:], ("--paginate", "--slurp"))
                return json.dumps([[], self.existing])
        if args[:2] == ("run", "download"):
            self.assertEqual(args[2:6], ("42", "--name", f"{BASE}-cardputer-advance", "--dir"))
            stage = Path(args[6])
            self.assertFalse((stage / ".git").exists())
            for name, data in self.files.items():
                (stage / name).write_bytes(data)
        elif args[:3] == ("release", "create", TAG):
            self.assertIn("--verify-tag", args)
            self.created.append(args)
        elif args[:3] == ("release", "upload", TAG):
            self.uploaded.update({Path(arg).name: Path(arg).read_bytes() for arg in args[3:]})
        elif args[:3] == ("release", "edit", TAG):
            self.assertIn("--draft=false", args)
            self.assertIn("--prerelease", args)
            self.assertEqual(self.uploaded, self.files)
            self.published = True
        else:
            self.fail(f"unexpected gh call: {args}")

    def promote(self, channel="draft"):
        release.promote(TAG, channel, "42", self.approved)

    def reject(self):
        with self.assertRaises(ValueError):
            self.promote()
        self.assertEqual((self.created, self.uploaded), ([], {}))

    def test_new_draft_gets_the_exact_approved_files(self):
        self.promote()
        self.assertIn("--draft", self.created[0])
        self.assertFalse(self.published)
        self.assertEqual(self.uploaded, self.files)

    def test_prerelease_with_annotated_tag(self):
        self.tag_ref = {"type": "tag", "sha": "tag-object"}
        self.promote("prerelease")
        self.assertIn("--draft", self.created[0])
        self.assertIn("--prerelease", self.created[0])
        self.assertTrue(self.published)
        self.assertEqual(self.uploaded, self.files)

    def test_failed_preview_upload_stays_private_and_resumes(self):
        def fail_upload(*args):
            if args[:2] == ("release", "upload"):
                raise RuntimeError("upload interrupted")
            return self.gh(*args)

        with patch.object(release, "gh", fail_upload), self.assertRaisesRegex(RuntimeError, "interrupted"):
            self.promote("prerelease")
        self.assertIn("--draft", self.created[0])
        self.assertFalse(self.published)
        self.existing = [{"tag_name": TAG, "draft": True, "prerelease": True, "assets": []}]
        self.promote("prerelease")
        self.assertEqual(len(self.created), 1)
        self.assertTrue(self.published)

    def test_public_preview_is_never_modified(self):
        self.existing = [{"tag_name": TAG, "draft": False, "prerelease": True, "assets": []}]
        with self.assertRaisesRegex(ValueError, "published prerelease"):
            self.promote("prerelease")
        self.assertFalse(self.uploaded or self.published)

    def test_existing_draft_resumes_only_matching_partial_upload(self):
        self.existing = [{"tag_name": TAG, "draft": True, "prerelease": False,
                          "assets": [{"name": "firmware.bin", "digest": "sha256:" + sha(b"app")}]}]
        self.promote()
        self.assertFalse(self.created)
        self.assertEqual(self.uploaded, {k: v for k, v in self.files.items() if k != "firmware.bin"})

    def test_existing_release_or_conflicting_upload_is_untouched(self):
        existing = {"tag_name": TAG, "draft": False, "prerelease": False, "assets": []}
        self.existing = [existing]
        self.reject()
        existing.update(draft=True, assets=[{"name": "firmware.bin", "digest": "sha256:old"}])
        self.reject()

    def test_wrong_run_or_moved_tag(self):
        for key, invalid in [("head_sha", "old"), ("event", "pull_request"),
                             ("head_branch", "other"), ("path", "other.yml"),
                             ("conclusion", "failure")]:
            with self.subTest(key=key), patch.dict(self.run_info, {key: invalid}):
                self.reject()

    def test_bad_commit_or_version_even_with_consistent_checksums(self):
        for field in ("gitCommit", "version", "tagCandidate"):
            with self.subTest(field=field), patch.dict(self.manifest["firmware"], {field: "old"}):
                self.files["release-manifest.json"] = json.dumps(self.manifest).encode()
                self.signoff()
                self.reject()

    def test_changed_image_and_replaced_checksums(self):
        self.files[f"{BASE}-app.bin"] = b"changed"
        self.reject()
        self.files["firmware.bin"] = b"changed"
        approved = self.approved
        self.signoff()
        self.approved = approved
        self.reject()

    def test_incomplete_inventory_and_alias_mismatch(self):
        for alias in ("firmware.bin", LAUNCHER):
            with self.subTest(alias=alias), patch.dict(self.files, {alias: b"stale"}):
                self.signoff()
                self.reject()
                del self.files[alias]
                self.signoff()
                self.reject()


if __name__ == "__main__":
    unittest.main(verbosity=2)
