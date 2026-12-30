/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "modern.h"

#include "boot/stage.h"
#include "boot/main.h"
#include "boot/mem.h"
#include "boot/timer.h"
#include "boot/modchar.h"
#include "boot/death.h"

//Data files, in the order they are in the overlay file
#define MODERN_LAYERS 5
#define MODERN_EXTRAS 6

enum
{
	Layer_Back,  //Behind everybody
	Layer_Mid,   //Between girlfriend and the singers
	Layer_Front, //In front of everybody
};

typedef struct
{
	s32 x, y, w, h; //w and h are for each page
	u16 scroll;
	u8 cols, rows, where, pad[3];
} ModernLayer;

typedef struct
{
	u8 r, g, b;
	u8 layers, extras, abot, fight;
	u8 extra_where;
	u16 extra_scroll, death;
	s16 abot_x, abot_y;
	s16 extra[MODERN_EXTRAS][2];
	ModernLayer layer[MODERN_LAYERS];
} ModernStage;

typedef struct
{
	u32 chart[StageDiff_Max]; //Offsets from the start of the file, 0 if there is no such difficulty
	u32 events;
	u32 viz;
} ModernSong;

typedef struct
{
	u16 pos;
	u8 type, arg;
} ModernEvent;

static struct
{
	const ModernStage *stage;
	const u8 *charts;
	const ModernEvent *event;
	const u32 *viz;
	fixed_t zoom[2]; //Normal zoom for player and opponent
	
	Gfx_Tex tex_layer[MODERN_LAYERS][4];
	Gfx_Tex tex_abot;
	ModChar *extra;
	
	fixed_t abot_bump;
	u16 combo;
	u8 punch;
} modern;

#define PLAYER   ((ModChar*)stage.player)
#define OPPONENT ((ModChar*)stage.opponent)
#define GF       ((ModChar*)stage.gf)

static const ModernSong *Modern_Song(void)
{
	return (const ModernSong*)modern.charts + stage.stage_def->song;
}

//A-Bot, the speaker Nene sits on
static void ABot_DrawPiece(const RECT *src, fixed_t x, fixed_t y)
{
	RECT_FIXED dst = {
		x - stage.camera.x,
		y - stage.camera.y,
		src->w << FIXED_SHIFT,
		src->h << FIXED_SHIFT
	};
	u8 light = modern.stage->abot;
	Stage_DrawTexCol(&modern.tex_abot, src, &dst, stage.camera.bzoom, light, light, light + (light >> 3) * (light < 0x80));
}

static void ABot_Draw(void)
{
	fixed_t x = FIXED_DEC(modern.stage->abot_x,1);
	fixed_t y = FIXED_DEC(modern.stage->abot_y,1);
	if ((stage.flag & STAGE_FLAG_JUST_STEP) && (stage.song_step & 0x3) == 0)
		modern.abot_bump = FIXED_DEC(3,24);
	
	//Pupils look at who's singing
	static const RECT pupil_src[2] = {{121, 189, 7, 6}, {135, 185, 12, 8}};
	fixed_t look = (stage.cur_section->flag & SECTION_FLAG_OPPFOCUS) ? 0 : FIXED_DEC(2,1);
	ABot_DrawPiece(&pupil_src[0], x + FIXED_DEC(13,1) + look, y + FIXED_DEC(65,1));
	ABot_DrawPiece(&pupil_src[1], x + FIXED_DEC(24,1) + look, y + FIXED_DEC(63,1));
	
	//Bars follow the music
	if (modern.viz != NULL && stage.song_step >= 0 && (u32)stage.song_step < modern.viz[0])
	{
		static const u8 bar_x[8] = {0, 15, 29, 46, 59, 72, 85, 103};
		u32 viz = modern.viz[1 + stage.song_step];
		for (int i = 0; i < 7; i++, viz >>= 3)
		{
			u8 h = (viz & 7) * 9;
			if (h == 0)
				continue;
			RECT bar_src = {bar_x[i], 238 - h, bar_x[i + 1] - bar_x[i], h};
			ABot_DrawPiece(&bar_src, x + FIXED_DEC(50 + bar_x[i],1), y + FIXED_DEC(18 + 54 - h,1));
		}
	}
	
	//Body
	RECT body_src = {0, 0, 204, 91};
	if (modern.abot_bump > 0)
	{
		modern.abot_bump -= timer_dt;
		body_src.y = 91;
	}
	ABot_DrawPiece(&body_src, x, y);
}

