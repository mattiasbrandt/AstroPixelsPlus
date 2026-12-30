// Host regression harness for panel commands that share a mainLoop() pass.
//
// Compiles the real MarcduinoPanel.h, queue drain and servo table against
// ReelTwo's real ServoSequencer.h and ServoDispatchPCA9685.h, with a register-level
// PCA9685 stand-in (reeltwo_shim/Wire.h). tools/test_marcduino_dispatch_host.py
// extracts the firmware pieces into firmware_*.inc. Assertions are on the pulses
// the servo board receives.
//
// Exit status 0 means every scenario passed.

#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "binary.h"
#include "core/Marcduino.h"
#include "ServoDispatchPCA9685.h"

static unsigned long sNow = 1000;
unsigned long millis() { return sNow; }
void delay(unsigned long) {}
TwoWire Wire;

struct LogCaptureStub
{
    void printf(const char *, ...) {}
    void println(const char *) {}
} logCapture;
struct PreferencesStub
{
    void putUShort(const char *, uint16_t) {}
} preferences;
#define DEBUG_PRINTLN(s)
static bool sSuppressBodyLinkEgress = false;
#define CONSOLE_BUFFER_SIZE 300

static std::vector<std::string> sQueue;
static bool dequeueMarcduinoCommand(char *source, size_t sourceSize, char *cmd, size_t cmdSize,
                                    bool *suppressBodyLinkEgress)
{
    if (sQueue.empty()) return false;
    snprintf(source, sourceSize, "host-test");
    snprintf(cmd, cmdSize, "%s", sQueue.front().c_str());
    sQueue.erase(sQueue.begin());
    *suppressBodyLinkEgress = false;
    return true;
}

static bool dome_seqRunning = false;
static AnimationStep dome_pendingAnim = nullptr;
static const char *dome_pendingCommand = nullptr;

// Real firmware code.
#include "firmware_servo_table.inc"
ServoDispatchPCA9685<SizeOfArray(servoSettings)> servoDispatch(servoSettings);
ServoSequencer servoSequencer(servoDispatch);
#include "firmware_player_class.inc"
IngressAnimationPlayer player(servoSequencer);
#include "firmware_panel_release.inc"
#include "firmware_numberparams.inc"
#include "firmware_servo_move.inc"
#include "MarcduinoPanel.h"
static void domeEndSequence() { dome_seqRunning = false; }
#include "firmware_stop.inc"
#include "firmware_panel_sequences.inc"
#include "firmware_dome_dispatch.inc"
#include "firmware_drain.inc"

MARCDUINO_ACTION(TestNoServo, @XX, ({}))

static const int kPanels = 13;
enum Slot { P1, P2, P3, P4, P7, P11, P13, PP5, PP1, PP2, PP4, PP6, PP3 };

// Last pulse each panel channel was sent, ignoring "PWM off" (4096 steps).
static int sPulse[kPanels];
static std::set<int> sDriven;       // channels sent a pulse since clear()
static std::set<int> sDrivenOpen;   // ... that was past half open
static void recordPulses()
{
    static int last[kPanels];
    for (int ch = 0; ch < kPanels; ch++)
    {
        auto &regs = Wire.regs[0x40];
        int steps = regs[LED0_OFF_L + 4 * ch] | regs[LED0_OFF_H + 4 * ch] << 8;
        if (steps == last[ch]) continue;
        last[ch] = steps;
        if (steps == 0 || steps >= 4096) continue;
        sPulse[ch] = int(steps * servoDispatch.getCalculatedResolution(0) + 0.5f);
        sDriven.insert(ch);
        if (sPulse[ch] > 1500) sDrivenOpen.insert(ch);
    }
}
static bool isOpen(int ch) { return sPulse[ch] > 2150; }
static bool isClosed(int ch) { return sPulse[ch] < 850; }

// AnimatedEvent::process() in the order AstroPixelsPlus.ino constructs these.
static void process()
{
    servoDispatch.animate();
    servoSequencer.animate();
    player.animate();
    if (sPanelReleaseAtMs != 0 && (int32_t)(millis() - sPanelReleaseAtMs) >= 0)
    {
        releasePanelServos();
        sPanelReleaseAtMs = 0;
    }
}

static void run(unsigned ms)
{
    while (ms--) { sNow++; process(); }
}

static void drain(std::vector<std::string> commands)
{
    sQueue = commands;
    drainMarcduinoCommandQueue();
}

static void settleClosed()
{
    drain({":CL00"});
    run(6000);
    sDriven.clear();
    sDrivenOpen.clear();
}

static int report(const std::string &name, bool ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name.c_str());
    if (!ok)
    {
        printf("  pulses:");
        for (int ch = 0; ch < kPanels; ch++) printf(" %d%s", sPulse[ch], sDriven.count(ch) ? "*" : "");
        printf("  (* = driven)\n");
    }
    return ok ? 0 : 1;
}

