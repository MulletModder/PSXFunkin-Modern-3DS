/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
  The bulk of this code was written by spicyjpeg
  (C) 2021 spicyjpeg
*/

#include "../audio.h"

#include "../timer.h"
#include "../io.h"

//Audio constants
#define SAMPLE_RATE 0x1000 //44100 Hz

#define BUFFER_SIZE (13 << 11) //13 sectors
#define CHUNK_SIZE (BUFFER_SIZE * audio_streamcontext.channels)

#define BUFFER_TIME FIXED_DEC(((BUFFER_SIZE * 28) / 16), 44100)

#define BUFFER_START_ADDR 0x1010

//Sound effects, above everything the music can use
#define SFX_CHANNEL 23
#define SFX_START_ADDR 0x40000
#define SFX_HEADER 64
#define SFX_SAMPLE_RATE 0x800 //22050 Hz

//Music of the pause menu, above the sound effects. The song stays where it is.
#define PAUSE_CHANNEL    8
#define PAUSE_CHANNELS   2
#define PAUSE_START_ADDR (0x80000 - BUFFER_SIZE * PAUSE_CHANNELS * 2)

//SPU registers
typedef struct
{
	u16 vol_left;
	u16 vol_right;
	u16 freq;
	u16 addr;
	u32 adsr_param;
	u16 _reserved;
	u16 loop_addr;
} Audio_SPUChannel;

#define SPU_KEY_ON   *((volatile u32*)0x1f801d88)
#define SPU_KEY_OFF  *((volatile u32*)0x1f801d8c)

#define SPU_CHANNELS    ((volatile Audio_SPUChannel*)0x1f801c00)
#define SPU_RAM_ADDR(x) ((u16)(((u32)(x)) >> 3))

//SPU IRQ helpers
#define SpuIRQDisable() (SPU_CTRL &= ~0x0040)
#define SpuIRQEnable()  (SPU_CTRL &= ~0x0040, SPU_CTRL |= 0x0040)

//Audio streaming
typedef struct
{
	//CD state
	enum
	{
		Audio_StreamState_Stopped,
		Audio_StreamState_Ini,
		Audio_StreamState_Play,
		Audio_StreamState_Playing,
	} state;
	boolean loops;
	
	u32 cd_lba;
	u32 cd_length;
	u32 cd_loop; //Where the music goes on after its end
	u32 cd_pos;
	
	//SPU state
	u32 spu_base; //Where the buffers are
	u8 channel, channels;
	u32 spu_addr;
	u32 spu_pos;
	u32 spu_swap;
	
	//Timing state
	u32 timing_chunk;
	fixed_t timing_pos, timing_start;
} Audio_StreamContext;

static volatile Audio_StreamContext audio_streamcontext;

static u32 read_sector[2048 / 4];

static void Audio_Halt(void);

//The song while the game is paused
static volatile enum
{
	PauseState_None,
	PauseState_Wait, //The song is still reading from the CD
	PauseState_Load, //Reading the first part of the pause music
	PauseState_Play,
} pause_state;

static Audio_StreamContext pause_context;
static const CdlFILE *pause_file;
static fixed_t pause_time;
static u16 pause_wait;
static struct
{
	u16 freq, vol_left, vol_right;
} pause_voice[PAUSE_CHANNEL];

