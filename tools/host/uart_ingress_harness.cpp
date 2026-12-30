// Host regression harness for serial line handling, the command queue, sleep/wake
// dispatch, DM:* aliases and the DFPlayer send guard.
//
// tools/test_marcduino_dispatch_host.py extracts the real firmware functions into
// firmware_*.inc; DFRobot's real driver runs against a scripted module. Exit status
// 0 means every scenario passed.

#include <cstdarg>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

#include "core/Marcduino.h"

static unsigned long sNow = 1000;
unsigned long millis() { return sNow; }

#include "Arduino.h"
#define DEBUG_PRINTLN(s)
#define DEBUG_PRINT(s)
#include "firmware_MarcduinoSound.h"

struct HangException {};
static unsigned long sHangAt = ~0ul;
void delay(unsigned long ms)
{
    sNow += ms ? ms : 1;
    if (sNow > sHangAt) throw HangException();
}

#define CONSOLE_BUFFER_SIZE 300
#define USE_WIFI
#define PREFERENCE_BODY_LINK_ENABLED "mbodylink"
#define PREFERENCE_MARCSERIAL_PASS "mserialpass"
#define BODY_LINK_ENABLED true
#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m)
#define portEXIT_CRITICAL(m)

struct LogCaptureStub { void printf(const char *, ...) {} void println(const char *) {} } logCapture;
struct PreferencesStub
{
    int moodWrites = 0;
    bool getBool(const char *, bool fallback) { return fallback; }
    void putString(const char *, const char *) { moodWrites++; }
} preferences;
struct FakeSerial
{
    std::string in;
    size_t pos = 0;
    int available() { return in.size() - pos; }
    int read() { return (unsigned char)in[pos++]; }
} Serial, COMMAND_SERIAL;

static bool otaInProgress = false;
static bool sSuppressBodyLinkEgress = false;
static char sLastMoodResetCmd[6] = "";
static uint32_t sLastMoodResetMs = 0;
static int sHeartbeats = 0;
static void bodyLinkMarkUartHeartbeat(uint32_t) { sHeartbeats++; }
static void bodyLinkMarkUartActivity(uint32_t) {}
struct LogicEngineRenderer { enum { kBlue, kGreen, LIGHTSOUT }; };
struct FakeLogic { void selectScrollTextLeft(const char *, int, int, int) {} } FLD, RLD;
static const int kStatusScrollSpeedScale = 4;
static const uint32_t kSleepTransitionScrollMs = 5200;
static uint32_t sSleepModeSinceMs;
static uint32_t sSleepEnforceAtMs;
static uint32_t sWakeTransitionAtMs;
static bool sWakeTransitionPending;
static std::vector<std::string> sToBody;
static void sendBodyCommand(const char *cmd) { if (!sSuppressBodyLinkEgress) sToBody.push_back(cmd); }
static void resetSequence() {}
static bool handleImmediateServoMoveCommand(const char *, const char *) { return false; }
static bool applyDomeVisualPresetCommand(const char *, const char *) { return false; }
static bool applyDomeVisualAuthoringCommand(const char *, const char *) { return false; }
static bool marcduinoIngressHandlePanelCalibrationCommand(const char *) { return false; }
static bool dome_seqRunning = false;
static AnimationStep dome_pendingAnim = nullptr;
static const char *dome_pendingCommand = nullptr;
static bool defaultSerialPassThrough() { return true; }
static std::vector<std::string> sForwarded;
static void writeSerial2Line(const char *cmd) { sForwarded.push_back(cmd); }

struct MarcduinoIngressSource { const char *label; bool suppress; };
static const MarcduinoIngressSource kMarcduinoIngressBodyLinkUart = { "uart", true };
static const MarcduinoIngressSource kMarcduinoIngressUsbSerial = { "usb", false };
static const MarcduinoIngressSource kMarcduinoIngressWebApi = { "web", false };
static const char *marcduinoIngressSourceLabel(const MarcduinoIngressSource &s) { return s.label; }
static bool marcduinoIngressSuppressesBodyLinkEgress(const MarcduinoIngressSource &s) { return s.suppress; }

