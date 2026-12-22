"""Build-only, file-triggered controller pulses for muted diagnostics."""

REPLAY = br"""
static const char *diagnostic_input_path(void)
{
    return getenv("THIRDAGE_DIAGNOSTIC_A_FILE");
}

static DWORD native_input_sample(DWORD port, XBOX_INPUT_STATE *sample)
{
    const char *path = diagnostic_input_path();
    if (port != 0 || !path) return xbox_InputGetState(port, sample);

    /* The host arms each pulse after observing a game milestone. The
     * optional battle presses are armed after the command and target
     * views are visible. */
    static unsigned delivered;
    static ULONGLONG ends_at;
    static unsigned poll_counter;
    static unsigned pressed;
    static DWORD packet;
    const ULONGLONG now = GetTickCount64();
    if (pressed && now >= ends_at) {
        pressed = 0;
        ++packet;
        fprintf(stderr, "[INPUT-REPLAY] released pulse=%u\n", delivered);
    }
    static unsigned pulse_limit;
    static int commands;
    if (!pulse_limit) {
        const char *battle = getenv("THIRDAGE_DIAGNOSTIC_BATTLE_A");
        commands = getenv("THIRDAGE_DIAGNOSTIC_COMMANDS") != NULL;
        pulse_limit = 2;
        if (battle && strcmp(battle, "1") == 0) pulse_limit = 3;
        if (battle && strcmp(battle, "4") == 0) pulse_limit = 4;
        if (commands) pulse_limit = 64;
    }
    if (!pressed && delivered < pulse_limit && (poll_counter++ & 7u) == 0) {
        FILE *file = fopen(path, "rb");
        if (file) {
            unsigned sequence = 0;
            char button = 0;
            if (commands) {
                if (fscanf(file, "%u %c", &sequence, &button) != 2 ||
                    (button != 'A' && button != 'B' && button != 'U' &&
                     button != 'D' && button != 'L' && button != 'R')) {
                    sequence = 0;
                }
            } else if (fgetc(file) == '1' + (int)delivered) {
                sequence = delivered + 1;
                button = 'A';
            }
            fclose(file);
            if (sequence == delivered + 1) {
                ++delivered;
                ++packet;
                pressed = (unsigned)button;
                ends_at = now + 160;
                fprintf(stderr, "[INPUT-REPLAY] pressed pulse=%u button=%c\n", delivered, button);
            }
        }
    }
    memset(sample, 0, sizeof(*sample));
    sample->dwPacketNumber = packet;
    switch (pressed) {
    case 'A': sample->Gamepad.bAnalogButtons[0] = 255; break;
    case 'B': sample->Gamepad.bAnalogButtons[1] = 255; break;
    case 'U': sample->Gamepad.wButtons = XBOX_GAMEPAD_DPAD_UP; break;
    case 'D': sample->Gamepad.wButtons = XBOX_GAMEPAD_DPAD_DOWN; break;
    case 'L': sample->Gamepad.wButtons = XBOX_GAMEPAD_DPAD_LEFT; break;
    case 'R': sample->Gamepad.wButtons = XBOX_GAMEPAD_DPAD_RIGHT; break;
    }
    return 0;
}
"""


def instrument_input(raw):
    anchor = b"static uint32_t native_input_connected(void) {"
    assert raw.count(anchor) == 1
    raw = raw.replace(b"xbox_InputGetState(", b"native_input_sample(")
    return raw.replace(anchor, REPLAY + b"\n" + anchor)
