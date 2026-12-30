"""Stage the shared player's per-voice rate and stereo monitor in the host."""
from pathlib import Path
import shutil


def _once(text, anchor, replacement):
    if text.count(anchor) != 1:
        raise ValueError("Unexpected staged APU source at " + anchor[:64])
    return text.replace(anchor, replacement)


def _span(text, first, after, replacement):
    if text.count(first) != 1 or text.count(after) != 1:
        raise ValueError("Unexpected staged APU block at " + first)
    start = text.index(first)
    return text[:start] + replacement + text[text.index(after, start):]


def _voice_processor(vp):
    vp = _once(vp, "static void voice_reset_filters(", """#include "voice_rate.h"
static VoiceRate voice_rates[MCPX_HW_MAX_VOICES];

static void voice_reset_filters(""")
    start = "        voice_reset_filters(d, (uint16_t)selected_handle);"
    vp = _once(vp, start, start + "\n        memset(&voice_rates[selected_handle], 0, sizeof(VoiceRate));")
    reset = "void mcpx_apu_vp_reset(MCPXAPUState *d)\n{"
    vp = _once(vp, reset, reset + "\n    memset(voice_rates, 0, sizeof(voice_rates));")
    # The source fetch includes EBO. Advance the segment only after consuming it.
    vp = _once(vp, "if (cbo >= ebo)", "if (cbo > ebo)")
    start = vp.rindex("/* ===", 0, vp.index("Voice resampling (simplified"))
    stop = vp.index("static void voice_process(", start)
    vp = vp[:start] + '#include "voice_pull.h"\n\n' + vp[stop:]
    return _span(vp, "        for (int sample_count = 0;", "    /* Get volume bins */",
                 """        /* The last fetch can retire a voice. Mix its valid prefix once. */
        int valid = voice_resample(d, v, samples, NUM_SAMPLES_PER_FRAME, rate);
        if (valid <= 0) return;
        memset(samples + valid, 0, (NUM_SAMPLES_PER_FRAME - valid) * sizeof(*samples));
    }

""")


def _stereo_monitor(service):
    if service.count('.publish = publish && !strcmp(publish, "1")') != 1:
        raise ValueError("Expected clean GP service with output mute independent of publication")
    service = _span(service, "/* SUM EVERY MIXBIN", "static void dsp_ack_frame(",
                    '#include "voice_stereo.h"\nstatic TA_Stereo ta_stereo;\n\n')
    init = "void mcpx_apu_dsp_init(MCPXAPUState *d)\n{"
    service = _once(service, init, init + """
    ta_stereo.attenuation = 0;
    fprintf(stderr, "[APU] Voice rate enabled, dry stereo monitor, linked limiter 0.98\\n");""")
    service = _span(service, "    /* Bypass DSP: take mixbin", "    int off = (d->ep_frame_div",
                    "    /* Monitor only. GP input, completion and frame offsets are unchanged. */\n")
    return _span(service, "            /* Bins 2..31", "            /* Clamp to [-1, 1] range */",
                 """            float dry[2], stereo[2], speakers[6];
            for (int b = 0; b < 6; ++b) speakers[b] = mixbins[b][i];
            ta_stereo_pair(&ta_stereo, speakers, 1, dry, stereo);
            float left = stereo[0], right = stereo[1];
""")


def patch_audio(tree):
    """Patch the prepared APU only, before the CMake host build."""
    apu = Path(tree) / "xbox/src/apu"
    vp = apu / "apu_vp.c"
    service = apu / "thirdage_gp_service.c"
    voice_code = _voice_processor(vp.read_text(encoding="utf-8"))
    stereo_code = _stereo_monitor(service.read_text(encoding="utf-8"))
    for name in ("voice_rate.h", "voice_pull.h", "voice_stereo.h"):
        shutil.copyfile(Path(__file__).resolve().parents[1] / 'src' / name, apu / name)
    vp.write_text(voice_code, encoding="utf-8")
    service.write_text(stereo_code, encoding="utf-8")
