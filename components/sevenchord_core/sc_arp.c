#include "sc_arp.h"

#include "sevenchord_core.h"

void sc_arp_init(sc_arp_t *a, uint16_t step_ms)
{
    if (a == NULL) {
        return;
    }
    a->count = 0;
    a->index = 0;
    a->octave_shift = 0;
    a->phase_ms = 0;
    a->step_ms = (step_ms == 0) ? SC_ARP_DEFAULT_STEP_MS : step_ms;
    a->gate_ms = 0;
    a->just_intonation = false;
}

bool sc_arp_set_octave_shift(sc_arp_t *a, int octaves)
{
    if (a == NULL || octaves < -SC_ARP_MAX_OCTAVE_SHIFT || octaves > SC_ARP_MAX_OCTAVE_SHIFT) {
        return false;
    }
    a->octave_shift = (int8_t)octaves;
    return true;
}

bool sc_arp_set_gate_ms(sc_arp_t *a, uint16_t gate_ms)
{
    if (a == NULL || gate_ms >= a->step_ms) {
        return false;
    }
    a->gate_ms = gate_ms;
    return true;
}

void sc_arp_set_just_intonation(sc_arp_t *a, bool enable)
{
    if (a == NULL) {
        return;
    }
    a->just_intonation = enable;
}

void sc_arp_clear(sc_arp_t *a)
{
    if (a == NULL) {
        return;
    }
    a->count = 0;
    a->index = 0;
    a->phase_ms = 0;
}

void sc_arp_note_on(sc_arp_t *a, uint8_t note)
{
    if (a == NULL || note > 127) {
        return;
    }
    for (uint8_t i = 0; i < a->count; i++) {
        if (a->notes[i] == note) {
            return;
        }
    }
    if (a->count == SC_ARP_MAX_NOTES) {
        for (uint8_t i = 1; i < a->count; i++) {
            a->notes[i - 1] = a->notes[i];
        }
        a->count--;
        if (a->index > 0) {
            a->index--;
        }
    }
    if (a->count == 0) {
        a->index = 0;
        a->phase_ms = 0; /* a new first note sounds at once */
    }
    a->notes[a->count++] = note;
}

void sc_arp_note_off(sc_arp_t *a, uint8_t note)
{
    if (a == NULL) {
        return;
    }
    for (uint8_t i = 0; i < a->count; i++) {
        if (a->notes[i] != note) {
            continue;
        }
        for (uint8_t j = i + 1; j < a->count; j++) {
            a->notes[j - 1] = a->notes[j];
        }
        a->count--;
        if (a->count == 0) {
            a->index = 0;
            a->phase_ms = 0;
        } else if (i < a->index) {
            a->index--;
        } else if (a->index >= a->count) {
            a->index = 0;
        }
        return;
    }
}

static float tuned_note_hz(const sc_arp_t *a)
{
    const uint8_t note = a->notes[a->index];
    if (!a->just_intonation || a->count < 2u) {
        return sc_midi_note_freq_hz(note);
    }
    uint8_t base = a->notes[0];
    for (uint8_t i = 1; i < a->count; i++) {
        if (a->notes[i] < base) {
            base = a->notes[i];
        }
    }
    const unsigned diff = (unsigned)(note - base);
    const unsigned octaves = diff / 12u;
    const unsigned semi = diff % 12u;
    float ratio = 0.0f;
    switch (semi) {
    case 0: ratio = 1.0f; break;
    case 3: ratio = 6.0f / 5.0f; break;
    case 4: ratio = 5.0f / 4.0f; break;
    case 5: ratio = 4.0f / 3.0f; break;
    case 7: ratio = 3.0f / 2.0f; break;
    case 8: ratio = 8.0f / 5.0f; break;
    case 9: ratio = 5.0f / 3.0f; break;
    default: return sc_midi_note_freq_hz(note);
    }
    return sc_midi_note_freq_hz(base) * ratio * (float)(1u << octaves);
}

float sc_arp_tick(sc_arp_t *a, uint32_t dt_ms)
{
    if (a == NULL || a->count == 0) {
        return 0.0f;
    }
    a->phase_ms += dt_ms;
    if (a->phase_ms >= a->step_ms) {
        const uint32_t steps = a->phase_ms / a->step_ms;
        a->phase_ms -= steps * a->step_ms;
        a->index = (uint8_t)((a->index + steps) % a->count);
    }
    if (a->count > 1u && a->gate_ms > 0u && a->phase_ms >= (uint32_t)(a->step_ms - a->gate_ms)) {
        return 0.0f;
    }
    float hz = tuned_note_hz(a);
    for (int8_t s = a->octave_shift; s > 0; s--) {
        hz *= 2.0f;
    }
    for (int8_t s = a->octave_shift; s < 0; s++) {
        hz *= 0.5f;
    }
    return hz;
}

uint8_t sc_arp_current_note(const sc_arp_t *a)
{
    if (a == NULL || a->count == 0) {
        return SC_ARP_NO_NOTE;
    }
    return a->notes[a->index];
}

size_t sc_arp_count(const sc_arp_t *a)
{
    return a == NULL ? 0 : a->count;
}
