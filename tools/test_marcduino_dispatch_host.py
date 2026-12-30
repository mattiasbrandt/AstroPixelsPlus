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

tools/host/uart_ingress_harness.cpp covers serial line framing, a full command
queue, DM:* aliases, sleep/wake commands and a DFPlayer that stops answering.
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
UART_HARNESS = ROOT / "tools" / "host" / "uart_ingress_harness.cpp"
DFPLAYER_SRC = ROOT / ".pio" / "libdeps" / "astropixelsplus" / "DFRobotDFPlayerMini"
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
        self.numberparams = extract(
            self.ino, "int32_t strtol(const char *cmd, const char **endptr)", "\n}\n"
        ) + extract(self.ino, "bool numberparams(", "\n}\n")
        self.ingress = ingress = (ROOT / "MarcduinoIngress.h").read_text(encoding="utf-8")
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
                [str(binary)], capture_output=True, text=True, errors="backslashreplace", timeout=60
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
            "firmware_servo_move.inc": extract(self.ino, "static bool handleImmediateServoMoveCommand(", "\n}\n"),
            "firmware_stop.inc": extract(self.ino, "static void endDomeSequenceIfRunning()\n{", "\n}\n")
            + extract(self.ino, "static void stopActiveSequences()\n{", "\n}\n"),
            "firmware_panel_release.inc": extract(
                self.ino, "static uint32_t sPanelReleaseAtMs ", "cancelSlotRelease(uint32_t slots);\n"
            )
            + extract(self.ino, "static uint32_t servoSlotsInGroups(", "\n}\n")
            + extract(self.ino, "static void cancelSlotRelease(uint32_t slots)\n{", "\n}\n")
            + extract(self.ino, "static void schedulePanelRelease(uint32_t mask, uint32_t delayMs)\n{", "\n}\n")
            + extract(self.ino, "static void cancelPanelRelease(uint32_t mask)\n{", "\n}\n")
            + extract(self.ino, "static void releasePanelServos()\n{", "\n}\n"),
            "firmware_numberparams.inc": self.numberparams,
            "firmware_panel_sequences.inc": extract(sequences, "MARCDUINO_ACTION(StopSequence, :SE00,", "\n}))\n")
            + extract(sequences, "MARCDUINO_ACTION(ScreamPanelSequence, :SE51,", "\n}))\n")
            + extract(sequences, "MARCDUINO_ACTION(WavePanelSequence, :SE52,", "\n}))\n"),
            "binary.h": "".join(f"#define B{n:08b} {n}\n" for n in range(256)),
        }
        self.build_and_run(PANEL_HARNESS, files)

    def test_serial_lines_queue_sleep_and_sound(self) -> None:
        dome = (ROOT / "DomeSequences.h").read_text(encoding="utf-8")
        sleep_wake = extract(self.ino, "static void runSleepWakeCommand(", "\n}\n") + "".join(
            extract(self.ino, start, "\n}\n")
            for start in [
                "static void applySleepTransitionOutputs()\n{",
                "static void applySoftWakeOutputs()\n{",
                "bool enterSoftSleepMode(bool fromPeer)\n{",
                "bool exitSoftSleepMode(bool fromPeer)\n{",
            ]
        )
        restart = extract(self.ino, "MARCDUINO_ACTION(ClearPrefs, #APZERO,", "}))\n") + extract(
            self.ino, "MARCDUINO_ACTION(Restart, #APRESTART,", "}))\n"
        )
        files = {
            **self.dispatch_code,
            "firmware_MarcduinoSound.h": (ROOT / "MarcduinoSound.h").read_text(encoding="utf-8"),
            "DFRobotDFPlayerMini.h": (DFPLAYER_SRC / "DFRobotDFPlayerMini.h").read_text(encoding="utf-8")
            + (DFPLAYER_SRC / "DFRobotDFPlayerMini.cpp").read_text(encoding="utf-8").replace(
                '#include "DFRobotDFPlayerMini.h"', ""
            ),
            "SerialLineReader.h": (ROOT / "SerialLineReader.h").read_text(encoding="utf-8"),
            "firmware_uart_state.inc": extract(
                self.ino, "struct BodyUartStats\n{", "static SerialLineReader<65> sBodyUartReader;\n"
            ),
            "firmware_sleep_gate.inc": "bool sSleepModeActive;\n"
            + extract(self.ino, "static volatile bool sSleepTransitionPending;", "\n")
            + extract(self.ino, "static bool isWakeProfileCommand(", "\n}\n")
            + extract(self.ino, "bool shouldBlockCommandDuringSleep(", "\n}\n"),
            "firmware_sleep_loop.inc": extract(self.ino, "    if (sSleepTransitionPending)\n    {", "\n    }\n")
            + extract(self.ino, "    if (sWakeTransitionPending &&", "\n    }\n"),
            "firmware_dome_begin_end.inc": extract(dome, "static void domeBeginSequence(", "\n}\n")
            + extract(dome, "static void domeEndSequence()\n{", "\n}\n")
            + extract(self.ino, "static void endDomeSequenceIfRunning()\n{", "\n}\n")
            + extract(dome, "static void domeRandomDispatch()\n{", "\n}\n")
            + extract(dome, "static void domeDiscoDispatch()\n{", "\n}\n"),
            "firmware_mood.inc": extract(self.ino, "static char sCurrentMoodCmd[6]", "sApplyingSleepOutputs = false;\n")
            + extract(self.ino, "static bool isMoodResetCommand(", "\n}\n")
            + extract(self.ino, "static bool shouldDropDuplicateMoodReset(", "\n}\n")
            + extract(self.ino, "static void setCurrentMoodCommand(", "\n}\n"),
            "firmware_queue.inc": extract(self.ino, "static bool shouldBlockCommandDuringOta(const char *cmd)\n{", "\n}\n")
            + extract(self.ingress, "struct PendingMarcduinoCommand\n{", "\n};\n")
            + extract(self.ingress, "static portMUX_TYPE sMarcduinoQueueMux", "sMarcduinoQueueFullCount = 0;\n")
            + extract(self.ingress, "static bool isStopCommand(", "\n}\n")
            + extract(self.ingress, "static bool enqueueMarcduinoCommand(const char *source, const char *cmd, bool suppressBodyLinkEgress)\n{", "\n}\n")
            + extract(self.ingress, "static bool dequeueMarcduinoCommand(", "\n}\n")
            + extract(self.ingress, "static bool marcduinoIngressAdmit(const MarcduinoIngressSource &source, const char *cmd)\n{", "\n}\n")
            + self.dispatch_code["firmware_drain.inc"],
            "firmware_body_serial.inc": extract(self.ino, "static void handleBodySerial()\n{", "\n}\n"),
            "firmware_usb.inc": extract(self.ino, "    if (Serial.available() && sUsbReader", "\n    }\n"),
            "firmware_numberparams.inc": self.numberparams,
            "firmware_sleep_wake.inc": sleep_wake,
            "firmware_aliases.inc": extract(dome, "MARCDUINO_ACTION(DomeSeqStop,", "}))\n")
            + extract(dome, "MARCDUINO_ACTION(DomeSeqWave,", "}))\n")
            + extract(dome, "MARCDUINO_ACTION(DomeRandom,", "}))\n")
            + extract(dome, "MARCDUINO_ACTION(DomeSeqDisco,", "}))\n"),
            "firmware_restart.inc": restart.replace("preferences.clear()", 'ran("clear")')
            .replace('DEBUG_PRINT(F("Clearing preferences. "));', "")
            .replace("reboot()", 'ran("reboot")'),
        }
        self.build_and_run(UART_HARNESS, files)


if __name__ == "__main__":
    unittest.main()
