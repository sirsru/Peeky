#include <stdio.h>
#include <stdlib.h>

#include "common/common.h"

// This stupid ass solution requires this stupid chud block to be in every stupid chud file that my stupid chud self wrote
// fuck my stupid chud life. Like I spent my weekend doing bs for this chud project nobody will use TwT like nobody will read this comment either
// log the stupid chud progress
// copy pasting is fun!
// Like I dont even need to do this progress thing, but Im too lazy to write the code for something actually useful
// guess what? Its the same code block once again!11!
static int prog_last = -1;
void progress_at(long done, long total) {
    if (total <= 0) return; // genuinely slime me out vro
    if (done < 0) done = 0;
    if (done > total) done = total;
    int pct = (int)(done * 100 / total);
    if (pct == prog_last) return;
    prog_last = pct;
    if (!getenv("PEEKY_PROGRESS")) return;
    fprintf(stderr, "PROGRESS %ld %ld\n", done, total);
    fflush(stderr);
}
