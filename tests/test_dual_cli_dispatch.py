"""Test launcher dispatch without requiring bootstrapped compiler binaries."""
import importlib.machinery
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

loader = importlib.machinery.SourceFileLoader("se_launcher", str(Path(__file__).resolve().parents[1] / "tools/se"))
spec = importlib.util.spec_from_loader(loader.name, loader)
launcher = importlib.util.module_from_spec(spec)
loader.exec_module(launcher)


class DispatchTests(unittest.TestCase):
    def test_dispatch(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "main.se"
            source.write_text('say "hello"\n')
            for command in ("run", "check", "build"):
                for prefix, expected in (("", "SE self-host"), ("s", "SE self-host"), ("c", "CMake SE")):
                    with self.subTest(command=prefix + command), patch.dict(os.environ, {}, clear=True), patch.object(launcher, "select_binary", side_effect=ValueError("sentinel")) as select:
                        with self.assertRaises(SystemExit):
                            launcher.run([prefix + command, str(source)])
                        self.assertEqual(select.call_args.args[2], expected)

    def test_explicit_backend(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "main.se"
            source.touch()
            with patch.object(launcher, "select_binary", return_value=Path("/fake/se")), patch.object(subprocess, "run", return_value=subprocess.CompletedProcess([], 7)) as execute:
                self.assertEqual(launcher.run(["--backend", "cmake", "run", str(source)]), 7)
                self.assertEqual(execute.call_args.args[0], ["/fake/se", "run", str(source)])
            with self.assertRaises(SystemExit):
                launcher.run(["--backend", "se", "crun", str(source)])
            with self.assertRaises(SystemExit):
                launcher.run(["--backend", "cmake", "srun", str(source)])


if __name__ == "__main__":
    unittest.main()