#include "firmware_player_class.inc"
static ServoSequencer servoSequencer;
static IngressAnimationPlayer player(servoSequencer);
#include "SerialLineReader.h"
#include "firmware_uart_state.inc"
#include "firmware_dome_dispatch.inc"
#include "firmware_mood.inc"
#include "firmware_sleep_gate.inc"
#include "firmware_queue.inc"
#include "firmware_body_serial.inc"
#include "firmware_numberparams.inc"
#include "firmware_sleep_wake.inc"
static SerialLineReader<CONSOLE_BUFFER_SIZE> sUsbReader;
static void pollUsb()
{
#include "firmware_usb.inc"
}

typedef std::vector<std::string> Strings;
static Strings sRan;
static void ran(const char *name) { sRan.push_back(std::string(name) + (sSuppressBodyLinkEgress ? " muted" : "")); }
MARCDUINO_ACTION(TestStop, :SE00, ({ ran(":SE00"); }))
MARCDUINO_ACTION(TestWave, :SE02, ({ ran(":SE02"); }))
MARCDUINO_ACTION(TestQuiet, :SE10, ({ setCurrentMoodCommand(":SE10"); ran(":SE10"); }))
MARCDUINO_ACTION(TestFull, :SE11, ({ setCurrentMoodCommand(":SE11"); ran(":SE11"); }))
MARCDUINO_ACTION(TestAwake, :SE14, ({ setCurrentMoodCommand(":SE14"); ran(":SE14"); }))
MARCDUINO_ACTION(PASL, #PASL, ({ enterSoftSleepMode(true); }))
MARCDUINO_ACTION(PAWU, #PAWU, ({ exitSoftSleepMode(true); }))
MARCDUINO_ACTION(TestHolo, *ST00, ({ ran("*ST00"); }))
MARCDUINO_ACTION(TestPsi, @0P1, ({ ran("@0P1"); }))
MARCDUINO_ACTION(TestOpen, :OP, ({ ran(":OP"); }))
#include "firmware_dome_begin_end.inc"
// Ends like the real DiscoSequence
MARCDUINO_ANIMATION(TestDisco, :SE09)
{
    DO_START()
    DO_ONCE({ ran(":SE09"); })
    DO_WAIT_MILLIS(45000)
    DO_RESET({ endDomeSequenceIfRunning(); })
    DO_END()
}
#include "firmware_aliases.inc"
#include "firmware_restart.inc"

static int sFails = 0;
static void check(const std::string &name, bool ok)
{
    printf("%s %s", ok ? "PASS" : "FAIL", name.c_str());
    if (!ok)
        for (const auto &s : sRan) printf(" [%s]", s.c_str());
    printf("\n");
    sFails += !ok;
    sRan.clear();
}
static bool admit(const char *cmd) { return marcduinoIngressAdmit(kMarcduinoIngressWebApi, cmd); }
static void body(const std::string &bytes) { COMMAND_SERIAL.in = bytes; COMMAND_SERIAL.pos = 0; handleBodySerial(); }
static void usb(const std::string &bytes)
{
    Serial.in = bytes;
    Serial.pos = 0;
    while (Serial.available()) pollUsb();
    drainMarcduinoCommandQueue();
}

static void lines()
{
    const std::string junk(65, 'x');
    body(junk + ":SE02\r");
    check("tail of an overlong body line does not run", sRan.empty());
    body(junk + "#PAHB\r");
    check("tail of an overlong body line is not a heartbeat", sHeartbeats == 0);
    body(std::string("#PAHB\0junk\r", 11));
    check("body line with an embedded NUL is rejected", sHeartbeats == 0 && sBodyUartReader.rejectedCount() == 3);
    body("#PAHB\r\n:SE02\r\n");
    check("body lines after a rejected one still work", sHeartbeats == 1 && sRan == Strings{":SE02"});
    check("a 64-byte line is accepted", [] {
        SerialLineReader<65> reader;
        for (int i = 0; i < 64; i++) reader.push('a');
        return reader.push('\r') && strlen(reader.line()) == 64;
    }());
    usb(":SE02\r\n\r\n");
    check("USB CRLF runs a command once and forwards it once",
          sRan == Strings{":SE02"} && sForwarded == Strings{":SE02"});
    usb(std::string(400, 'x') + ":SE02\r");
    check("tail of an overlong USB line does not run", sRan.empty());
}

static void queue()
{
    bool allAccepted = true;
    for (int i = 0; i < 8; i++) allAccepted = admit(":OP01") && allAccepted;
    bool ninth = admit(":SE02");
    bool mood = admit(":SE10");
    bool stop = admit(":SE00");
    bool secondStop = admit("DM:STOP");
    drainMarcduinoCommandQueue();
    check("full queue refuses a command but still takes a stop, last in line",
          allAccepted && !ninth && !mood && stop && secondStop && sRan.size() == 9 && sRan.back() == ":SE00");
    bool retried = admit(":SE10");
    bool duplicate = admit(":SE10");
    drainMarcduinoCommandQueue();
    check("a mood refused by a full queue can be retried", retried && duplicate && sRan == Strings{":SE10"});
    for (int i = 0; i < 8; i++) admit(":OP01");
    body(":SE02\r");
    check("body UART command runs with the queue already full", sRan.size() == 9 && sRan.back() == ":SE02");
    otaInProgress = true;
    bool restart = admit("#APRESTART");
    bool stopDuringOta = admit(":SE00");
    otaInProgress = false;
    drainMarcduinoCommandQueue();
    check("#AP commands are refused during OTA, stop is not", !restart && stopDuringOta && sRan == Strings{":SE00"});
    for (const char *cmd : {"#APZEROx", "#APRESTART1", "#APRESTART", "#APZERO"}) admit(cmd);
    drainMarcduinoCommandQueue();
    check("#APZERO and #APRESTART need an exact match", sRan == Strings{"reboot", "clear", "reboot"});
}

static void aliases()
{
    admit("DM:WAVE");
    drainMarcduinoCommandQueue();
    check("DM:WAVE runs :SE02", sRan == Strings{":SE02"});
    admit("DM:WAVE");
    admit("DM:STOP");
    admit(":OP01");
    drainMarcduinoCommandQueue();
    check("aliases run in queue order", sRan == Strings{":SE02", ":SE00", ":OP"});
}

static void handOffs()
{
    admit("DM:RANDOM");
    admit(":SE00");
    drainMarcduinoCommandQueue();
    check("DM:RANDOM starts before a stop queued behind it", sRan == Strings{":SE02", ":SE00"});
    sToBody.clear();
    admit("DM:DISCO");
    drainMarcduinoCommandQueue();
    check("DM:DISCO keeps the body informed while :SE09 runs",
          sRan == Strings{":SE09"} && dome_seqRunning && sToBody == Strings{"dome=seqon,46"});
    admit(":SE00");
    drainMarcduinoCommandQueue();
    check("a stop ends DM:DISCO for the body too",
          !dome_seqRunning && sToBody == Strings({"dome=seqon,46", "dome=seqoff"}));
    // The legacy serial path hands off from mainLoop(), then the next pass drains the queue.
    Marcduino::processCommand(player, "DM:STOP");
    player.animate();
    dispatchPendingDomeAnimation();
    admit(":OP01");
    drainMarcduinoCommandQueue();
    check("a legacy DM:STOP is not replaced by the next command", sRan == Strings{":SE00", ":OP"});
}

// The sleep/wake part of mainLoop()
static void loopFor(unsigned ms)
{
    for (; ms; ms--)
    {
        sNow++;
        drainMarcduinoCommandQueue();
        player.animate();
#include "firmware_sleep_loop.inc"
    }
}

static void sleepWake()
{
    sNow += 10000;   // past the duplicate-mood window
    admit(":SE11");
    loopFor(1);
    sRan.clear();
    sToBody.clear();
    int writes = preferences.moodWrites;
    admit("#PASL");
    loopFor(6000);
    check("sleep runs both commands and keeps the mood",
          sRan == Strings{":SE10 muted", "*ST00 muted"} && std::string(sCurrentMoodCmd) == ":SE11"
              && preferences.moodWrites == writes);
    bool refused = !admit(":OP01");
    bool stop = admit("DM:STOP");
    loopFor(1);
    check("asleep, a panel command is refused and DM:STOP runs", refused && stop && sRan == Strings{":SE00"});
    admit("#PAWU");
    loopFor(6000);
    check("wake restores the mood without telling the body",
          sRan == Strings{":SE11 muted", "@0P1 muted"} && sToBody.empty() && !sSuppressBodyLinkEgress);
    enterSoftSleepMode(false);
    loopFor(6000);
    exitSoftSleepMode(false);
    loopFor(1000);
    admit(":SE10");
    loopFor(6000);
    check("a mood chosen while waking up is kept",
          std::string(sCurrentMoodCmd) == ":SE10" && sRan.size() == 5 && sRan[3] == ":SE10 muted"
              && sToBody == Strings({"#APSL", "#APWU"}));
}

static void numbers()
{
    int32_t args[2];
    uint8_t count;
    bool bad = false;
    for (const char *text : {"", "0,", ",5", "1,,2", "1,-", "1x", "1,2,3"})
        bad = numberparams(text, count, args, 2) || bad;
    check("malformed number lists are refused", !bad);
    check("valid number list parses", numberparams("3,-12", count, args, 2) && count == 2 && args[0] == 3 && args[1] == -12);
}

// DFPlayer module: acknowledges and reports its SD card until it goes silent.
struct FakeModule : public Stream
{
    std::deque<uint8_t> rx;
    bool ack = true;
    int commands = 0;
    int available() override { return rx.size(); }
    int read() override { int c = rx.front(); rx.pop_front(); return c; }
    void frame(uint8_t cmd, uint8_t param)
    {
        uint8_t b[10] = { 0x7E, 0xFF, 6, cmd, 0, 0, param, 0, 0, 0xEF };
        uint16_t sum = 0;
        for (int i = 1; i < 7; i++) sum += b[i];
        sum = -sum;
        b[7] = sum >> 8;
        b[8] = sum;
        rx.insert(rx.end(), b, b + 10);
    }
    size_t write(const uint8_t *b, size_t n) override
    {
        commands++;
        if (ack) frame(0x41, 0);
        if (ack && b[3] == 0x0C) frame(0x3F, 2);
        return n;
    }
};

static void sound()
{
    FakeModule module;
    MarcSound sound;
    unsigned long longest = 0;
    bool hung = false;
    bool started = sound.begin(MarcSound::kDFMini, module, 1);
    sound.setVolume(0.5);
    sound.playStartSound();
    int before = module.commands;
    module.ack = false;
    try
    {
        for (int i = 0; i < 5; i++)
        {
            if (i == 2) module.frame(0x3D, 1);   // unread "finished playing" notification
            unsigned long start = sNow;
            sHangAt = sNow + 10000;
            sound.setVolume(0.1 * i);
            longest = max(longest, sNow - start);
        }
    }
    catch (HangException &) { hung = true; }
    check("sound commands return within 500 ms when the DFPlayer stops answering",
          started && !hung && longest <= 510 && module.commands == before + 5);
    sNow += 1000;
    unsigned long start = sNow;
    sHangAt = ~0ul;
    sound.setVolume(1);
    check("a later sound command to a dead DFPlayer does not wait", sNow - start < 5);
}

int main()
{
    lines();
    queue();
    aliases();
    handOffs();
    sleepWake();
    numbers();
    sound();
    printf("%d failing\n", sFails);
    return sFails ? 1 : 0;
}
