/* The entries of random fix in the place of the random job's two calls that flag its slot. The job holds its sound in R7,
 * which a call keeps: it goes on as the second argument. R0 is the slot. */
.text
.align 2
.global random_fix_synth
.type random_fix_synth, STT_FUNC
random_fix_synth:
    R1 = R7;
    P1.H = random_fix_synth_do;
    P1.L = random_fix_synth_do;
    JUMP (P1);
.size random_fix_synth, .-random_fix_synth

.global random_fix_drum
.type random_fix_drum, STT_FUNC
random_fix_drum:
    R1 = R7;
    P1.H = random_fix_drum_do;
    P1.L = random_fix_drum_do;
    JUMP (P1);
.size random_fix_drum, .-random_fix_drum
