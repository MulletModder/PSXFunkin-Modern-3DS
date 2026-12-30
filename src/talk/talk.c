/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  Conversations of week 6, made by tools/fnfimport/talk.py
  A file has the picture of the stage, the frames of the box and the portraits
  cut in pieces that already know their place on the screen, and the words.
*/

#include "talk.h"

#include "boot/gfx.h"
#include "boot/io.h"
#include "boot/audio.h"
#include "boot/font.h"
#include "boot/mem.h"
#include "boot/pad.h"
#include "boot/timer.h"
#include "boot/main.h"

//File format
#define TALK_SCARY (1 << 0) //The other music
#define TALK_BLACK (1 << 1) //Starts by fading in the stage
#define TALK_ANGRY (1 << 2) //Starts with the sound of the angry text box

#define LINE_APPEND (1 << 0) //Goes on with the last line
#define LINE_MUTE   (1 << 1) //Music off
#define LINE_MUSIC  (1 << 2) //Music on again
#define LINE_CLICK  (1 << 3) //Sound of the button

typedef struct { u16 tpage, clut; u8 u, v, w, h; s16 x, y; } TalkPiece;
typedef struct { u16 first, count; } TalkFrame;
typedef struct { u16 first; u8 count, ticks; } TalkAnim;
typedef struct { u8 speaker, box, flags, pad; u16 start, text; } TalkLine;
typedef struct { u16 x, y, w, h; u32 data; } TalkUpload;

typedef struct
{
	u8 lines, flags;
	s16 text_x, text_y;
	u16 pad;
	u8 col[4], shadow[4];
	u32 piece, frame, anim, seq, line, text;
	u32 upload, uploads, pad2;
} TalkFile;

enum { Box_Enter, Box_Speaking, Box_SentenceEnd, Box_Idle, Box_Exit };
enum { Sfx_Text, Sfx_Click, Sfx_Angry };

#define TIME_LETTER FIXED_DEC(5,100)
#define TIME_FADE   FIXED_DEC(2,1)
#define TIME_OUTRO  FIXED_DEC(1,1)

#define ROW_HEIGHT 13

typedef struct
{
	u8 id;
	fixed_t time;
} TalkState;

static const TalkFile *talk;
static FontData talk_font;

static const void *Talk_Get(u32 offset)
{
	return (const u8*)talk + offset;
}

static void Talk_DrawFrame(u8 id, u8 col, boolean blend)
{
	const TalkFrame *frame = (const TalkFrame*)Talk_Get(talk->frame) + id;
	const TalkPiece *piece = (const TalkPiece*)Talk_Get(talk->piece) + frame->first;
	for (u16 i = 0; i < frame->count; i++, piece++)
	{
		Gfx_Tex tex;
		tex.tpage = piece->tpage;
		tex.clut = piece->clut;
		RECT src = {piece->u, piece->v, piece->w, piece->h};
		if (blend)
		{
			if (src.x + src.w > 0xFF)
				src.w = 0xFF - src.x;
			if (src.y + src.h > 0xFF)
				src.h = 0xFF - src.y;
			POINT p[4] = {
				{piece->x,         piece->y},
				{piece->x + src.w, piece->y},
				{piece->x,         piece->y + src.h},
				{piece->x + src.w, piece->y + src.h},
			};
			Gfx_BlendTexArb(&tex, &src, &p[0], &p[1], &p[2], &p[3], 0);
		}
		else
		{
			Gfx_BlitTexCol(&tex, &src, piece->x, piece->y, col, col, col);
		}
	}
}

static void Talk_SetAnim(TalkState *state, u8 id)
{
	state->id = id;
	state->time = 0;
}

static boolean Talk_Ended(const TalkState *state)
{
	const TalkAnim *anim = (const TalkAnim*)Talk_Get(talk->anim) + state->id;
	return FIXED_MUL(state->time, FIXED_DEC(60,1)) >= ((fixed_t)(anim->count * anim->ticks) << FIXED_SHIFT);
}

