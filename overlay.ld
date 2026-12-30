_gp = 0;
. = __bss_end;
. = ALIGN(16);
__heap_base = .;

SECTIONS {
	OVERLAY __heap_base : NOCROSSREFS SUBALIGN(4)
	{
		.menu
		{
			. = . + 2;
			KEEP(src/menu/*.o(.text))
			__menu_ctor = .;
			KEEP(src/menu/*.o(.text.startup._GLOBAL__*))
			KEEP(src/menu/*.o(.text.*))
			KEEP(src/menu/*.o(.rodata*))
			KEEP(src/menu/*.o(.sdata*))
			KEEP(src/menu/*.o(.data*))
			KEEP(src/menu/*.o(.sbss*))
			KEEP(src/menu/*.o(.bss*))
			KEEP(src/menu/*.o(.ctors))
			
			. = ALIGN(4);
			__menu_end = .;
		}
		.week1
		{
			. = . + 2;
			KEEP(src/week1/*.o(.text))
			__week1_ctor = .;
			KEEP(src/week1/*.o(.text.startup._GLOBAL__*))
			KEEP(src/week1/*.o(.text.*))
			KEEP(src/week1/*.o(.rodata*))
			KEEP(src/week1/*.o(.sdata*))
			KEEP(src/week1/*.o(.data*))
			KEEP(src/week1/*.o(.sbss*))
			KEEP(src/week1/*.o(.bss*))
			KEEP(src/week1/*.o(.ctors))
			
			. = ALIGN(4);
			__week1_end = .;
		}
		.week2
		{
			. = . + 2;
			KEEP(src/week2/*.o(.text))
			__week2_ctor = .;
			KEEP(src/week2/*.o(.text.startup._GLOBAL__*))
			KEEP(src/week2/*.o(.text.*))
			KEEP(src/week2/*.o(.rodata*))
			KEEP(src/week2/*.o(.sdata*))
			KEEP(src/week2/*.o(.data*))
			KEEP(src/week2/*.o(.sbss*))
			KEEP(src/week2/*.o(.bss*))
			KEEP(src/week2/*.o(.ctors))
			
			. = ALIGN(4);
			__week2_end = .;
		}
		.week3
		{
			. = . + 2;
			KEEP(src/week3/*.o(.text))
			__week3_ctor = .;
			KEEP(src/week3/*.o(.text.startup._GLOBAL__*))
			KEEP(src/week3/*.o(.text.*))
			KEEP(src/week3/*.o(.rodata*))
			KEEP(src/week3/*.o(.sdata*))
			KEEP(src/week3/*.o(.data*))
			KEEP(src/week3/*.o(.sbss*))
			KEEP(src/week3/*.o(.bss*))
			KEEP(src/week3/*.o(.ctors))
			
			. = ALIGN(4);
			__week3_end = .;
		}
		.week4
		{
			. = . + 2;
			KEEP(src/week4/*.o(.text))
			__week4_ctor = .;
			KEEP(src/week4/*.o(.text.startup._GLOBAL__*))
			KEEP(src/week4/*.o(.text.*))
			KEEP(src/week4/*.o(.rodata*))
			KEEP(src/week4/*.o(.sdata*))
			KEEP(src/week4/*.o(.data*))
			KEEP(src/week4/*.o(.sbss*))
			KEEP(src/week4/*.o(.bss*))
			KEEP(src/week4/*.o(.ctors))
			
			. = ALIGN(4);
			__week4_end = .;
		}
		.week6
		{
			. = . + 2;
			KEEP(src/week6/*.o(.text))
			__week6_ctor = .;
			KEEP(src/week6/*.o(.text.startup._GLOBAL__*))
			KEEP(src/week6/*.o(.text.*))
			KEEP(src/week6/*.o(.rodata*))
			KEEP(src/week6/*.o(.sdata*))
			KEEP(src/week6/*.o(.data*))
			KEEP(src/week6/*.o(.sbss*))
			KEEP(src/week6/*.o(.bss*))
			KEEP(src/week6/*.o(.ctors))
			
			. = ALIGN(4);
			__week6_end = .;
		}
		.modern
		{
			. = . + 2;
			KEEP(src/modern/*.o(.text))
			__modern_ctor = .;
			KEEP(src/modern/*.o(.text.startup._GLOBAL__*))
			KEEP(src/modern/*.o(.text.*))
			KEEP(src/modern/*.o(.rodata*))
			KEEP(src/modern/*.o(.sdata*))
			KEEP(src/modern/*.o(.data*))
			KEEP(src/modern/*.o(.sbss*))
			KEEP(src/modern/*.o(.bss*))
			KEEP(src/modern/*.o(.ctors))
			
			. = ALIGN(4);
			__modern_end = .;
		}
		.freeplay
		{
			. = . + 2;
			KEEP(src/freeplay/*.o(.text))
			__freeplay_ctor = .;
			KEEP(src/freeplay/*.o(.text.startup._GLOBAL__*))
			KEEP(src/freeplay/*.o(.text.*))
			KEEP(src/freeplay/*.o(.rodata*))
			KEEP(src/freeplay/*.o(.sdata*))
			KEEP(src/freeplay/*.o(.data*))
			KEEP(src/freeplay/*.o(.sbss*))
			KEEP(src/freeplay/*.o(.bss*))
			KEEP(src/freeplay/*.o(.ctors))
			
			. = ALIGN(4);
			__freeplay_end = .;
		}
		.movie
		{
			. = . + 2;
			KEEP(src/movie/*.o(.text))
			__movie_ctor = .;
			KEEP(src/movie/*.o(.text.startup._GLOBAL__*))
			KEEP(src/movie/*.o(.text.*))
			KEEP(src/movie/*.o(.rodata*))
			KEEP(src/movie/*.o(.sdata*))
			KEEP(src/movie/*.o(.data*))
			KEEP(src/movie/*.o(.sbss*))
			KEEP(src/movie/*.o(.bss*))
			KEEP(src/movie/*.o(.ctors))
			
			. = ALIGN(4);
			__movie_end = .;
		}
		.talk
		{
			. = . + 2;
			KEEP(src/talk/*.o(.text))
			__talk_ctor = .;
			KEEP(src/talk/*.o(.text.startup._GLOBAL__*))
			KEEP(src/talk/*.o(.text.*))
			KEEP(src/talk/*.o(.rodata*))
			KEEP(src/talk/*.o(.sdata*))
			KEEP(src/talk/*.o(.data*))
			KEEP(src/talk/*.o(.sbss*))
			KEEP(src/talk/*.o(.bss*))
			KEEP(src/talk/*.o(.ctors))
			
			. = ALIGN(4);
			__talk_end = .;
		}
		.results
		{
			. = . + 2;
			KEEP(src/results/*.o(.text))
			__results_ctor = .;
			KEEP(src/results/*.o(.text.startup._GLOBAL__*))
			KEEP(src/results/*.o(.text.*))
			KEEP(src/results/*.o(.rodata*))
			KEEP(src/results/*.o(.sdata*))
			KEEP(src/results/*.o(.data*))
			KEEP(src/results/*.o(.sbss*))
			KEEP(src/results/*.o(.bss*))
			KEEP(src/results/*.o(.ctors))
			
			. = ALIGN(4);
			__results_end = .;
		}
	}
}
