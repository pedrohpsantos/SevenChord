#include "sc_tone.h"
#include "test_util.h"

static int duty(uint32_t word)
{
    int bits = 0;
    while (word) {
        bits += (int)(word & 1u);
        word >>= 1;
    }
    return bits;
}

static int sample_level(sc_tone_t *tone)
{
    uint32_t frame[2];
    sc_tone_frame(tone, frame);
    return duty(frame[0]) + duty(frame[1]);
}

static void check_spectrum(sc_tone_t *tone, const float hz[3])
{
    double re[3] = {0}, im[3] = {0};
    for (int i = 0; i < 2048; ++i) {
        double sample = sample_level(tone) - 32;
        for (int v = 0; v < 3; ++v) {
            double phase = 6.283185307179586 * (double)hz[v] * i / SC_TONE_RATE;
            re[v] += sample * cos(phase);
            im[v] += sample * sin(phase);
        }
    }
    for (int v = 0; v < 3; ++v) {
        CHECK(hypot(re[v], im[v]) / 2048.0 > 1.4);
    }
}

/* Measure one bin on the decoded pin waveform. 750 Hz has 64 samples per cycle. */
static double partial(sc_tone_t *tone, unsigned harmonic)
{
    double re = 0, im = 0;
    for (unsigned i = 0; i < 1024; ++i) {
        double phase = 6.283185307179586 * harmonic * i / 64.0;
        double level = sample_level(tone) - 32;
        re += level * cos(phase);
        im += level * sin(phase);
    }
    return hypot(re, im) / 512.0;
}

static void check_piano(void)
{
    sc_tone_t piano = {.piano = true};
    const float solo[] = {750, 0, 0};
    sc_tone_set(&piano, solo, 127);
    for (unsigned i = 0; i < SC_TONE_RAMP; ++i)
        sample_level(&piano);
    sc_tone_t copy = piano;
    double initial_body = partial(&copy, 1);
    double initial_brightness = partial(&piano, 2);
    for (unsigned i = 0; i < SC_TONE_RATE / 2; ++i)
        sample_level(&piano);
    copy = piano;
    double held_body = partial(&copy, 1);
    double held_brightness = partial(&piano, 2);
    CHECK(initial_brightness > 2.0 && held_brightness < initial_brightness / 8);
    CHECK(held_body > 6.0 && held_body < initial_body * 0.9);
    printf("Piano PWM amplitudes at attack and 0.5 s: fundamental %.2f / %.2f, second %.2f / %.2f\n", initial_body,
           held_body, initial_brightness, held_brightness);
    sc_tone_set(&piano, solo, 120);
    CHECK(partial(&piano, 2) < initial_brightness / 8);
    sc_tone_set(&piano, (float[]){0, 0, 0}, 127);
    for (unsigned i = 0; i < 2048; ++i)
        sample_level(&piano);
    CHECK(sample_level(&piano) == 0);
    sc_tone_set(&piano, solo, 127);
    CHECK(partial(&piano, 2) > 2.0);
    const float major[] = {523.251f, 659.255f, 783.991f};
    sc_tone_set(&piano, major, 127);
    check_spectrum(&piano, major);
}

