/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "death.h"

#include "stage.h"
#include "audio.h"
#include "io.h"
#include "lz4.h"
#include "mem.h"
#include "pad.h"
#include "timer.h"
#include "trans.h"

#define DEATH_STEP    FIXED_DEC(1,12) //Time per animation step
#define DEATH_NOART   FIXED_DEC(25,10) //Time before the retry music without an animation
#define DEATH_CONFIRM FIXED_DEC(16,10) //Time between choosing to retry and the transition

#define DEATH_FRAME_MAX 0x8400

//Animation file
typedef struct
{
	u8 frames;
	u8 steps[3]; //Losing, waiting, retry
	s16 focus_x, focus_y; //From the character's position
	u16 scale; //1024 is one texel per stage pixel
	u16 pad;
	u8 step[0];
} DeathArc;

typedef struct
{
	u32 pos;
	u16 w, h;
	s16 x, y;
} DeathFrame;

StageOverlay_Death stageoverlay_death;

static struct
{
	const StageDeath *def;
	
	//Animation file, read in the background
	DeathArc *arc;
	u32 *unpack;
	CdlFILE file;
	size_t sects, sects_read;
	boolean reading;
	
	//Animation state
	Gfx_Tex tex;
	const DeathFrame *frame;
	u8 anim, step;
	fixed_t time;
	
	boolean mus;
	boolean decided;
} death;

static const char *death_sfx; //Sounds that are in SPU RAM

static const StageDeath *Death_GetDef(void)
{
	if (stageoverlay_death != NULL)
		return stageoverlay_death();
	
	static const StageDeath death_bf = {
		"\\DEATH\\BF.DTH;1", "\\DEATH\\OVER.MUS;1", "\\DEATH\\BF.SFX;1", 1
	};
	static const StageDeath death_noart = {
		NULL, "\\DEATH\\OVER.MUS;1", "\\DEATH\\BF.SFX;1", 1
	};
	if (stage.player_state[0].character == stage.player && !(stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_3))
		return &death_bf;
	return &death_noart;
}

void Death_Load(void)
{
	memset(&death, 0, sizeof(death));
	
	//Keep the sounds in SPU RAM, so that they play right away
	const char *sfx = (stage.mode < StageMode_2P) ? Death_GetDef()->sfx : NULL;
	if (sfx == NULL || sfx == death_sfx)
		return;
	
	IO_Data data = IO_Read(sfx);
	Audio_LoadSfx(data);
	Mem_Free(data);
	death_sfx = sfx;
}

void Death_Free(void)
{
	//Let the drive finish
	if (death.reading)
		CdReadSync(0, NULL);
	Mem_Free(death.unpack);
	Mem_Free(death.arc);
	memset(&death, 0, sizeof(death));
}

void Death_Start(void)
{
	//Stop the song and play the losing sound
	Audio_StopMus();
	
	death.def = Death_GetDef();
	if (death.def->sfx != NULL)
		Audio_PlaySfx(death.def->sound);
	
	//Start reading the animation
	if (death.def->arc != NULL)
	{
		IO_FindFile(&death.file, death.def->arc);
		death.sects = (death.file.size + 0x7FF) >> 11;
		death.arc = Mem_Alloc(death.sects << 11);
		death.unpack = Mem_Alloc(DEATH_FRAME_MAX);
		if (death.arc != NULL && death.unpack != NULL)
		{
			CdReadyCallback(NULL);
			CdControlB(CdlSetloc, (u8*)&death.file.pos, NULL);
			CdReadRetry(death.sects, (u32*)death.arc, CdlModeSpeed, 5);
			death.reading = true;
		}
		else
		{
			//Not enough memory, do without
			Mem_Free(death.arc);
			death.arc = NULL;
		}
	}
	
	//Only the player is left
	Gfx_SetClear(0, 0, 0);
	ObjectList_Free(&stage.objlist_splash);
	ObjectList_Free(&stage.objlist_fg);
	ObjectList_Free(&stage.objlist_bg);
	stage.bump = stage.sbump = FIXED_UNIT;
	stage.flag = 0;
	stage.state = StageState_DeadLoad;
}

static void Death_Read(void)
{
	if (!death.reading)
		return;
	
	int left = CdReadSync(1, NULL);
	if (left < 0)
	{
		//Read error, start again and wait for it this time
		CdReadBreak();
		IO_ReadSectors(CdPosToInt(&death.file.pos), death.sects, (IO_Data)death.arc);
		left = 0;
	}
	death.sects_read = death.sects - left;
	if (left == 0)
		death.reading = false;
}

static const DeathFrame *Death_GetFrame(u8 anim, u8 step)
{
	//Get frame for this step, or NULL if it hasn't been read yet
	DeathArc *arc = death.arc;
	size_t end = death.sects_read << 11;
	if (arc == NULL || end == 0)
		return NULL;
	
	for (u8 i = 0; i < anim; i++)
		step += arc->steps[i];
	const DeathFrame *frames = (const DeathFrame*)(arc->step + ((arc->steps[0] + arc->steps[1] + arc->steps[2] + 3) & ~3));
	const DeathFrame *frame = &frames[arc->step[step]];
	
	size_t frame_end = (frame == &frames[arc->frames - 1]) ? death.file.size : frame[1].pos;
	return (frame_end <= end) ? frame : NULL;
}