static void Talk_DrawAnim(TalkState *state, boolean loop, boolean blend)
{
	const TalkAnim *anim = (const TalkAnim*)Talk_Get(talk->anim) + state->id;
	u32 i = (FIXED_MUL(state->time, FIXED_DEC(60,1)) >> FIXED_SHIFT) / anim->ticks;
	if (i >= anim->count)
		i = loop ? (i % anim->count) : (u32)(anim->count - 1);
	Talk_DrawFrame(((const u8*)Talk_Get(talk->seq))[anim->first + i], 0x80, blend);
	state->time += timer_dt;
}

static void Talk_DrawText(const char *text, u32 letters)
{
	s32 y = talk->text_y;
	char row[64];
	while (letters > 0 && *text != '\0')
	{
		//Get this row
		u8 n = 0;
		while (*text != '\0' && *text != '\n' && letters > 0 && n < sizeof(row) - 1)
		{
			row[n++] = *text++;
			letters--;
		}
		row[n] = '\0';
		if (*text == '\n' && letters > 0)
		{
			text++;
			letters--;
		}
		
		//Draw it with its shadow behind it
		talk_font.draw_col(&talk_font, row, talk->text_x, y, FontAlign_Left, talk->col[0] >> 1, talk->col[1] >> 1, talk->col[2] >> 1);
		if (talk->shadow[3])
			talk_font.draw_col(&talk_font, row, talk->text_x + 1, y + 1, FontAlign_Left, talk->shadow[0] >> 1, talk->shadow[1] >> 1, talk->shadow[2] >> 1);
		y += ROW_HEIGHT;
	}
}

static void Talk_DrawStage(fixed_t light, fixed_t veil)
{
	//The game puts BFB3DFD8 over the stage: the stage gets darker, and then that colour is added
	u32 a = (veil * 0xBF) >> FIXED_SHIFT;
	if (a > 0)
	{
		RECT rect = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
		Gfx_BlendRect(&rect, 0xB3 * a / 0xFF, 0xDF * a / 0xFF, 0xD8 * a / 0xFF, 1);
	}
	Talk_DrawFrame(0, (0x80 * light >> FIXED_SHIFT) * (0xFF - a) / 0xFF, false);
}

static void Talk_Volume(fixed_t volume)
{
	Audio_SetVolume(0, 0x3FFF * volume >> FIXED_SHIFT, 0x0000);
	Audio_SetVolume(1, 0x0000, 0x3FFF * volume >> FIXED_SHIFT);
}

static fixed_t Talk_Ramp(fixed_t time, fixed_t length, u8 steps)
{
	//0 to 1, in steps like the game does
	if (time <= 0)
		return 0;
	if (time >= length)
		return FIXED_UNIT;
	return (time * steps / length) * FIXED_UNIT / steps;
}

