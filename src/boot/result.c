/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "result.h"

#include "stage.h"
#include "main.h"
#include "timer.h"

#include "results/results.h"

static ResultTally result; //Of all songs of the week so far
static boolean result_ended;

void Result_Clear(void)
{
	memset(&result, 0, sizeof(result));
	result_ended = false;
}

void Result_Start(void)
{
	result_ended = false;
}

void Result_Song(void)
{
	if (result_ended || stage.mode >= StageMode_2P)
		return;
	result_ended = true;
	
	const PlayerState *state = &stage.player_state[0];
	if (state->score > 0 && state->max_score > 0)
		result.score += (u32)(state->score * stage.max_score / state->max_score) * 10;
	for (u8 i = 0; i < 4; i++)
		result.hits[i] += state->hits[i];
	result.missed += state->missed;
	if (state->max_combo > result.max_combo)
		result.max_combo = state->max_combo;
	result.total += state->max_score / 35;
}

void Result_Show(void)
{
	//Not after leaving a song from the pause menu
	if (!result_ended)
		return;
	result_ended = false;
	
	Overlay_Load("\\RESULTS\\RESULTS.EXE;1");
	Results_Run(&result, stage.stage_id, stage.stage_diff, stage.story);
	Result_Clear();
	Timer_Reset();
}