// protoR2's DM:CANTINA beats (issue #3), `perPass` commands per loop pass.
static int cantinaBeats(size_t perPass)
{
    const std::vector<std::string> beatA = {":OPP1", ":OPP4", ":OPP3", ":CLP2", ":CLP5", ":CLP6", ":OP01",
                                            ":OP03", ":OP07", ":OP13", ":CL02", ":CL04", ":CL11"};
    const std::vector<std::string> beatB = {":CLP1", ":CLP4", ":CLP3", ":OPP2", ":OPP5", ":OPP6", ":CL01",
                                            ":CL03", ":CL07", ":CL13", ":OP02", ":OP04", ":OP11"};
    const std::set<int> openInA = {PP1, PP4, PP3, P1, P3, P7, P13};
    settleClosed();
    bool ok = true;
    for (int beat = 0; beat < 4; beat++)
    {
        const auto &commands = beat % 2 ? beatB : beatA;
        for (size_t i = 0; i < commands.size(); i += perPass)
        {
            drain({commands.begin() + i, commands.begin() + min(i + perPass, commands.size())});
            run(1);
        }
        run(900);
        for (int ch = 0; ch < kPanels; ch++)
        {
            bool wantOpen = openInA.count(ch) == (beat % 2 ? 0 : 1);
            ok = ok && (wantOpen ? isOpen(ch) : isClosed(ch));
        }
    }
    return report("Cantina beats, " + std::to_string(perPass) + " commands per loop pass", ok);
}

static int groupBurst()
{
    settleClosed();
    drain({":OP$4000", ":OP$8000,100,100"});
    run(500);
    return report("hex-group opens in one pass both move", sDrivenOpen == std::set<int>({P1, P2}));
}

static int replacedSequenceNeverStarts()
{
    settleClosed();
    drain({":SE51", ":CL02"});
    run(6000);
    return report(":SE51 replaced by :CL02 in the same pass opens nothing", sDrivenOpen.empty() && isClosed(P2));
}

static int runningSequenceNotAdvanced()
{
    settleClosed();
    drain({":SE52"});
    run(700);      // P1 opened at 300 ms, P2 at 600 ms
    sNow += 400;   // P3's step, at 900 ms, is now overdue
    drain({"@XX", ":CL02"});
    run(6000);
    return report(":CL02 pre-empts a running wave without another step",
                  sDrivenOpen == std::set<int>({P1, P2}) && isClosed(P2));
}

static int stallAfterCommand()
{
    settleClosed();
    drain({":OP02"});
    run(500);
    process();
    drain({":CL02", ":OP03"});   // handleBodySerial() runs after process()
    sNow += 210;                 // ReelTwo cuts an untimed move's PWM after 200 ms
    run(500);
    return report("210 ms loop stall after a command keeps the move", isClosed(P2) && isOpen(P3));
}

static bool isReleased(int ch)
{
    auto &regs = Wire.regs[0x40];
    return (regs[LED0_OFF_L + 4 * ch] | regs[LED0_OFF_H + 4 * ch] << 8) >= 4096;
}

static int stopEndsRunningSequence()
{
    settleClosed();
    dome_seqRunning = true;   // left behind by a sequence pre-empted at a DO_WHILE
    drain({":SE52"});
    run(700);                 // P1 opened at 300 ms, P2 at 600 ms
    drain({":SE00"});
    run(6000);
    return report(":SE00 stops a running wave", sDrivenOpen == std::set<int>({P1, P2}) && !dome_seqRunning);
}

static int stopCancelsDelayedMoves()
{
    settleClosed();
    // As domeStaggerMove() schedules a wave
    for (int ch = 0; ch < 7; ch++) servoDispatch.moveToPulse(ch, uint32_t(ch) * 150, 150, 2200);
    run(100);
    drain({":SE00"});
    sDriven.clear();
    run(1900);
    bool held = !isReleased(P1) && sPulse[P1] > 1000 && sPulse[P1] < 2000;
    run(200);
    return report(":SE00 cancels delayed moves, holds a moving panel, then releases it",
                  sDriven.empty() && held && isReleased(P1));
}

static int moveAfterStopKeepsPower()
{
    settleClosed();
    drain({":OP02"});
    run(500);
    drain({":SE00"});
    run(1950);
    movePanelMaskToValue(PANEL_P2, 800);   // :MV
    run(150);
    return report("a :MV just before the stop's release keeps servo power", isClosed(P2) && !isReleased(P2));
}

static int releaseIsPerPanel()
{
    settleClosed();
    drain({":CL00"});
    run(1400);
    drain({":OP02"});         // :CL00 releases its servos at 1500 ms
    run(150);
    bool opened = isOpen(P2) && !isReleased(P2);
    settleClosed();
    drain({":CL02"});
    run(1400);
    drain({":OP00"});
    run(150);
    opened = opened && isOpen(P2) && !isReleased(P2);
    settleClosed();
    drain({":OP01", ":OP02"});
    run(50);
    drain({":SE00"});         // holds both
    run(1900);
    handleImmediateServoMoveCommand("test", ":SM1,150,2200");
    run(120);
    return report("opening or moving a panel cancels its own release only",
                  opened && isReleased(P1) && !isReleased(P2));
}

static int servoMoveArguments()
{
    settleClosed();
    for (const char *cmd : {":SM1,", ":SM1,-5", ":SM1,-1,2200", ":SM1,2200x"})
        handleImmediateServoMoveCommand("test", cmd);
    run(500);
    bool refused = sDriven.empty();
    handleImmediateServoMoveCommand("test", ":SM1,150,2200");
    run(500);
    return report("malformed :SM is refused, a valid one moves", refused && isOpen(P2));
}

int main()
{
    servoDispatch.setup();
    Wire.onWrite = recordPulses;
    int fails = 0;
    for (size_t perPass : {1, 2, 3, 13}) fails += cantinaBeats(perPass);
    fails += groupBurst();
    fails += replacedSequenceNeverStarts();
    fails += runningSequenceNotAdvanced();
    fails += stallAfterCommand();
    fails += stopEndsRunningSequence();
    fails += stopCancelsDelayedMoves();
    fails += moveAfterStopKeepsPower();
    fails += releaseIsPerPanel();
    fails += servoMoveArguments();
    printf("%d failing\n", fails);
    return fails ? 1 : 0;
}
