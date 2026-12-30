/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "cutscene.h"

#include "stage.h"
#include "main.h"
#include "random.h"
#include "timer.h"

#include "movie/movie.h"

//Cutscenes, in the order they play in
#define SCENE_END   (1 << 0) //After the song
#define SCENE_STORY (1 << 1) //Only in Story Mode
#define SCENE_COIN  (1 << 2) //Either this one or the next one

static const struct
{
	u8 stage, flags;
	char file[8];
} scenes[] = {
	{StageId_M_WK_darnell,   SCENE_STORY,             "DARNELL"},
	{StageId_M_WK_2hot,      SCENE_STORY | SCENE_END, "2HOT"},
	{StageId_M_WKZ_blazin,   SCENE_STORY | SCENE_END, "BLAZIN"},
	{StageId_M_W7_ugh,       SCENE_STORY,             "UGH"},
	{StageId_M_W7_guns,      SCENE_STORY,             "GUNS"},
	{StageId_M_W7S_stress,   SCENE_STORY,             "STRESS"},
	{StageId_M_W7PS_stress,  0,                       "STRESSP"},
};

static boolean Cutscene_Match(u8 i, u8 stage, boolean end, boolean story)
{
	return scenes[i].stage == stage &&
	       ((scenes[i].flags & SCENE_END) != 0) == end &&
	       (story || !(scenes[i].flags & SCENE_STORY));
}

boolean Cutscene_Has(u8 stage, boolean end, boolean story)
{
	for (u8 i = 0; i < COUNT_OF(scenes); i++)
		if (Cutscene_Match(i, stage, end, story))
			return true;
	return false;
}

void Cutscene_Play(u8 stage, boolean end, boolean story)
{
	boolean loaded = false;
	for (u8 i = 0; i < COUNT_OF(scenes); i++)
	{
		if (!Cutscene_Match(i, stage, end, story))
			continue;
		if (!loaded)
			Overlay_Load("\\MOVIE\\MOVIE.EXE;1");
		loaded = true;
		
		char path[24];
		sprintf(path, "\\MOVIE\\%s.STR;1", scenes[i].file);
		if (scenes[i].flags & SCENE_COIN)
		{
			//The other one is right after it
			if (frame_count & 1)
				sprintf(path, "\\MOVIE\\%s.STR;1", scenes[i + 1].file);
			i++;
		}
		Movie_Run(path);
	}
	if (loaded)
		Timer_Reset();
}