//Fighting notes (Blazin')
static void Modern_Fight(u8 fight, boolean hit)
{
	//What the player and the opponent do when the note is hit, and when it's missed
	static const u8 moves[][4] = {
		{ModAnim_Punchlow1, ModAnim_Hitlow,   ModAnim_Hitlow,  ModAnim_Punchlow1},  //punchlow
		{ModAnim_Punchlow1, ModAnim_Block,    ModAnim_Hitlow,  ModAnim_Punchlow1},  //punchlowblocked
		{ModAnim_Punchlow1, ModAnim_Dodge,    ModAnim_Hitlow,  ModAnim_Punchlow1},  //punchlowdodged
		{ModAnim_Punchlow1, ModAnim_Hitspin,  ModAnim_Hitlow,  ModAnim_Punchlow1},  //punchlowspin
		{ModAnim_Punchhigh1, ModAnim_Hithigh, ModAnim_Hithigh, ModAnim_Punchhigh1}, //punchhigh
		{ModAnim_Punchhigh1, ModAnim_Block,   ModAnim_Hithigh, ModAnim_Punchhigh1}, //punchhighblocked
		{ModAnim_Punchhigh1, ModAnim_Dodge,   ModAnim_Hithigh, ModAnim_Punchhigh1}, //punchhighdodged
		{ModAnim_Punchhigh1, ModAnim_Hitspin, ModAnim_Hithigh, ModAnim_Punchhigh1}, //punchhighspin
		{ModAnim_Block, ModAnim_Punchhigh1, ModAnim_Hithigh, ModAnim_Punchhigh1}, //blockhigh
		{ModAnim_Block, ModAnim_Punchlow1,  ModAnim_Hitlow,  ModAnim_Punchlow1},  //blocklow
		{ModAnim_Block, ModAnim_Punchhigh1, ModAnim_Hitspin, ModAnim_Punchhigh1}, //blockspin
		{ModAnim_Dodge, ModAnim_Punchhigh1, ModAnim_Hithigh, ModAnim_Punchhigh1}, //dodgehigh
		{ModAnim_Dodge, ModAnim_Punchlow1,  ModAnim_Hitlow,  ModAnim_Punchlow1},  //dodgelow
		{ModAnim_Dodge, ModAnim_Punchhigh1, ModAnim_Hitspin, ModAnim_Punchhigh1}, //dodgespin
		{ModAnim_Hithigh, ModAnim_Punchhigh1, ModAnim_Hithigh, ModAnim_Punchhigh1}, //hithigh
		{ModAnim_Hitlow,  ModAnim_Punchlow1,  ModAnim_Hitlow,  ModAnim_Punchlow1},  //hitlow
		{ModAnim_Hitspin, ModAnim_Punchhigh1, ModAnim_Hitspin, ModAnim_Punchhigh1}, //hitspin
		{ModAnim_Uppercutprep, CharAnim_Idle,       ModAnim_Hithigh, ModAnim_Punchhigh1}, //picouppercutprep
		{ModAnim_Uppercut,     ModAnim_Uppercuthit, ModAnim_Uppercut, ModAnim_Dodge},     //picouppercut
		{CharAnim_Idle,       ModAnim_Uppercutprep, CharAnim_Idle,       ModAnim_Uppercutprep}, //darnelluppercutprep
		{ModAnim_Uppercuthit, ModAnim_Uppercut,     ModAnim_Uppercuthit, ModAnim_Uppercut},     //darnelluppercut
		{CharAnim_Idle, CharAnim_Idle, CharAnim_Idle, CharAnim_Idle}, //idle
		{ModAnim_Fakeout, ModAnim_Cringe, ModAnim_Hithigh, ModAnim_Punchhigh1}, //fakeout
		{ModAnim_Taunt, ModAnim_Pissed, ModAnim_Hithigh, ModAnim_Punchhigh1},   //taunt
		{ModAnim_Taunt, ModAnim_Pissed, ModAnim_Taunt, ModAnim_Pissed},         //tauntforce
		{CharAnim_Idle, ModAnim_Fakeout, CharAnim_Idle, ModAnim_Fakeout},       //reversefakeout
	};
	if (fight >= COUNT_OF(moves))
		return;
	const u8 *move = moves[fight] + (hit ? 0 : 2);
	
	modern.punch ^= 1;
	for (int i = 0; i < 2; i++)
	{
		//Punch with the other arm every time
		u8 anim = move[i];
		if (anim == ModAnim_Punchhigh1 || anim == ModAnim_Punchlow1)
			anim += modern.punch;
		ModChar_Hold(i ? OPPONENT : PLAYER, anim, 4);
	}
}

static void Modern_Note(u8 anim, boolean hit)
{
	if (anim & NOTE_ANIM_HOOK)
		Modern_Fight(anim & 0x7F, hit);
	else if (anim == ModAnim_Shoot && !hit)
		ModChar_Hold(PLAYER, ModAnim_Shootmiss, 8);
}

//Stage functions
static IO_Data Modern_Read(void)
{
	IO_Data data = Overlay_DataRead();
	if (data == NULL)
	{
		sprintf(error_msg, "[Modern_Read] Out of memory");
		ErrorLock();
	}
	return data;
}

