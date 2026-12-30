/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "../io.h"

#include "../mem.h"
#include "../audio.h"
#include "../main.h"

//IO functions
void IO_ReadSectors(u32 lba, size_t sects, IO_Data buffer)
{
	//Read sectors, trying again if the drive returned an error
	for (int i = 0; i < 10; i++)
	{
		CdlLOC pos;
		CdIntToPos(lba, &pos);
		
		CdReadyCallback(NULL);
		if (CdControlB(CdlSetloc, (u8*)&pos, NULL) && CdReadRetry(sects, buffer, CdlModeSpeed, 5) && CdReadSync(0, NULL) >= 0)
			return;
		
		CdReadBreak();
		for (int j = 0; j < 10; j++)
			VSync(0);
		CdControlB(CdlPause, NULL, NULL);
	}
	
	sprintf(error_msg, "[IO_ReadSectors] Failed to read %d sectors at %d", (int)sects, (int)lba);
	ErrorLock();
}

void IO_Init(void)
{
	//Initialize CD IO
	CdInit();
}

void IO_Quit(void)
{
	
}

void IO_FindFile(CdlFILE *file, const char *path)
{
	printf("[IO_FindFile] Searching for %s\n", path);
	
	//Stop playing mus
	Audio_StopMus();
	
	//Search for file
	for (int i = 0; !CdSearchFile(file, (char*)path); i++)
	{
		if (i < 10)
			continue;
		sprintf(error_msg, "[IO_FindFile] %s not found", path);
		ErrorLock();
	}
}

void IO_SeekFile(CdlFILE *file)
{
	//Stop playing mus
	Audio_StopMus();
	
	//Seek to file position
	CdControlB(CdlSeekL, (u8*)&file->pos, NULL);
}

IO_Data IO_ReadFile(CdlFILE *file)
{
	//Stop playing mus
	Audio_StopMus();
	
	//Get number of sectors then bytes for the file
	size_t sects = (file->size + 0x7FF) >> 11;
	size_t size = sects << 11;
	
	//Allocate a buffer for the file
	IO_Data buffer = (IO_Data)Mem_Alloc(size);
	if (buffer == NULL)
	{
		sprintf(error_msg, "[IO_AsyncReadFile] Malloc (size %X) fail", size);
		ErrorLock();
		return NULL;
	}
	
	//Read file
	IO_ReadSectors(CdPosToInt(&file->pos), sects, buffer);
	
	return buffer;
}

IO_Data IO_Read(const char *path)
{
	printf("[IO_Read] Reading file %s\n", path);
	
	//Search for file
	CdlFILE file;
	IO_FindFile(&file, path);
	
	//Read file
	return IO_ReadFile(&file);
}