void Audio_StreamIRQ_SPU(void)
{
	//Disable SPU IRQ until we've finished streaming more data
	SpuIRQDisable();
	
	//Don't run if stopped
	if (audio_streamcontext.state == Audio_StreamState_Stopped)
		return;
	
	//Update timing state
	audio_streamcontext.timing_chunk++;
	audio_streamcontext.timing_pos = (audio_streamcontext.timing_chunk << FIXED_SHIFT) * (BUFFER_SIZE / 16) / 1575;
	audio_streamcontext.timing_start = timer_sec;
	
	//Update addresses
	if ((audio_streamcontext.spu_swap ^= 1) != 0)
		audio_streamcontext.spu_addr = audio_streamcontext.spu_base + CHUNK_SIZE;
	else
		audio_streamcontext.spu_addr = audio_streamcontext.spu_base;
	audio_streamcontext.spu_pos = 0;
	
	for (int i = 0; i < audio_streamcontext.channels; i++)
		SPU_CHANNELS[audio_streamcontext.channel + i].loop_addr = SPU_RAM_ADDR(audio_streamcontext.spu_addr + BUFFER_SIZE * i);
	
	//Check for loop
	if (audio_streamcontext.loops)
	{
		//Return to beginning of mus
		if (audio_streamcontext.cd_pos >= audio_streamcontext.cd_length)
		{
			audio_streamcontext.timing_pos = 0;
			audio_streamcontext.cd_pos = audio_streamcontext.cd_loop;
		}
	}
	else
	{
		//Stop playing
		if (audio_streamcontext.cd_pos == audio_streamcontext.cd_length)
		{
			//Continue streaming from CD (wrap to prevent unintended errors)
			CdlLOC pos;
			CdIntToPos(audio_streamcontext.cd_lba, &pos);
			CdControlF(CdlReadN, (u8*)&pos);
			return;
		}
		else if (audio_streamcontext.cd_pos > audio_streamcontext.cd_length)
		{
			//Stop playing (the drive has already been paused)
			Audio_Halt();
			return;
		}
	}
	
	//Continue streaming from CD
	CdlLOC pos;
	CdIntToPos(audio_streamcontext.cd_lba + audio_streamcontext.cd_pos, &pos);
	CdControlF(CdlReadN, (u8*)&pos);
}

void Audio_StreamIRQ_CD(CdlIntrResult event, u8 *payload)
{
	(void)payload;
	
	//Don't run if stopped
	if (audio_streamcontext.state == Audio_StreamState_Stopped)
		return;
	
	//Ignore all events other than a sector being ready
	if (event != CdlDataReady)
		return;
	
	//Fetch the sector that has been read from the drive
	CdGetSector(read_sector, 2048 / 4);
	audio_streamcontext.cd_pos++;
	
	//DMA to SPU
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(audio_streamcontext.spu_addr + audio_streamcontext.spu_pos);
	audio_streamcontext.spu_pos += 2048;
	
	SpuWrite(read_sector, 2048);
	
	//Start SPU IRQ if finished reading
	if (audio_streamcontext.spu_pos >= CHUNK_SIZE)
	{
		switch (audio_streamcontext.state)
		{
			case Audio_StreamState_Ini:
			{
				//Update addresses
				audio_streamcontext.spu_addr = audio_streamcontext.spu_base + CHUNK_SIZE;
				audio_streamcontext.spu_swap = 1;
				audio_streamcontext.spu_pos = 0;
				
				//Set state
				audio_streamcontext.state = Audio_StreamState_Play;
				break;
			}
			case Audio_StreamState_Play:
			{
				//Stop and turn on SPU IRQ
				CdControlF(CdlPause, NULL);
				SpuSetIRQAddr(audio_streamcontext.spu_addr);
				SpuIRQEnable();
				
				//Set state
				audio_streamcontext.state = Audio_StreamState_Playing;
				break;
			}
			case Audio_StreamState_Playing:
			{
				//Stop and turn on SPU IRQ
				CdControlF(CdlPause, NULL);
				SpuSetIRQAddr(audio_streamcontext.spu_addr);
				SpuIRQEnable();
				break;
			}
			default:
				break;
		}
	}
}

//Audio interface
void Audio_Init(void)
{
	//Initialize SPU
	SpuInit();
	
	//Set SPU common attributes
	SpuSetCommonMasterVolume(0x3FFF, 0x3FFF);
	
	//Reset context
	audio_streamcontext.timing_start = -1;
}

void Audio_Quit(void)
{
	
}

void Audio_Reset(void)
{
	//Reset SPU
	InterruptCallback(IRQ_SPU, NULL);
	SpuIRQDisable();
	
	//Upload dummy block at end of stream
	u32 dummy_addr = BUFFER_START_ADDR + (CHUNK_SIZE * 2);
	static u8 dummy[64] __attribute__((aligned(4))) = {0, 5};
	
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(dummy_addr);
	SpuWrite((u32*)dummy, sizeof(dummy));
	
	SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
	
	//Reset keys
	for (int i = 0; i < SFX_CHANNEL; i++)
	{
		SPU_CHANNELS[i].vol_left   = 0x0000;
		SPU_CHANNELS[i].vol_right  = 0x0000;
		SPU_CHANNELS[i].addr       = SPU_RAM_ADDR(dummy_addr);
		SPU_CHANNELS[i].freq       = 0;
		SPU_CHANNELS[i].adsr_param = 0x9FC080FF;
	}
	SPU_KEY_OFF = (1 << SFX_CHANNEL) - 1;
	SPU_KEY_ON = (1 << SFX_CHANNEL) - 1;
}