static void Modern_ReadTex(Gfx_Tex *tex)
{
	IO_Data data = Modern_Read();
	Gfx_LoadTex(tex, data, 0);
	Mem_Free(data);
}

static void Modern_StartSong(void)
{
	const ModernSong *song = Modern_Song();
	modern.event = (const ModernEvent*)(modern.charts + song->events);
	modern.viz = (song->viz != 0) ? (const u32*)(modern.charts + song->viz) : NULL;
	modern.combo = 0;
	stage.player->focus_zoom = modern.zoom[0];
	stage.opponent->focus_zoom = modern.zoom[1];
}

static void Modern_Load(void)
{
	memset(&modern, 0, sizeof(modern));
	
	//Load textures first, while there's a lot of free memory
	modern.stage = (const ModernStage*)Modern_Read();
	Modern_ReadTex(&stage.tex_hud0);
	Modern_ReadTex(&stage.tex_hud1);
	for (u8 i = 0; i < modern.stage->layers; i++)
		for (u8 j = 0; j < modern.stage->layer[i].cols * modern.stage->layer[i].rows; j++)
			Modern_ReadTex(&modern.tex_layer[i][j]);
	if (modern.stage->abot)
		Modern_ReadTex(&modern.tex_abot);
	Gfx_SetClear(modern.stage->r, modern.stage->g, modern.stage->b);
	
	//Load charts and characters
	modern.charts = (const u8*)Modern_Read();
	const ModChr *chr[4];
	u32 raw = 0;
	for (u8 i = 0; i < (modern.stage->extras ? 4 : 3); i++)
	{
		chr[i] = (const ModChr*)Modern_Read();
		if (chr[i]->raw > raw)
			raw = chr[i]->raw;
	}
	void *buffer = Mem_Alloc(raw);
	if (buffer == NULL)
	{
		sprintf(error_msg, "[Modern_Load] Out of memory");
		ErrorLock();
	}
	ModChar_SetBuffer(buffer, raw);
	
	stage.player   = (Character*)ModChar_New(chr[0], MODCHAR_PLAYER);
	stage.opponent = (Character*)ModChar_New(chr[1], 0);
	stage.gf       = (Character*)ModChar_New(chr[2], 0);
	if (modern.stage->extras)
		modern.extra = ModChar_New(chr[3], 0);
	modern.zoom[0] = stage.player->focus_zoom;
	modern.zoom[1] = stage.opponent->focus_zoom;
	
	stage.note_hook = Modern_Note;
}

static void Modern_Tick(void)
{
	//Run events
	for (; modern.event->pos != 0xFFFF && stage.note_scroll >= ((fixed_t)modern.event->pos << FIXED_SHIFT); modern.event++)
	{
		switch (modern.event->type)
		{
			case 0:
				ModChar_Hold(PLAYER, modern.event->arg, 6);
				break;
			case 1:
				ModChar_Hold(OPPONENT, modern.event->arg, 6);
				break;
			case 2:
				ModChar_Hold(GF, modern.event->arg, 6);
				break;
			case 3: //Zoom, 64 is normal
			{
				//Don't show the edges of the stage
				u8 zoom = (modern.event->arg < 58) ? 58 : modern.event->arg;
				stage.player->focus_zoom = (modern.zoom[0] * zoom) >> 6;
				stage.opponent->focus_zoom = (modern.zoom[1] * zoom) >> 6;
				break;
			}
		}
	}
	
	//Girlfriend reacts to the combo
	u16 combo = stage.player_state[0].combo;
	if (combo != modern.combo)
	{
		if (combo == 50 || combo == 200)
			ModChar_Hold(GF, ModChar_Has(GF, ModAnim_Combo50) ? ModAnim_Combo50 : CharAnim_UpAlt, 8);
		else if (combo == 0 && modern.combo >= 70)
			ModChar_Hold(GF, ModAnim_Drop70, 12);
		modern.combo = combo;
	}
}