int main(void)
{
    sc_tone_t tone = {0};
    const float major[] = {261.626f, 329.628f, 391.995f};
    const float minor[] = {261.626f, 311.127f, 391.995f};
    const float rest[] = {0, 0, 0};
    CHECK(sample_level(&tone) == 0);
    sc_tone_set(&tone, major, 112);
    check_spectrum(&tone, major);
    check_spectrum(&tone, major);
    sc_tone_set(&tone, minor, 112);
    check_spectrum(&tone, minor);
    sc_tone_set(&tone, (float[]){440, 0, 0}, 127);
    int min = 64, max = 0;
    for (int i = 0; i < 1024; ++i) {
        int level = sample_level(&tone);
        if (level < min)
            min = level;
        if (level > max)
            max = level;
    }
    CHECK(min <= 1 && max >= 63);
    sc_tone_set(&tone, major, 0);
    for (unsigned i = 0; i < SC_TONE_RAMP; ++i) {
        CHECK(sample_level(&tone) <= 64);
    }
    CHECK(sample_level(&tone) == 0);
    sc_tone_set(&tone, rest, 100);
    CHECK(sample_level(&tone) == 0);
    sc_tone_set(&tone, (float[]){750, 0, 0}, 127);
    CHECK(sample_level(&tone) <= 1);
    for (unsigned i = 0; i < SC_TONE_RAMP; ++i)
        sample_level(&tone);
    double fundamental = 0, harmonics = 0;
    for (int h = 1; h <= 8; ++h) {
        double re = 0, im = 0;
        for (int i = 0; i < 1024; ++i) {
            double level = sample_level(&tone) - 32;
            double phase = 6.283185307179586 * h * 750 * i / SC_TONE_RATE;
            re += level * cos(phase);
            im += level * sin(phase);
        }
        double energy = re * re + im * im;
        if (h == 1)
            fundamental = energy;
        else
            harmonics += energy;
    }
    CHECK(fundamental > 0 && sqrt(harmonics / fundamental) < 0.06);
    printf("Digital harmonic ratio, 750 Hz at full volume: %.2f %%\n", 100.0 * sqrt(harmonics / fundamental));
    sc_tone_set(&tone, (float[]){750, 0, 0}, 64);
    for (unsigned i = 0; i < SC_TONE_RAMP; ++i)
        sample_level(&tone);
    int peak = 0;
    for (int i = 0; i < 128; i++) {
        int level = sample_level(&tone);
        if (level > peak)
            peak = level;
    }
    CHECK(peak >= 31 && peak <= 33);
    sc_tone_t original = {0}, projected = {.projection = true};
    sc_tone_set(&original, major, 127);
    sc_tone_set(&projected, major, 127);
    double before = 0, after = 0;
    for (unsigned i = 0; i < SC_TONE_RATE + 1024; ++i) {
        int a = sample_level(&original) - 32, b = sample_level(&projected) - 32;
        if (i >= 1024) {
            before += a * a;
            after += b * b;
        }
    }
    double db = 10.0 * log10(after / before);
    printf("C major, same pitches and volume, decoded AC RMS gain: %.2f dB\n", db);
    CHECK(db > 2.0);
    sc_tone_set(&projected, rest, 127);
    for (unsigned i = 0; i < SC_TONE_RAMP + 2 * SC_TONE_BLOCK; ++i)
        sample_level(&projected);
    CHECK(sample_level(&projected) == 0);
    sc_tone_set(&projected, (float[]){750, 0, 0}, 64);
    for (unsigned i = 0; i < SC_TONE_RAMP + 2 * SC_TONE_BLOCK; ++i)
        sample_level(&projected);
    for (unsigned i = 0; i < 128; ++i)
        CHECK(sample_level(&projected) <= 33);
    // Same pitch, fixed starting phase and volume; measure AC energy for one second.
    const float voices[][3] = {{523.251f, 0, 0}, {523.251f, 659.255f, 783.991f}};
    for (unsigned n = 0; n < 2; ++n) {
        sc_tone_t speaker = {.projection = true};
        sc_tone_set(&speaker, voices[n], 127);
        double energy = 0;
        for (unsigned i = 0; i < SC_TONE_RATE + 1024; ++i) {
            int level = sample_level(&speaker) - 32;
            if (i >= 1024)
                energy += level * level;
        }
        double rms = sqrt(energy / SC_TONE_RATE);
        printf("Speaker C5 %s RMS in PWM steps: %.3f\n", n ? "triad" : "solo", rms);
        CHECK(rms > (n ? 19.0 : 26.0));
        if (n)
            check_spectrum(&speaker, voices[n]);
    }
    check_piano();
    TEST_FINISH();
}
