#pragma once
#include "AvirA.hpp"
#include <string>
#include <vector>

namespace AvirA
{
	namespace Sapi
	{
		struct WavInfo
		{
			int samples_per_sec = 0;
			int channels = 0;
			std::vector<short> pcm;
		};

		bool Voices(std::vector<std::string>& out);
		bool ToWav(const std::string& text, const std::string& path, int voice_index, int rate, std::string& error);
		bool ReadWav(const std::string& path, WavInfo& out, std::string& error);
		std::string WaveformB64(const WavInfo& info);
		double Duration(const WavInfo& info);
		std::string Base64(const std::string& raw);
	}
}
