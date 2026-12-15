/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's CHANGE ON (PATTERNS' sheet; seq.c settings_pat_q): a pattern picked while playing starts at the end
 * of the loop (LOOP, as always), on the next bar line (BAR) or phrase line (PHRASE, FORM's PHRASE bars), counted from
 * PLAY; saved with the settings. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-70s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

/* track 0: 6 steps of 1/16 (a bar is 16), pattern 1 waiting after step 2; the steps played until it starts */
static uint32_t switch_after(uint32_t q)
{
    track_t *t = &trk[0];
    uint32_t period, n;
    ui_power_on();
    settings_pat_q = (uint8_t)q;
    track_defaults_steps(t);
    t->p[P_SLEN] = 6;
    pattern_request(t, 1);
    t->p[P_SLEN] = 6;
    pattern_request(t, 0);
    seq_start();
    events_block(32);
    period = seq_div_samples(t->p[P_SDIV]);
    units_block(period);
    pattern_request(t, 1);
    for (n = 1; n < 600u && t->pattern != 1u; n++) units_block(period);
    seq_stop();
    return n;
}

int main(void)
{
    uint32_t n;
    char line[96];
    n = switch_after(PQ_LOOP);
    snprintf(line, sizeof line, "LOOP: at the end of its 6 steps (step %u)", (unsigned)n + 1u);
    mcheck(line, n == 6u);
    n = switch_after(PQ_BAR);
    snprintf(line, sizeof line, "BAR: on the bar line, step 17 (step %u)", (unsigned)n + 1u);
    mcheck(line, n == 16u && trk[0].pattern == 1u);
    tessera.fc_phrase = 1;
    n = switch_after(PQ_PHRASE);
    snprintf(line, sizeof line, "PHRASE (%u bars): on its line (step %u)", (unsigned)fc_bars(), (unsigned)n + 1u);
    mcheck(line, n == 16u * fc_bars());
    {
        persist_t p;
        memset(&p, 0, sizeof p);
        settings_pat_q = PQ_PHRASE;
        settings_export(&p);
        settings_pat_q = 0;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("PHRASE saved and back", settings_pat_q == PQ_PHRASE);
        memset(&p, 0, sizeof p);
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("untagged: LOOP", settings_pat_q == PQ_LOOP);
    }
    {
        char b[16];
        settings_pat_q = PQ_LOOP;
        pq_t(1), pq_t(1), pq_t(1), pq_v(b);
        mcheck("its row: Loop, Bar, Phrase (stops there)", str_eq(b, "Phrase"));
    }
    printf("%s\n", mfails ? "TM PATQ TEST FAILED" : "tm patq test passed");
    return mfails != 0;
}