void Audio_LoadMusFile(CdlFILE *file)
{
	//Stop playing mus
	Audio_StopMus();
	
	//Read header
	IO_ReadSectors(CdPosToInt(&file->pos), 1, read_sector);
	audio_streamcontext.channels = *((u8*)read_sector);
	audio_streamcontext.cd_loop = read_sector[1];
	audio_streamcontext.channel = 0;
	audio_streamcontext.spu_base = BUFFER_START_ADDR;
	
	//Reset context
	audio_streamcontext.state = Audio_StreamState_Ini;
	
	audio_streamcontext.timing_chunk = 0;
	audio_streamcontext.timing_pos = 0;
	audio_streamcontext.timing_start = -1;
	
	audio_streamcontext.spu_addr = BUFFER_START_ADDR;
	audio_streamcontext.spu_swap = 0;
	audio_streamcontext.spu_pos = 0;
	
	//Use mus file
	audio_streamcontext.cd_lba = CdPosToInt(&file->pos) + 1;
	audio_streamcontext.cd_length = ((file->size + 2047) >> 11) - 1;
	audio_streamcontext.cd_pos = 0;
	
	//Setup SPU
	Audio_Reset();
	InterruptCallback(IRQ_SPU, Audio_StreamIRQ_SPU);
	
	//Begin streaming from CD
	u8 param[4];
	param[0] = CdlModeSpeed;
	CdControlB(CdlSetmode, param, 0);
	
	CdlLOC pos;
	CdIntToPos(audio_streamcontext.cd_lba + audio_streamcontext.cd_pos, &pos);
	
	CdReadyCallback(Audio_StreamIRQ_CD);
	CdControlF(CdlReadN, (u8*)&pos);
}

void Audio_LoadMus(const char *path)
{
	//Find requested file
	CdlFILE file;
	IO_FindFile(&file, path);
	
	//Load found file
	Audio_LoadMusFile(&file);
}

void Audio_PlayMus(boolean loops)
{
	//Wait for play state
	while (audio_streamcontext.state != Audio_StreamState_Playing)
		__asm__("nop");
	
	//Start timing
	audio_streamcontext.timing_chunk = 0;
	audio_streamcontext.timing_pos = 0;
	audio_streamcontext.timing_start = timer_sec;
	
	//Play keys
	audio_streamcontext.loops = loops;
	
	u16 key_or = 0;
	for (int i = 0; i < audio_streamcontext.channels; i++)
	{
		SPU_CHANNELS[i].addr       = SPU_RAM_ADDR(BUFFER_START_ADDR + BUFFER_SIZE * i);
		SPU_CHANNELS[i].loop_addr  = SPU_CHANNELS[i].addr + SPU_RAM_ADDR(CHUNK_SIZE);
		SPU_CHANNELS[i].freq       = SAMPLE_RATE;
		SPU_CHANNELS[i].adsr_param = 0x9FC080FF;
		key_or |= (1 << i);
	}
	SPU_KEY_ON |= key_or;
}

static void Audio_Halt(void)
{
	//Reset context
	audio_streamcontext.state = Audio_StreamState_Stopped;
	
	//Reset keys
	u32 dummy_addr = BUFFER_START_ADDR + (CHUNK_SIZE * 2);
	
	for (int i = 0; i < SFX_CHANNEL; i++)
	{
		SPU_CHANNELS[i].vol_left   = 0x0000;
		SPU_CHANNELS[i].vol_right  = 0x0000;
		SPU_CHANNELS[i].addr       = SPU_RAM_ADDR(dummy_addr);
		SPU_CHANNELS[i].freq       = 0;
		SPU_CHANNELS[i].adsr_param = 0x9FC080FF;
	}
	SPU_KEY_OFF = (1 << SFX_CHANNEL) - 1;
	SPU_KEY_ON = (1 << SFX_CHANNEL) - 1;
	
	//Reset SPU
	InterruptCallback(IRQ_SPU, NULL);
	SpuIRQDisable();
	
	//Ignore any sectors that are still on their way
	CdReadyCallback(NULL);
}

