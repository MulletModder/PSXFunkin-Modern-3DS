/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "menu/menu.h"
#include "freeplay/freeplay.h"

#include "main.h"
#include "loadscr.h"
#include "result.h"

//Menu functions
void Menu_Load2(MenuPage page);

void Menu_Load(MenuPage page)
{
	Result_Clear();
	
	//Freeplay has its own overlay
	if (page == MenuPage_Freeplay)
	{
		Freeplay_Load();
		return;
	}
	
	//Load overlay then call load function
	Overlay_Load("\\MENU\\MENU.EXE;1");
	Menu_Load2(page);
	gameloop = GameLoop_Menu;
}

//An overlay can't load another one over itself, so it asks the main loop to do it
static MenuPage menu_later;
static boolean menu_later_set;

void Menu_LoadLater(MenuPage page)
{
	menu_later = page;
	menu_later_set = true;
}

void Menu_CheckLater(void)
{
	if (!menu_later_set)
		return;
	menu_later_set = false;
	LoadScr_Start();
	Menu_Load(menu_later);
	LoadScr_End();
}
