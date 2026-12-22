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
 * Dev switch TERRA_TEST_LOAD=<id> loads that test at the start.
 */

bool TestPlanAny(void);
/* Draws the page; true if a test failed and wants a bug report. */
bool TestPlanPage(void);
/* Between two frames of the game: loads the chosen test. True once it is loaded. */
bool TestPlanPoll(void);
/* The test loaded last, "" = none. */
const char *TestPlanCurrent(void);

#endif
