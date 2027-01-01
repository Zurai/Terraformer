#ifndef TERRA_TESTPLAN_H
#define TERRA_TESTPLAN_H

/*
 * Test plan (Dev Tools > Test plan): the open tests of a build, each with a save
 * state, what to do and what should happen. As many as there are, next to the
 * numbered save states and never one of them.
 *
 * Only there if the game's folder has testplan/plan.txt, so not in a release. One
 * line per test, separated by tabs:
 *   id, save state in testplan/ (- = none), enemies (- = none, else as in
 *   TERRA_ENEMY_SWAP), group, title, what to do, what should happen
 * "Passed" and "Failed" go to testplan/results.txt: time, id, passed or failed.
 *
 * The player's own game is safe from a test: before the first one it goes to
 * testplan/play/own.sav, and until "Back to my game" everything the game writes (battery
 * save, numbered save states, statistics, skipped checks) goes to testplan/play. So the
 * tests can be in the folder the player plays in. The title screen ends a test: what is
 * started or loaded from there is the player's own again, with the own battery save. If a
 * test was left that way or by closing the game, the title screen offers the way back to
 * own.sav, until the player plays on without it (testplan/play/own.waits).
 *
 * Dev switches: TERRA_TEST_LOAD=<id> loads that test at the start (or after
 * TERRA_TEST_WAIT=<n> frames), TERRA_TEST_BACK=<n> goes back to the own game n frames later.
 */

/* There is a testplan/plan.txt with tests in it. */
bool TestPlanAny(void);
/* Draws the page; true if a test failed and wants a bug report. */
bool TestPlanPage(void);
/* While a test is loaded: a line with the way back, for the top of the menu. */
void TestPlanBar(void);
/* Between two frames of the game: loads the chosen test. True once it is loaded, or the own game is back. */
bool TestPlanPoll(void);
/* The test loaded last, "" = none. */
const char *TestPlanCurrent(void);

#endif