static void Audio_PauseDrive(void)
{
	//The stream may have just sent a command to the drive. Sending another one
	//before that one is done can lock up the drive, so give it time to finish.
	for (int i = 0; i < 2; i++)
		VSync(0);
	CdSync(0, NULL);
	
	//Pause drive (a sector arriving halfway through sending the command would garble it)
	FastEnterCriticalSection();
	CdControlF(CdlPause, NULL);
	FastExitCriticalSection();
	for (int i = 0; i < 2; i++)
		VSync(0);
	CdSync(0, NULL);
}

void Audio_StopMus(void)
{
	//Stop streaming, also the music of the pause menu
	pause_state = PauseState_None;
	Audio_Halt();
	Audio_PauseDrive();
}

//Pausing: the voices of the song are stopped where they are, so the song goes
//on at the very same sample later. Its buffers and its place on the CD are kept.
void Audio_Pause(const CdlFILE *file)
{
	if (pause_state != PauseState_None)
		return;
	
	for (int i = 0; i < PAUSE_CHANNEL; i++)
	{
		pause_voice[i].freq = SPU_CHANNELS[i].freq;
		pause_voice[i].vol_left = SPU_CHANNELS[i].vol_left;
		pause_voice[i].vol_right = SPU_CHANNELS[i].vol_right;
		SPU_CHANNELS[i].vol_left = 0;
		SPU_CHANNELS[i].vol_right = 0;
		SPU_CHANNELS[i].freq = 0;
	}
	
	pause_file = file;
	pause_time = timer_sec;
	pause_wait = 0;
	pause_state = PauseState_Wait;
}

void Audio_PauseTick(void)
{
	switch (pause_state)
	{
		case PauseState_Wait:
		{
			//Wait until the song has read its part from the CD, and the drive is done
			boolean idle = audio_streamcontext.state == Audio_StreamState_Playing && audio_streamcontext.spu_pos >= CHUNK_SIZE;
			if (!idle || pause_file == NULL || pause_file->size == 0)
			{
				pause_wait = 0;
				break;
			}
			if (++pause_wait < 6 || CdSync(1, NULL) != CdlComplete)
				break;
			
			//Put the song aside
			SpuIRQDisable();
			pause_context = audio_streamcontext;
			
			//Start somewhere in the first half of the pause music
			audio_streamcontext.channel = PAUSE_CHANNEL;
			audio_streamcontext.channels = PAUSE_CHANNELS;
			audio_streamcontext.spu_base = PAUSE_START_ADDR;
			audio_streamcontext.spu_addr = PAUSE_START_ADDR;
			audio_streamcontext.spu_swap = 0;
			audio_streamcontext.spu_pos = 0;
			audio_streamcontext.loops = true;
			audio_streamcontext.cd_loop = 0;
			audio_streamcontext.cd_lba = CdPosToInt((CdlLOC*)&pause_file->pos) + 1;
			audio_streamcontext.cd_length = ((pause_file->size + 2047) >> 11) - 1;
			u32 chunks = audio_streamcontext.cd_length / (CHUNK_SIZE >> 11);
			audio_streamcontext.cd_pos = ((u32)timer_sec % (chunks / 2 + 1)) * (CHUNK_SIZE >> 11);
			audio_streamcontext.state = Audio_StreamState_Ini;
			
			CdlLOC pos;
			CdIntToPos(audio_streamcontext.cd_lba + audio_streamcontext.cd_pos, &pos);
			CdControlF(CdlReadN, (u8*)&pos);
			pause_state = PauseState_Load;
			break;
		}
		case PauseState_Load:
		{
			if (audio_streamcontext.state != Audio_StreamState_Playing)
				break;
			for (int i = 0; i < PAUSE_CHANNELS; i++)
			{
				volatile Audio_SPUChannel *channel = &SPU_CHANNELS[PAUSE_CHANNEL + i];
				channel->vol_left   = 0;
				channel->vol_right  = 0;
				channel->addr       = SPU_RAM_ADDR(PAUSE_START_ADDR + BUFFER_SIZE * i);
				channel->freq       = SAMPLE_RATE;
				channel->adsr_param = 0x9FC080FF;
			}
			SPU_KEY_ON = ((1 << PAUSE_CHANNELS) - 1) << PAUSE_CHANNEL;
			for (int i = 0; i < PAUSE_CHANNELS; i++)
				SPU_CHANNELS[PAUSE_CHANNEL + i].loop_addr = SPU_RAM_ADDR(PAUSE_START_ADDR + CHUNK_SIZE + BUFFER_SIZE * i);
			pause_wait = 0;
			pause_state = PauseState_Play;
			break;
		}
		case PauseState_Play:
		{
			//Fade in
			if (pause_wait < 0x2C00)
			{
				pause_wait += 0x30;
				SPU_CHANNELS[PAUSE_CHANNEL + 0].vol_left  = pause_wait;
				SPU_CHANNELS[PAUSE_CHANNEL + 1].vol_right = pause_wait;
			}
			break;
		}
		default:
			break;
	}
}