static void Death_SetFrame(const DeathFrame *frame)
{
	if (frame == NULL || frame == death.frame)
		return;
	if (Lz4_Unpack((const u8*)death.arc + frame->pos, (u8*)death.unpack, DEATH_FRAME_MAX) == 0)
		return;
	Gfx_LoadTex(&death.tex, (IO_Data)death.unpack, 0);
	death.frame = frame;
}

static boolean Death_Animate(boolean loop)
{
	//Step animation, returns if it has ended
	death.time += (timer_dt > DEATH_STEP) ? DEATH_STEP : timer_dt;
	if (death.arc == NULL)
		return death.time >= DEATH_NOART;
	if (death.time >= DEATH_STEP)
	{
		u8 next = death.step + 1;
		if (next >= death.arc->steps[death.anim])
		{
			if (!loop)
				return true;
			next = 0;
		}
		
		//Hold the last frame if the next one hasn't been read yet
		const DeathFrame *frame = Death_GetFrame(death.anim, next);
		if (frame == NULL)
		{
			death.time = DEATH_STEP;
			return false;
		}
		Death_SetFrame(frame);
		death.step = next;
		death.time -= DEATH_STEP;
	}
	return false;
}

static void Death_SetAnim(u8 anim)
{
	death.anim = anim;
	death.step = 0;
	death.time = 0;
	Death_SetFrame(Death_GetFrame(anim, 0));
}

void Death_Tick(void)
{
	Character *player = stage.player_state[0].character;
	
	Death_Read();
	
	//Start buffering the retry music once the drive is free
	if (!death.reading && !death.mus && death.def->mus != NULL)
	{
		Audio_LoadMus(death.def->mus);
		death.mus = true;
	}
	
	switch (stage.state)
	{
		case StageState_DeadLoad:
		{
			//Wait for the first frame, holding the player's last pose
			if (death.def->arc != NULL && death.arc != NULL)
			{
				const DeathFrame *frame = Death_GetFrame(0, 0);
				if (frame == NULL)
					break;
				Death_SetAnim(0);
				
				//Focus on the player
				stage.camera.tx = player->x + ((fixed_t)death.arc->focus_x << FIXED_SHIFT);
				stage.camera.ty = player->y + ((fixed_t)death.arc->focus_y << FIXED_SHIFT);
			}
			else
			{
				stage.camera.tx = player->x + player->focus_x;
				stage.camera.ty = player->y + player->focus_y;
			}
			stage.camera.tz = player->focus_zoom;
			if (stage.camera.tz > FIXED_UNIT)
				stage.camera.tz = FIXED_UNIT;
			stage.camera.td = FIXED_UNIT / 24;
			stage.state = StageState_DeadDrop;
			break;
		}
		case StageState_DeadDrop:
		{
			//Losing animation
			if ((Death_Animate(false) && !death.reading) || (!death.reading && (pad_state.press & PAD_START)))
			{
				if (death.mus)
				{
					Audio_PlayMus(true);
					Audio_SetVolume(0, 0x3FFF, 0x0000);
					Audio_SetVolume(1, 0x0000, 0x3FFF);
				}
				Death_SetAnim(1);
				stage.state = StageState_DeadRetry;
			}
			break;
		}
		case StageState_DeadRetry:
		{
			//Wait for the player to choose
			Death_Animate(true);
			if (!Trans_Idle())
				break;
			if (pad_state.press & (PAD_START | PAD_CROSS))
			{
				Audio_StopMus();
				if (death.def->sfx != NULL)
					Audio_PlaySfx(0);
				Death_SetAnim(2);
				death.time = 0;
				stage.interp_time = DEATH_CONFIRM;
				stage.state = StageState_DeadDecide;
			}
			else if (pad_state.press & PAD_CIRCLE)
			{
				stage.trans = StageTrans_Menu;
				Trans_Start();
			}
			break;
		}
		case StageState_DeadDecide:
		{
			//Restart the song
			if (death.arc != NULL)
				Death_Animate(false);
			if (!death.decided && (stage.interp_time -= timer_dt) <= 0)
			{
				death.decided = true;
				stage.trans = StageTrans_Reload;
				Trans_Start();
			}
			break;
		}
		default:
			break;
	}
	
	//Move camera
	if (stage.state != StageState_DeadLoad)
	{
		stage.camera.x += FIXED_MUL(stage.camera.tx - stage.camera.x, stage.camera.td);
		stage.camera.y += FIXED_MUL(stage.camera.ty - stage.camera.y, stage.camera.td);
		stage.camera.zoom += FIXED_MUL(stage.camera.tz - stage.camera.zoom, stage.camera.td);
	}
	stage.camera.bzoom = stage.camera.zoom;
	
	//Draw the player
	if (death.frame != NULL)
	{
		fixed_t scale = death.arc->scale;
		RECT src = {0, 0, death.frame->w, death.frame->h};
		RECT_FIXED dst = {
			player->x + ((fixed_t)death.frame->x << FIXED_SHIFT) - stage.camera.x,
			player->y + ((fixed_t)death.frame->y << FIXED_SHIFT) - stage.camera.y,
			src.w * scale,
			src.h * scale
		};
		Stage_DrawTex(&death.tex, &src, &dst, stage.camera.bzoom);
	}
	else
	{
		//Freeze the player's normal animation
		fixed_t dt = timer_dt;
		timer_dt = 0;
		player->tick(player);
		timer_dt = dt;
	}
}