void Talk_Run(const char *path)
{
	//Load everything
	IO_Data font = IO_Read("\\PAUSE\\FONT.BIN;1");
	IO_Data arial = font + (0x4000 >> 2);
	TIM_IMAGE tim;
	GetTimInfo((u32*)arial, &tim);
	tim.prect->x = 960; //The pictures are to the left of this
	tim.prect->y = 0;
	FontData_Arial(&talk_font, arial);
	Mem_Free(font);
	
	IO_Data sfx = IO_Read("\\TALK\\TALK.SFX;1");
	Audio_LoadSfx(sfx);
	Mem_Free(sfx);
	
	IO_Data data = IO_Read(path);
	talk = (const TalkFile*)data;
	for (u32 i = 0; i < talk->uploads; i++)
	{
		const TalkUpload *upload = (const TalkUpload*)Talk_Get(talk->upload) + i;
		RECT rect = {upload->x, upload->y, upload->w, upload->h};
		LoadImage(&rect, (u32*)Talk_Get(upload->data));
		DrawSync(0);
	}
	
	//The sound of the text box can't start during a transfer
	boolean music = !(talk->flags & TALK_ANGRY);
	if (music)
	{
		Audio_LoadMus((talk->flags & TALK_SCARY) ? "\\TALK\\SCARY.MUS;1" : "\\TALK\\LUNCH.MUS;1");
		Talk_Volume(0);
	}
	
	const TalkLine *line = (const TalkLine*)Talk_Get(talk->line);
	const TalkLine *line_end = line + talk->lines;
	const char *text = NULL;
	
	enum { State_Black, State_Open, State_Speak, State_Idle, State_End } state = music ? State_Black : State_Open;
	TalkState box = {Box_Enter, 0}, speaker = {0, 0};
	u32 letters = 0;
	fixed_t letter_time = 0, veil_time = 0, black_time = 0, end_time = 0, volume = 0;
	boolean loud = music, playing = false;
	
	Gfx_SetClear(0, 0, 0);
	Timer_Reset();
	pad_state.press = 0;
	
	while (1)
	{
		Timer_Tick();
		Pad_Update();
		boolean press = (pad_state.press & (PAD_CROSS | PAD_CIRCLE)) != 0;
		
		//START skips it all
		if ((pad_state.press & PAD_START) && state != State_End)
		{
			state = State_End;
			Talk_SetAnim(&box, Box_Exit);
		}
		
		switch (state)
		{
			case State_Black:
				//The stage appears
				if ((black_time += timer_dt) >= FIXED_DEC(225,100))
					state = State_Open;
				break;
			case State_Open:
				//Start of a line
				if (playing == false)
				{
					playing = true;
					if (music)
						Audio_PlayMus(true);
					else
						Audio_PlaySfx(Sfx_Angry);
					if (line->box != Box_Enter)
						Talk_SetAnim(&box, line->box);
				}
				if (box.id == Box_Enter && !Talk_Ended(&box))
					break;
				if (line->box != Box_Enter)
					Talk_SetAnim(&box, line->box);
				
				if (text == NULL || !(line->flags & LINE_APPEND))
					Talk_SetAnim(&speaker, line->speaker);
				text = (const char*)Talk_Get(talk->text) + line->text;
				letters = line->start;
				letter_time = 0;
				if (line->flags & LINE_MUTE)
				{
					loud = false;
					volume = 0;
				}
				if (line->flags & LINE_MUSIC)
					loud = true;
				state = State_Speak;
				break;
			case State_Speak:
				//Type
				if (press)
					while (text[letters] != '\0')
						letters++;
				letter_time += timer_dt;
				while (letter_time >= TIME_LETTER && text[letters] != '\0')
				{
					letter_time -= TIME_LETTER;
					if (text[letters++] != ' ')
						Audio_PlaySfx(Sfx_Text);
				}
				if (text[letters] == '\0')
				{
					Talk_SetAnim(&box, Box_SentenceEnd);
					state = State_Idle;
				}
				break;
			case State_Idle:
				//Wait for the button
				if (box.id == Box_SentenceEnd && Talk_Ended(&box))
					Talk_SetAnim(&box, Box_Idle);
				if (press)
				{
					if (++line >= line_end)
					{
						state = State_End;
						Talk_SetAnim(&box, Box_Exit);
					}
					else
					{
						if (line->flags & LINE_CLICK)
							Audio_PlaySfx(Sfx_Click);
						state = State_Open;
					}
				}
				break;
			case State_End:
				end_time += timer_dt;
				break;
		}
		if (end_time >= TIME_OUTRO)
			break;
		
		//Fade the music
		if (state == State_End)
			volume = (volume > timer_dt) ? (volume - timer_dt) : 0;
		else if (loud && playing && (volume += timer_dt / 2) > FIXED_UNIT)
			volume = FIXED_UNIT;
		if (music)
			Talk_Volume(volume);
		
		//Draw, from front to back
		fixed_t gone = Talk_Ramp(end_time, TIME_OUTRO, 8);
		if (text != NULL && state != State_End)
			Talk_DrawText(text, letters);
		if (playing && !(box.id == Box_Exit && Talk_Ended(&box)))
			Talk_DrawAnim(&box, box.id == Box_Idle, false);
		if (text != NULL && gone < FIXED_DEC(3,4))
			Talk_DrawAnim(&speaker, false, gone >= FIXED_DEC(3,8));
		
		fixed_t veil = Talk_Ramp(veil_time, TIME_FADE, 10);
		if (playing)
			veil_time += timer_dt;
		Talk_DrawStage(music ? Talk_Ramp(black_time - FIXED_DEC(25,100), TIME_FADE, 12) : FIXED_UNIT, FIXED_MUL(veil, FIXED_UNIT - gone));
		Gfx_Flip();
	}
	
	//Leave a black screen
	for (u8 i = 0; i < 2; i++)
		Gfx_Flip();
	Audio_StopMus();
	Mem_Free(data);
	pad_state.press = 0;
}
