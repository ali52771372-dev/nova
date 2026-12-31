"""Tests for the caspian tool. Run:  python3 -m unittest discover -s sdk/tests"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

SDK = Path(__file__).resolve().parents[1]
CLI = [sys.executable, str(SDK / "cli/caspian")]


class CliTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix="caspian-test-"))
        self.env = dict(os.environ,
                        CASPIAN_SDK=str(SDK), XDG_DATA_HOME=str(self.root / "data"),
                        XDG_CONFIG_HOME=str(self.root / "config"),
                        CASPIAN_SYSTEM_TRUSTED=str(self.root / "system-trusted"))
        self.work = self.root / "work"
        self.work.mkdir()

    def tearDown(self):
        shutil.rmtree(self.root, ignore_errors=True)

    def run_cli(self, *args, ok=True):
        r = subprocess.run(CLI + list(args), env=self.env, capture_output=True, text=True,
                           cwd=self.work)
        if ok:
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        else:
            self.assertNotEqual(r.returncode, 0, r.stdout + r.stderr)
        return r

    def app(self, name="demo", extra=None):
        folder = self.work / name
        (folder / "ui").mkdir(parents=True)
        manifest = {"id": name, "name": name, "version": "1.0", "permissions": []}
        manifest.update(extra or {})
        (folder / "app.json").write_text(json.dumps(manifest))
        (folder / "ui/main.qml").write_text("import QtQuick\nimport Caspian\nCaspianApp {}\n")
        (folder / "icon.png").write_bytes(b"x")
        return folder

    def keys(self, name):
        self.run_cli("keygen", name)
        return self.env["XDG_CONFIG_HOME"] + "/caspian/keys/%s.pub.pem" % name

    def test_samples_pass_check(self):
        for sample in ("hello", "todo", "paddle", "cpu-temp", "cpp-backend", "db-demo"):
            r = self.run_cli("check", str(SDK / "examples" / sample))
            self.assertNotIn("error", r.stdout, sample)

    def test_newer_api_level_is_refused(self):
        folder = self.app(extra={"apiLevel": 99})
        r = self.run_cli("check", str(folder), ok=False)
        self.assertIn("API", r.stdout)

    def test_bad_budget_is_refused(self):
        folder = self.app(extra={"budget": {"ram_mb": "lots"}})
        r = self.run_cli("check", str(folder), ok=False)
        self.assertIn("budget.ram_mb", r.stdout)

    def test_large_budget_is_a_warning_not_an_error(self):
        folder = self.app(extra={"budget": {"ram_mb": 300}})
        r = self.run_cli("check", str(folder))
        self.assertIn("warn", r.stdout)
        self.assertIn("guideline", r.stdout)

    def test_game_sprite_is_in_the_sdk(self):
        qmldir = (SDK / "qml/Caspian/qmldir").read_text(encoding="utf-8")
        self.assertIn("GameSprite 1.0 GameSprite.qml", qmldir)
        self.assertTrue((SDK / "qml/Caspian/GameSprite.qml").is_file())

    def test_missing_permission_is_an_error(self):
        folder = self.app()
        (folder / "ui/main.qml").write_text("import Caspian\nCaspianApp { Component.onCompleted: Notify.show('a') }\n")
        r = self.run_cli("check", str(folder), ok=False)
        self.assertIn("notifications", r.stdout)

    def test_unsigned_needs_flag_and_installs_with_it(self):
        pkg = self.work / "demo.capp"
        self.run_cli("pack", str(self.app()), "-o", str(pkg))
        self.run_cli("install", str(pkg), ok=False)
        r = self.run_cli("install", str(pkg), "--allow-unsigned")
        self.assertIn("not signed", r.stdout)

    def test_signed_by_trusted_publisher(self):
        pub = self.keys("acme")
        self.run_cli("trust", "acme", pub)
        pkg = self.work / "signed.capp"
        self.run_cli("pack", str(self.app("signed")), "-o", str(pkg), "--key", "acme")
        info = json.loads(self.run_cli("info", str(pkg), "--json").stdout)
        self.assertEqual((info["signature"], info["publisher"]), ("trusted", "acme"))
        r = self.run_cli("install", str(pkg))
        self.assertIn("trusted publisher acme", r.stdout)

    def test_unknown_publisher_is_flagged(self):
        self.keys("stranger")
        pkg = self.work / "stranger.capp"
        self.run_cli("pack", str(self.app("stranger-app")), "-o", str(pkg), "--key", "stranger")
        info = json.loads(self.run_cli("info", str(pkg), "--json").stdout)
        self.assertEqual(info["signature"], "unknown")
        self.run_cli("install", str(pkg), ok=False)

    def test_changed_file_is_invalid(self):
        pub = self.keys("acme")
        self.run_cli("trust", "acme", pub)
        pkg = self.work / "tamper.capp"
        self.run_cli("pack", str(self.app("tamper-app")), "-o", str(pkg), "--key", "acme")
        tampered = self.work / "tampered.capp"
        with zipfile.ZipFile(pkg) as src, zipfile.ZipFile(tampered, "w") as dst:
            for item in src.infolist():
                data = src.read(item.filename)
                if item.filename == "app.json":
                    data = data.replace(b"tamper-app", b"evil-app")
                dst.writestr(item.filename, data)
        info = json.loads(self.run_cli("info", str(tampered), "--json").stdout)
        self.assertEqual(info["signature"], "invalid")
        self.run_cli("install", str(tampered), "--allow-unsigned", ok=False)

    def test_forged_signature_is_invalid(self):
        pub = self.keys("acme")
        self.run_cli("trust", "acme", pub)
        self.keys("mallory")                       # a different key, signing as acme
        pkg = self.work / "forge.capp"
        self.run_cli("pack", str(self.app("forge-app")), "-o", str(pkg), "--key", "mallory")
        forged = self.work / "forged.capp"
        with zipfile.ZipFile(pkg) as src, zipfile.ZipFile(forged, "w") as dst:
            for item in src.infolist():
                data = src.read(item.filename)
                if item.filename == "SIGNATURE":
                    s = json.loads(data)
                    s["publisher"] = "acme"
                    data = json.dumps(s).encode()
                dst.writestr(item.filename, data)
        info = json.loads(self.run_cli("info", str(forged), "--json").stdout)
        self.assertEqual(info["signature"], "invalid")

    def test_path_traversal_name_in_signature_is_invalid(self):
        pkg = self.work / "pack.capp"
        self.run_cli("pack", str(self.app("pack-app")), "-o", str(pkg))
        bad = self.work / "bad.capp"
        with zipfile.ZipFile(bad, "w") as dst:
            dst.writestr("app.json", '{"id":"pp"}')
            dst.writestr("ui/main.qml", "x")
            dst.writestr("SIGNATURE", json.dumps({"publisher": "../../etc", "manifest": "",
                                                  "signature": "AAAA"}))
        info = json.loads(self.run_cli("info", str(bad), "--json").stdout)
        self.assertEqual(info["signature"], "invalid")

    def test_keygen_refuses_overwrite(self):
        self.keys("once")
        self.run_cli("keygen", "once", ok=False)

    def test_doctor_runs(self):
        r = self.run_cli("doctor", ok=False)            # no caspian-run on this PATH
        self.assertIn("python3", r.stdout)
        self.assertIn("signing keys", r.stdout)

    def test_version(self):
        self.assertIn("API level 1", self.run_cli("--version").stdout)


if __name__ == "__main__":
    unittest.main()
