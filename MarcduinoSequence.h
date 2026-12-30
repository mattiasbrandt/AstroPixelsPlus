////////////////

static void stopActiveSequences();
static void endDomeSequenceIfRunning();

MARCDUINO_ACTION(StopSequence, :SE00, ({
    stopActiveSequences();
}))

////////////////

MARCDUINO_ACTION(ScreamSequence, :SE01, ({
    cancelPanelRelease();
    // Send command to rear logics
    CommandEvent::process("LE3010003");
    // Send command to front logics
    CommandEvent::process("LE1010003");
    sMarcSound.handleCommand("$S");
    sendBodyCommand("$S");
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelAllOpenClose, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ACTION(WaveSequence, :SE02, ({
    cancelPanelRelease();
    sMarcSound.handleCommand("$213");
    sendBodyCommand("$213");
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelWave, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ACTION(SmirkWaveSequence, :SE03, ({
    cancelPanelRelease();
    sMarcSound.handleCommand("$34");
    sendBodyCommand("$34");
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelWaveFast, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 6000);
}))

////////////////

MARCDUINO_ACTION(OpenCloseWaveSequence, :SE04, ({
    cancelPanelRelease();
    sMarcSound.handleCommand("$36");
    sendBodyCommand("$36");
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelOpenCloseWave, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ANIMATION(BeepCantinaSequence, :SE05)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    DO_ONCE({ sMarcSound.handleCommand("$c"); })
    DO_ONCE({ sendBodyCommand("$c"); })
    // Wait 1 second
    DO_COMMAND(F(
        // Fire logics
        "LE3084115\n"
        "LE1084115\n"
        // Holo Short Circuit
        "HPA002|15\n"))
    DO_SEQUENCE(SeqPanelMarchingAnts, ALL_DOME_PANELS_MASK)
    // Wait 15 seconds
    DO_WAIT_SEC(15)
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(ShortSequence, :SE06)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    // Logic engine alarm
    DO_COMMAND(F("LE105000"))
    // Play scream-3 and wait 500ms
    DO_ONCE_AND_WAIT({ sMarcSound.handleCommand("$623");}, 500);
    // Logic engine failure
    DO_COMMAND(F(
        // Logic engine failure (all)
        "LE20000\n"
        // Holo Short Circuit
        "HPA007|7\n"
        // Fire strip spark for 1000ms
        "FS11000\n"
        // Charge Bay Indicator flicker for 6s
        "CB20006\n"
        // Data Panel flicker for 6s
        "DP20006\n"
        // Smoke on
        "BMON\n"))
    // Wait 3 seconds
    DO_WAIT_SEC(3)
    DO_COMMAND(F(
        // Smoke off
        "BMOFF\n"
        // Fire strip off
        "FSOFF\n"))
    // Wait 3 seconds
    DO_WAIT_SEC(3)   
    DO_COMMAND(F(
        // Charge Bay Indicator disabled for 8s
        "CB10008\n"
        // Data Panel disabled for 8s
        "DP10008\n"
        // Holo off
        "HPA000|0\n"))
    DO_SEQUENCE_VARSPEED(SeqPanelAllOpenCloseLong, ALL_DOME_PANELS_MASK, 700, 900);
    DO_ONCE({ schedulePanelRelease(ALL_DOME_PANELS_MASK, 15000); })
    // Fake being dead for 8 seconds
    DO_WAIT_SEC(8)
    // Ok We are back!
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(CantinaSequence, :SE07)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    // Play Orchestral Cantina
    DO_ONCE({ sMarcSound.handleCommand("$C"); })
    DO_ONCE({ sendBodyCommand("$C"); })
    // Wait 1 second
    DO_WAIT_SEC(1)
    DO_COMMAND(F(
        // Disco Logics
        "LE3104146\n"
        "LE1104146\n"
        // Holo Short Circuit
        "HPA006|46\n"))
    DO_SEQUENCE(SeqPanelDance, DOME_DANCE_PANELS_MASK)
    // Wait 46 seconds
    DO_WAIT_SEC(46)
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(LeiaMessage, :SE08)
{
    DO_START()
    DO_ONCE({ sMarcSound.handleCommand("$73"); })
    DO_ONCE({ sendBodyCommand("$73"); })
    DO_COMMAND_AND_WAIT(F(
        "LE3030045\n"
        "LE1030045\n"
        "HPS1|45\n"
        "CB10000\n"
        "DP10000\n"), 45000)
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(DiscoSequence, :SE09)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    DO_ONCE({ sMarcSound.handleCommand("$D"); })
    DO_ONCE({ sendBodyCommand("$D"); })
    DO_SEQUENCE(SeqPanelLongDisco, DOME_DANCE_PANELS_MASK)
    DO_ONCE({
        FLD.selectSequence(LogicEngineRenderer::RAINBOW);
        RLD.selectScrollTextLeft("STAR WARS R2-D2 ASTROMECH", LogicEngineRenderer::ColorVal(random(10)));
    })
    DO_COMMAND_AND_WAIT(F(
        "HPS1|45\n"
        "CB10000\n"
        "DP10000\n"), 45000)
    DO_RESET({
        resetSequence();
        endDomeSequenceIfRunning();   // started by DM:DISCO
    })
    DO_END()
}

////////////////

MARCDUINO_ACTION(QuietModeReset, :SE10, ({
    // Stop sound, disable holo LEDs, and return logic displays to normal.
    // Mood changes must not drive all panel servos; on the full droid that
    // can brown out or grind if a panel is already against a stop.
    setCurrentMoodCommand(":SE10");
    sMarcSound.handleCommand("$s");
    sendBodyCommand(":SE10");
    CommandEvent::process(F("HPA096"));
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 1);
    FLD.selectSequence(LogicEngineRenderer::NORMAL);
    RLD.selectSequence(LogicEngineRenderer::NORMAL);
}))

////////////////

MARCDUINO_ACTION(FullAwakeModeReset, :SE11, ({
    // Resume random chatter baseline with holo movement while keeping holo LEDs off
    setCurrentMoodCommand(":SE11");
    sMarcSound.handleCommand("$R");
    sendBodyCommand(":SE11");
    CommandEvent::process(F("HPF104\nHPR104\nHPT104\n"));
    CommandEvent::process(F("HPA096"));
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 1);
    FLD.selectSequence(LogicEngineRenderer::NORMAL);
    RLD.selectSequence(LogicEngineRenderer::NORMAL);
}))

////////////////

MARCDUINO_ACTION(TopPanelsShowcase, :SE12, ({
    cancelPanelRelease(PIE_PANEL | TOP_PIE_PANEL);
    // Demo top-panel choreography with a coordinated holo LED cycle
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelAllOpenClose, PIE_PANEL | TOP_PIE_PANEL);
    CommandEvent::process(F("HPA0040"));
    schedulePanelRelease(PIE_PANEL | TOP_PIE_PANEL, 8000);
}))

////////////////

MARCDUINO_ACTION(MidAwakeModeReset, :SE13, ({
    // Mid-awake mode: random sound baseline, holos stopped, no panel motion
    setCurrentMoodCommand(":SE13");
    sMarcSound.handleCommand("$R");
    sendBodyCommand(":SE13");
    CommandEvent::process(F("HPA0000"));
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 1);
    FLD.selectSequence(LogicEngineRenderer::NORMAL);
    RLD.selectSequence(LogicEngineRenderer::NORMAL);
}))

////////////////

MARCDUINO_ACTION(AwakePlusModeReset, :SE14, ({
    // Awake+ mode: random sound baseline, holo movement enabled, holo LEDs active
    setCurrentMoodCommand(":SE14");
    sMarcSound.handleCommand("$R");
    sendBodyCommand(":SE14");
    CommandEvent::process(F("HPF104\nHPR104\nHPT104\n"));
    CommandEvent::process(F("HPA0040"));
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 1);
    FLD.selectSequence(LogicEngineRenderer::NORMAL);
    RLD.selectSequence(LogicEngineRenderer::NORMAL);
}))

////////////////

MARCDUINO_ACTION(ScreamNoPanelsAlias, :SE15, ({
    // Compatibility alias for scream logic+sound without panel movement
    CommandEvent::process("LE3010003");
    CommandEvent::process("LE1010003");
    sMarcSound.handleCommand("$S");
    sendBodyCommand("$S");
}))

////////////////

MARCDUINO_ACTION(PanelWiggleSequence, :SE16, ({
    cancelPanelRelease();
    // Quick panel wiggle showcase using alternating panel sequence
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelAlternate, ALL_DOME_PANELS_MASK);
}))

////////////////

MARCDUINO_ACTION(ScreamNoPanelSequence, :SE50, ({
    CommandEvent::process("LE3010003");
    CommandEvent::process("LE1010003");
    sMarcSound.handleCommand("$S");
}))

////////////////

MARCDUINO_ACTION(ScreamPanelSequence, :SE51, ({
    cancelPanelRelease();
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelAllOpenClose, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ACTION(WavePanelSequence, :SE52, ({
    cancelPanelRelease();
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelWave, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ACTION(SmirkWavePanelSequence, :SE53, ({
    cancelPanelRelease();
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelWaveFast, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 6000);
}))

////////////////

MARCDUINO_ACTION(OpenWaveSequence, :SE54, ({
    cancelPanelRelease();
    sMarcSound.handleCommand("$36");
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelOpenCloseWave, ALL_DOME_PANELS_MASK);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 8000);
}))

////////////////

MARCDUINO_ACTION(MarchingAntsPanelSequence, :SE55, ({
    cancelPanelRelease();
    SEQUENCE_PLAY_ONCE(servoSequencer, SeqPanelMarchingAnts, ALL_DOME_PANELS_MASK);
}))

////////////////

MARCDUINO_ACTION(FaintPanelSequence, :SE56, ({
    cancelPanelRelease();
    DO_SEQUENCE_VARSPEED(SeqPanelAllOpenCloseLong, ALL_DOME_PANELS_MASK, 700, 900);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 15000);
}))

////////////////

MARCDUINO_ACTION(RythmicPanelSequence, :SE57, ({
    cancelPanelRelease();
    SEQUENCE_PLAY_ONCE_SPEED(servoSequencer, SeqPanelAllOpenCloseLong, ALL_DOME_PANELS_MASK, 900);
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 15000);
}))

////////////////

MARCDUINO_ACTION(PanelWaveByeByeSequence, :SE58, ({
    cancelPanelRelease();
    // Farewell-style panel wave with a brief holo pulse accent
    SEQUENCE_PLAY_ONCE_VARSPEED(servoSequencer, SeqPanelWave, ALL_DOME_PANELS_MASK, 8, 18);
    CommandEvent::process(F("HPA0030"));
    schedulePanelRelease(ALL_DOME_PANELS_MASK, 6000);
}))

////////////////

MARCDUINO_ANIMATION(HarlemShakeSequence, $815)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    // Wait 2 seconds
    DO_WAIT_SEC(2)
    DO_COMMAND(F(
        // Fire logics
        "LE3070000\n"
        "LE1070000\n"
        // Holo Short Circuit
        "HPA006|11\n"))
    // Wait 0.5 second
    DO_WAIT_MILLIS(500)
    // Start panel sequence
    DO_SEQUENCE(SeqPanelLongHarlemShake, DOME_DANCE_PANELS_MASK)
    // Wait 10 second
    DO_WAIT_SEC(11)
    DO_COMMAND(F(
        // Fire logics
        "LE100000\n"
        // Holo Short Circuit
        "HPA002|12\n"))

    // Beginning of Shake loop
    DO_LABEL(shake)
    // Play random
    DO_SEQUENCE_RANDOM_STEP(SeqPanelLongHarlemShake, DOME_DANCE_PANELS_MASK)
    // Wait 50 seconds
    DO_WAIT_MILLIS(50)
    // Loop until total play time reaches 26.5 seconds
    DO_DURATION(26500, { animation.gotoStep(shake); })
    // Start panel sequence
    DO_SEQUENCE(SeqPanelAllOpenCloseLong, ALL_DOME_PANELS_MASK)
    DO_ONCE({ schedulePanelRelease(ALL_DOME_PANELS_MASK, 15000); })
    // Wait 2 seconds
    DO_WAIT_SEC(2)

    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(GirlOnFireSequence, $821)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(); })
    // Wait 3.5 seconds
    DO_WAIT_MILLIS(3500)
    DO_SEQUENCE(SeqPanelDance, DOME_DANCE_PANELS_MASK)
    DO_COMMAND(F(
        // Fire logics
        "LE220055\n"
        // Holo Short Circuit
        "HPA00318|53\n"))
    // Wait 34 seconds
    DO_WAIT_SEC(34)
    // Smoke on
   DO_COMMAND(F("BMON"))
    DO_COMMAND(F(
        // Fire strip for 10000ms
        "FS210000\n"
        // Data panel flicker for 5 seconds
        "DP20010\n"
        // Charge Bay Indicator flicker for 5s
        "CB20010\n"
        // Data panel flicker for 5 seconds
        "DP20010\n"))
    // Wait 8 seconds
    DO_WAIT_SEC(8)
    // Smoke off
    DO_COMMAND(F("BMOFF"))
    // Wait 10 seconds
    DO_WAIT_SEC(10)
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////

MARCDUINO_ANIMATION(YodaClearMind, $720)
{
    DO_START()
    DO_ONCE({ cancelPanelRelease(PANEL_P11); })
    DO_SEQUENCE(SeqPanelAllOpen, PANEL_P11)
    DO_COMMAND(F(
        // Yoda LED sequence
        "HPO006|15\n"))
    // Wait 15 seconds
    DO_WAIT_SEC(15)
    DO_SEQUENCE(SeqPanelAllClose, PANEL_P11)
    DO_ONCE({ schedulePanelRelease(PANEL_P11); })
    DO_RESET({
        resetSequence();
    })
    DO_END()
}

////////////////