static void Modern_DrawLayers(u8 where)
{
	//Layers are stored front to back
	static const RECT src = {0, 0, 255, 255};
	fixed_t zoom = stage.camera.bzoom;
	
	for (u8 i = 0; i < modern.stage->layers; i++)
	{
		const ModernLayer *layer = &modern.stage->layer[i];
		if (layer->where != where)
			continue;
		
		Gfx_Tex *tex = modern.tex_layer[i];
		fixed_t x = layer->x - FIXED_MUL(stage.camera.x, layer->scroll);
		fixed_t y = layer->y - FIXED_MUL(stage.camera.y, layer->scroll);
		for (u8 r = 0; r < layer->rows; r++)
		{
			for (u8 c = 0; c < layer->cols; c++, tex++)
			{
				//Pages reach a pixel under the next one, so that rounding never leaves a gap
				RECT_FIXED dst = {x + c * layer->w, y + r * layer->h, layer->w + ((c + 1 < layer->cols) ? FIXED_UNIT : 0), layer->h + ((r + 1 < layer->rows) ? FIXED_UNIT : 0)};
				if (FIXED_MUL(dst.x, zoom) < FIXED_DEC(SCREEN_WIDTH2,1) && FIXED_MUL(dst.x + dst.w, zoom) > FIXED_DEC(-SCREEN_WIDTH2,1) &&
				    FIXED_MUL(dst.y, zoom) < FIXED_DEC(SCREEN_HEIGHT2,1) && FIXED_MUL(dst.y + dst.h, zoom) > FIXED_DEC(-SCREEN_HEIGHT2,1))
					Stage_DrawTex(tex, &src, &dst, zoom);
			}
		}
	}
}

static void Modern_DrawExtra(u8 where)
{
	//Things that dance in the background
	if (modern.extra == NULL || modern.stage->extra_where != where)
		return;
	Character *character = &modern.extra->character;
	if ((stage.flag & STAGE_FLAG_JUST_STEP) && (stage.song_step & 0x3) == 0)
		character->set_anim(character, CharAnim_Idle);
	ModChar_Animate(modern.extra);
	
	fixed_t scroll = modern.stage->extra_scroll;
	for (u8 i = 0; i < modern.stage->extras; i++)
		ModChar_Draw(modern.extra,
			FIXED_DEC(modern.stage->extra[i][0],1) - FIXED_MUL(stage.camera.x, scroll),
			FIXED_DEC(modern.stage->extra[i][1],1) - FIXED_MUL(stage.camera.y, scroll),
			stage.camera.bzoom, 0x80, 0x80, 0x80);
}

static void Modern_DrawFG(void)
{
	Modern_DrawExtra(Layer_Front);
	Modern_DrawLayers(Layer_Front);
}

static void Modern_DrawMD(void)
{
	Modern_DrawExtra(Layer_Mid);
	Modern_DrawLayers(Layer_Mid);
}

static void Modern_DrawBG(void)
{
	if (modern.stage->abot)
		ABot_Draw();
	Modern_DrawExtra(Layer_Back);
	Modern_DrawLayers(Layer_Back);
}

static void Modern_Free(void)
{
	Gfx_SetClear(0, 0, 0);
	stage.note_hook = NULL;
}

static const StageDeath *Modern_Death(void)
{
	static const StageDeath deaths[] = {
		{"\\DEATH\\BF.DTH;1",    "\\DEATH\\OVER.MUS;1",   "\\DEATH\\BF.SFX;1",    1},
		{"\\DEATH\\PICO.DTH;1",  "\\DEATH\\OVERP.MUS;1",  "\\DEATH\\PICO.SFX;1",  1},
		{"\\DEATH\\BFP.DTH;1",   "\\DEATH\\OVERX.MUS;1",  "\\DEATH\\BFP.SFX;1",   1},
		{"\\DEATH\\PICOP.DTH;1", "\\DEATH\\OVERXP.MUS;1", "\\DEATH\\PICOP.SFX;1", 1},
	};
	static const StageDeath noart = {NULL, "\\DEATH\\OVER.MUS;1", "\\DEATH\\BF.SFX;1", 1};
	return (stage.player_state[0].character == stage.player) ? &deaths[modern.stage->death] : &noart;
}

static IO_Data Modern_GetChart(void)
{
	//The song starts here too when the next one in Story Mode begins
	Modern_StartSong();
	const ModernSong *song = Modern_Song();
	u32 chart = song->chart[stage.stage_diff];
	if (chart == 0)
		chart = song->chart[song->chart[StageDiff_Hard] ? StageDiff_Hard : StageDiff_Nightmare];
	return (IO_Data)(modern.charts + chart);
}

static boolean Modern_LoadScreen(void)
{
	return false;
}

static boolean Modern_NextStage(void)
{
	if (stage.stage_def->next == 0)
		return false;
	stage.stage_id = stage.stage_def->next;
	return true;
}

void Modern_SetPtr(void)
{
	//Set pointers
	stageoverlay_load = Modern_Load;
	stageoverlay_tick = Modern_Tick;
	stageoverlay_drawbg = Modern_DrawBG;
	stageoverlay_drawmd = Modern_DrawMD;
	stageoverlay_drawfg = Modern_DrawFG;
	stageoverlay_free = Modern_Free;
	stageoverlay_getchart = Modern_GetChart;
	stageoverlay_loadscreen = Modern_LoadScreen;
	stageoverlay_nextstage = Modern_NextStage;
	stageoverlay_death = Modern_Death;
}
