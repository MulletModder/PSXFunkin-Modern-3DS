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
#include "talk/talk.h"

//Cutscenes, in the order they play in
#define SCENE_END   (1 << 0) //After the song
#define SCENE_STORY (1 << 1) //Only in Story Mode
#define SCENE_COIN  (1 << 2) //Either this one or the next one
#define SCENE_TALK  (1 << 3) //A conversation instead of a video

static const struct
{
	u8 stage, flags;
	char file[8];
} scenes[] = {
	//Week 3
	{StageId_M_W3P_pico,        SCENE_COIN,               "PICO1"},
	{StageId_M_W3P_pico,        0,                        "PICO2"},
	{StageId_M_W3P_philly_nice, SCENE_COIN,               "PICO1"},
	{StageId_M_W3P_philly_nice, 0,                        "PICO2"},
	{StageId_M_W3P_blammed,     SCENE_COIN,               "PICO1"},
	{StageId_M_W3P_blammed,     0,                        "PICO2"},
	//Week 5
	{StageId_M_W5E_eggnog,      SCENE_END,                "SANTA"},
	{StageId_M_W5H_winter_horrorland, 0,                  "HORROR"},
	//Week 6
	{StageId_6_1,               SCENE_STORY | SCENE_TALK, "SENPAI"},
	{StageId_6_2,               SCENE_STORY | SCENE_TALK, "ROSES"},
	{StageId_6_3,               SCENE_STORY,              "CRAZY"},
	{StageId_6_3,               SCENE_STORY | SCENE_TALK, "THORNS"},
	{StageId_M_W6P_senpai,      SCENE_TALK,               "SENPAIP"},
	{StageId_M_W6PR_roses,      SCENE_TALK,               "ROSESP"},
	//Week 7
	{StageId_M_W7_ugh,          SCENE_STORY,              "UGH"},
	{StageId_M_W7_guns,         SCENE_STORY,              "GUNS"},
	{StageId_M_W7S_stress,      SCENE_STORY,              "STRESS"},
	{StageId_M_W7PS_stress,     0,                        "STRESSP"},
	{StageId_M_W7PS_stress,     SCENE_END,                "TANKEND"},
	//Weekend 1
	{StageId_M_WK_darnell,      SCENE_STORY,              "DARNELL"},
	{StageId_M_WK_darnell,      SCENE_STORY,              "CAN"},
	{StageId_M_WK_2hot,         SCENE_STORY | SCENE_END,  "2HOT"},
	{StageId_M_WKZ_blazin,      SCENE_STORY | SCENE_END,  "BLAZIN"},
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
	enum { Loaded_None, Loaded_Movie, Loaded_Talk } loaded = Loaded_None;
	for (u8 i = 0; i < COUNT_OF(scenes); i++)
	{
		if (!Cutscene_Match(i, stage, end, story))
			continue;
		
		//Choose between two versions, the other one is right after it
		u8 scene = i;
		if (scenes[i].flags & SCENE_COIN)
		{
			i++;
			if (frame_count & 1)
				scene = i;
		}
		
		char path[24];
		if (scenes[scene].flags & SCENE_TALK)
		{
			if (loaded != Loaded_Talk)
				Overlay_Load("\\TALK\\TALK.EXE;1");
			loaded = Loaded_Talk;
			sprintf(path, "\\TALK\\%s.TLK;1", scenes[scene].file);
			Talk_Run(path);
		}
		else
		{
			if (loaded != Loaded_Movie)
				Overlay_Load("\\MOVIE\\MOVIE.EXE;1");
			loaded = Loaded_Movie;
			sprintf(path, "\\MOVIE\\%s.STR;1", scenes[scene].file);
			Movie_Run(path);
		}
	}
	if (loaded != Loaded_None)
		Timer_Reset();
}