void Audio_Resume(void)
{
	if (pause_state == PauseState_None)
		return;
	
	if (pause_state != PauseState_Wait)
	{
		//Stop the pause music
		audio_streamcontext.state = Audio_StreamState_Stopped;
		SpuIRQDisable();
		for (int i = 0; i < PAUSE_CHANNELS; i++)
		{
			SPU_CHANNELS[PAUSE_CHANNEL + i].vol_left  = 0;
			SPU_CHANNELS[PAUSE_CHANNEL + i].vol_right = 0;
			SPU_CHANNELS[PAUSE_CHANNEL + i].freq      = 0;
		}
		SPU_KEY_OFF = ((1 << PAUSE_CHANNELS) - 1) << PAUSE_CHANNEL;
		Audio_PauseDrive();
		
		//Go on with the song
		audio_streamcontext = pause_context;
		SpuSetIRQAddr(audio_streamcontext.spu_addr);
		SpuIRQEnable();
	}
	
	if (audio_streamcontext.timing_start >= 0)
		audio_streamcontext.timing_start += timer_sec - pause_time;
	for (int i = 0; i < PAUSE_CHANNEL; i++)
	{
		SPU_CHANNELS[i].freq = pause_voice[i].freq;
		SPU_CHANNELS[i].vol_left = pause_voice[i].vol_left;
		SPU_CHANNELS[i].vol_right = pause_voice[i].vol_right;
	}
	pause_state = PauseState_None;
}

void Audio_SetVolume(u8 i, u16 vol_left, u16 vol_right)
{
	SPU_CHANNELS[i].vol_left = vol_left;
	SPU_CHANNELS[i].vol_right = vol_right;
}

static u32 sfx_start[SFX_HEADER / 4];

void Audio_LoadSfx(const u32 *data)
{
	//Upload sounds from a file made by funkinsfxpak
	SPU_KEY_OFF = 1 << SFX_CHANNEL;
	memcpy(sfx_start, data, sizeof(sfx_start));
	
	SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
	SpuSetTransferStartAddr(SFX_START_ADDR);
	SpuWrite((u32*)data + SFX_HEADER / 4, sfx_start[SFX_HEADER / 4 - 1]);
	SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
}

void Audio_PlaySfx(u8 i)
{
	//The third sound of a file has a voice of its own, so that the others don't end it
	u8 voice = (i >= 2) ? (SFX_CHANNEL - 1) : SFX_CHANNEL;
	volatile Audio_SPUChannel *channel = &SPU_CHANNELS[voice];
	channel->vol_left   = 0x3FFF;
	channel->vol_right  = 0x3FFF;
	channel->addr       = SPU_RAM_ADDR(SFX_START_ADDR + sfx_start[1 + i]);
	channel->freq       = SFX_SAMPLE_RATE;
	channel->adsr_param = 0x9FC080FF;
	SPU_KEY_ON = 1 << voice;
}

fixed_t Audio_GetTime(void)
{
	if (audio_streamcontext.timing_pos < 0 || audio_streamcontext.timing_start < 0)
		return 0;
	fixed_t dt = timer_sec - audio_streamcontext.timing_start;
	if (dt > BUFFER_TIME)
		return audio_streamcontext.timing_pos + BUFFER_TIME;
	return audio_streamcontext.timing_pos + dt;
}

boolean Audio_IsPlaying(void)
{
	return audio_streamcontext.state != Audio_StreamState_Stopped;
}
