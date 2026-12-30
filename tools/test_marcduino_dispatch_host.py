#!/usr/bin/env python3
"""Host-compiled regression test for Marcduino command dispatch.

Builds tools/host/marcduino_dispatch_harness.cpp against ReelTwo's real
core/Animation.h and core/Marcduino.h from .pio/libdeps (run `make build`
first) and the firmware's real IngressAnimationPlayer class and
drainMarcduinoCommandQueue() body, then runs it.

Guards queued dispatch against: a handler reading its Marcduino::getCommand()
arguments after the drain buffer is gone; a burst where only the last command
runs; and a DM:* dome sequence requested earlier in a burst starting after (and
overriding) a later command such as :SE00.

Also builds tools/host/panel_burst_harness.cpp, which runs the real panel handlers
through ReelTwo's real servo sequencer and PCA9685 driver and checks the pulses sent
when several panel commands share a loop pass.
"""

from __future__ import annotations

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
REELTWO_SRC = ROOT / ".pio" / "libdeps" / "astropixelsplus" / "Reeltwo" / "src"
SHIM = ROOT / "tools" / "host" / "reeltwo_shim"
HARNESS = ROOT / "tools" / "host" / "marcduino_dispatch_harness.cpp"
PANEL_HARNESS = ROOT / "tools" / "host" / "panel_burst_harness.cpp"
# Copied next to the harness: their quoted includes would otherwise pick up the
# real ReelTwo.h beside them instead of the shim.
SERVO_HEADERS = ["ServoSequencer.h", "ServoDispatch.h", "ServoDispatchPCA9685.h", "ServoEasing.h"]


def extract(text: str, start: str, end: str) -> str:
    start_index = text.find(start)
    if start_index == -1:
        raise AssertionError(f"missing block start {start!r}")
    end_index = text.find(end, start_index)
    if end_index == -1:
        raise AssertionError(f"missing block end {end!r}")
    return text[start_index : end_index + len(end)]


class MarcduinoDispatchHostTest(unittest.TestCase):
    def setUp(self) -> None:
        self.assertTrue(
            (REELTWO_SRC / "core" / "Marcduino.h").is_file(),
            f"ReelTwo sources not found at {REELTWO_SRC}; run `make build` first",
        )
        self.ino = (ROOT / "AstroPixelsPlus.ino").read_text(encoding="utf-8")
        ingress = (ROOT / "MarcduinoIngress.h").read_text(encoding="utf-8")
        self.dispatch_code = {
            "firmware_player_class.inc": extract(
                self.ino, "class IngressAnimationPlayer : public AnimationPlayer", "\n};\n"
            ),
            "firmware_drain.inc": extract(ingress, "static void drainMarcduinoCommandQueue()\n{", "\n}\n"),
            "firmware_dome_dispatch.inc": extract(
                self.ino, "static void dispatchPendingDomeAnimation()\n{", "\n}\n"
            ),
        }

    def build_and_run(self, harness: Path, files: dict[str, str]) -> None:
        compiler = shutil.which("g++") or shutil.which("c++")
        self.assertIsNotNone(compiler, "no host C++ compiler (g++/c++) on PATH")

        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            for name, text in files.items():
                (tmp_path / name).write_text(text, encoding="utf-8")
            binary = tmp_path / "harness"
            build = subprocess.run(
                [
                    compiler,
                    "-std=gnu++11",
                    "-O0",
                    "-w",
                    f"-I{tmp_path}",
                    f"-I{SHIM}",
                    f"-I{REELTWO_SRC}",
                    str(harness),
                    "-o",
                    str(binary),
                ],
                capture_output=True,
                text=True,
            )
            self.assertEqual(build.returncode, 0, f"harness build failed:\n{build.stderr}")
            run = subprocess.run(
                [str(binary)], capture_output=True, text=True, errors="backslashreplace"
            )
            self.assertEqual(run.returncode, 0, f"{harness.name} failed:\n{run.stdout}{run.stderr}")

    def test_queued_and_legacy_dispatch(self) -> None:
        self.build_and_run(HARNESS, self.dispatch_code)

    def test_panel_bursts_reach_the_servos(self) -> None:
        sequences = (ROOT / "MarcduinoSequence.h").read_text(encoding="utf-8")
        files = {
            **self.dispatch_code,
            **{name: (REELTWO_SRC / name).read_text(encoding="utf-8") for name in SERVO_HEADERS},
            "MarcduinoPanel.h": (ROOT / "MarcduinoPanel.h").read_text(encoding="utf-8"),
            "firmware_servo_table.inc": extract(self.ino, "#define SMALL_PANEL 0x0001", "\n};\n"),
            "firmware_panel_release.inc": extract(
                self.ino, "static uint32_t sPanelReleaseAtMs ", "cancelPanelRelease(uint32_t mask = ALL_DOME_PANELS_MASK);\n"
            )
            + extract(self.ino, "static void schedulePanelRelease(uint32_t mask, uint32_t delayMs)\n{", "\n}\n")
            + extract(self.ino, "static void cancelPanelRelease(uint32_t mask)\n{", "\n}\n"),
            "firmware_numberparams.inc": extract(self.ino, "int32_t strtol(const char *cmd, const char **endptr)", "\n}\n")
            + extract(self.ino, "bool numberparams(", "\n}\n"),
            "firmware_panel_sequences.inc": extract(sequences, "MARCDUINO_ACTION(ScreamPanelSequence, :SE51,", "\n}))\n")
            + extract(sequences, "MARCDUINO_ACTION(WavePanelSequence, :SE52,", "\n}))\n"),
            "binary.h": "".join(f"#define B{n:08b} {n}\n" for n in range(256)),
        }
        self.build_and_run(PANEL_HARNESS, files)


if __name__ == "__main__":
    unittest.main()
