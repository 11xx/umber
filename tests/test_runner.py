"""Test overlay driver discovery and phase diagnostics."""
import io
import json
import os
import subprocess
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest.mock import patch

from run import find_lavapipe_icd, overlay_phase


class RunnerTests(unittest.TestCase):
    def test_configured_lavapipe(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            drivers = root / "drivers"
            drivers.mkdir()
            (drivers / "a-invalid.json").write_text("{")
            (drivers / "b-other.json").write_text(json.dumps({"ICD": {"library_path": "libvulkan_other.so"}}))
            primary, legacy = drivers / "custom.json", root / "legacy.json"
            library = drivers / "libvulkan_lvp.so.1"
            library.touch()
            primary.write_text(json.dumps({"ICD": {"library_path": f"./{library.name}"}}))
            legacy.write_text(json.dumps({"ICD": {"library_path": "libvulkan_lvp.so"}}))
            self.assertEqual(find_lavapipe_icd({"VK_ICD_FILENAMES": str(legacy)}), (legacy, "libvulkan_lvp.so"))
            paths = os.pathsep.join((str(root / "absent.json"), str(drivers)))
            self.assertEqual(
                find_lavapipe_icd({"VK_DRIVER_FILES": paths, "VK_ICD_FILENAMES": str(legacy)}),
                (primary, str(library)),
            )

    def test_system_lavapipe_multilib(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            lib32 = root / "lib32"
            lib32.mkdir()
            (lib32 / "libvulkan_lvp.so").touch()
            i686 = root / "lvp_icd.i686.json"
            x86_64 = root / "lvp_icd.x86_64.json"
            generic = root / "lvp_icd.json"
            for manifest in (i686, x86_64):
                manifest.write_text(json.dumps({"ICD": {"library_path": "libvulkan_lvp.so"}}))

            with (
                patch("run.SYSTEM_ICD_DIRS", (root,)),
                patch("platform.machine", return_value="x86_64"),
                patch("run.sys.maxsize", 2**63 - 1),
            ):
                self.assertEqual(find_lavapipe_icd({}), (x86_64, "libvulkan_lvp.so"))
                self.assertEqual(find_lavapipe_icd({"VK_DRIVER_FILES": str(i686)}), (i686, "libvulkan_lvp.so"))
                generic.write_text(json.dumps({"ICD": {"library_path": "libvulkan_lvp.so"}}))
                (root / "a-lib32.json").write_text(json.dumps({"ICD": {"library_path": "lib32/libvulkan_lvp.so"}}))
                (root / "b-arch32.json").write_text(json.dumps({"ICD": {
                    "library_path": "libvulkan_lvp.so", "library_arch": "32",
                }}))
                self.assertEqual(find_lavapipe_icd({}), (x86_64, "libvulkan_lvp.so"))
                x86_64.unlink()
                self.assertEqual(find_lavapipe_icd({}), (generic, "libvulkan_lvp.so"))

    def test_timeout_names_phase_and_keeps_diagnostics(self):
        timeout = subprocess.TimeoutExpired(["overlay"], 180, stderr=b"last diagnostic\n")
        stderr = io.StringIO()
        with patch("run.subprocess.run", side_effect=timeout), redirect_stderr(stderr), redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(SystemExit, "sanitized churn timed out after 180s"):
                overlay_phase("sanitized churn", ["overlay"], {}, 180, capture_validation=True)
        self.assertEqual(stderr.getvalue(), "last diagnostic\n")


if __name__ == "__main__":
    unittest.main()
