/*
 * funkinsfxpak - packs short sounds into one file for SPU RAM
 * usage: funkinsfxpak out.sfx sound.ogg...
 * Format (64 byte header): u32 sounds, u32 start of each sound, last u32 is the data's size, then the ADPCM data (22050 Hz mono)
*/

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <string.h>

#include "../funkinmuspak/adpcm.h"

#define STB_VORBIS_HEADER_ONLY
#include "../funkinmuspak/stb_vorbis.c"
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_DEVICE_IO
#define MA_HAS_VORBIS
#define MA_API static
#include "../funkinmuspak/miniaudio.h"
#undef STB_VORBIS_HEADER_ONLY
#include "../funkinmuspak/stb_vorbis.c"

#define HEADER 64

int main(int argc, char *argv[])
{
	if (argc < 3 || argc > 2 + HEADER / 4 - 2)
	{
		std::cout << "usage: funkinsfxpak out_sfx in_sound..." << std::endl;
		return 1;
	}
	
	std::vector<uint8_t> out(HEADER);
	((uint32_t*)out.data())[0] = argc - 2;
	
	for (int i = 2; i < argc; i++)
	{
		//Decode sound
		ma_decoder decoder;
		ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 1, 22050);
		if (ma_decoder_init_file(argv[i], &config, &decoder) != MA_SUCCESS)
		{
			std::cout << "Failed to open " << argv[i] << std::endl;
			return 1;
		}
		std::vector<int16_t> pcm;
		int16_t data[4096];
		ma_uint64 got;
		while ((got = ma_decoder_read_pcm_frames(&decoder, data, 4096)) != 0)
			pcm.insert(pcm.end(), data, data + got);
		ma_decoder_uninit(&decoder);
		
		//Encode sound, in whole DMA blocks
		size_t blocks = ((pcm.size() + 27) / 28 + 1 + 3) & ~3;
		pcm.resize(blocks * 28);
		std::vector<uint8_t> adpcm(blocks * 16);
		spu::encodeSound(pcm.data(), adpcm.data(), pcm.size(), pcm.size());
		for (size_t j = 0; j < blocks; j++)
			adpcm[j * 16 + 1] = (j == blocks - 1) ? 1 : 0;
		
		((uint32_t*)out.data())[i - 1] = out.size() - HEADER;
		out.insert(out.end(), adpcm.begin(), adpcm.end());
	}
	
	((uint32_t*)out.data())[HEADER / 4 - 1] = out.size() - HEADER;
	
	std::ofstream stream(argv[1], std::ios::binary);
	stream.write((const char*)out.data(), out.size());
	std::cout << argv[1] << " " << out.size() << std::endl;
	return stream.good() ? 0 : 1;
}
