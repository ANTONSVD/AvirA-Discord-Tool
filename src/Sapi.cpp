#define _SILENCE_ALL_MS_EXT_DEPRECATION_WARNINGS
#include "Sapi.hpp"
#include <Windows.h>
#pragma warning(push)
#pragma warning(disable : 4996)
#include <sapi.h>
#include <sphelper.h>
#pragma warning(pop)
#include <shlwapi.h>

#pragma comment(lib, "sapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")

namespace AvirA
{
	namespace Sapi
	{
		static std::string WideToUtf8(const std::wstring& wide)
		{
			if (wide.empty())
				return "";
			int need = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
			if (need <= 1)
				return "";
			std::string out;
			out.resize((size_t)need - 1);
			WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &out[0], need, nullptr, nullptr);
			return out;
		}

		static std::wstring Utf8ToWide(const std::string& text)
		{
			if (text.empty())
				return L"";
			int need = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
			if (need <= 0)
				return L"";
			std::wstring out;
			out.resize((size_t)need - 1);
			MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &out[0], need);
			return out;
		}

		struct ComInit
		{
			bool ok = false;
			ComInit()
			{
				ok = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			}
			~ComInit()
			{
				if (ok)
					CoUninitialize();
			}
		};

		std::string Base64(const std::string& raw)
		{
			static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
			std::string out;
			out.reserve(((raw.size() + 2) / 3) * 4);
			size_t i = 0;
			while (i < raw.size())
			{
				unsigned a = (unsigned char)raw[i++];
				bool has_b = i < raw.size();
				unsigned b = has_b ? (unsigned char)raw[i++] : 0;
				bool has_c = i < raw.size();
				unsigned c = has_c ? (unsigned char)raw[i++] : 0;
				unsigned n = (a << 16) | (b << 8) | c;
				out.push_back(digits[(n >> 18) & 63]);
				out.push_back(digits[(n >> 12) & 63]);
				out.push_back(has_b ? digits[(n >> 6) & 63] : '=');
				out.push_back(has_c ? digits[n & 63] : '=');
			}
			return out;
		}

		bool Voices(std::vector<std::string>& out)
		{
			out.clear();
			ComInit init;
			if (!init.ok)
				return false;
			ISpObjectTokenCategory* cat = nullptr;
			if (FAILED(SpGetCategoryFromId(SPCAT_VOICES, &cat)))
				return false;
			IEnumSpObjectTokens* en = nullptr;
			if (FAILED(cat->EnumTokens(nullptr, nullptr, &en)))
			{
				cat->Release();
				return false;
			}
			ULONG n = 0;
			en->GetCount(&n);
			for (ULONG i = 0; i < n; i++)
			{
				ISpObjectToken* tok = nullptr;
				if (en->Next(1, &tok, nullptr) == S_OK)
				{
					wchar_t* desc = nullptr;
					if (SUCCEEDED(SpGetDescription(tok, &desc)))
					{
						out.push_back(WideToUtf8(desc));
						CoTaskMemFree(desc);
					}
					tok->Release();
				}
			}
			en->Release();
			cat->Release();
			return !out.empty();
		}

		bool ToWav(const std::string& text, const std::string& path, int voice_index, int rate, std::string& error)
		{
			ComInit init;
			if (!init.ok)
			{
				error = "COM init failed";
				return false;
			}
			ISpVoice* voice = nullptr;
			if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&voice)))
			{
				error = "No SAPI voice";
				return false;
			}
			bool done = false;
			do
			{
				if (voice_index >= 0)
				{
					ISpObjectTokenCategory* cat = nullptr;
					if (SUCCEEDED(SpGetCategoryFromId(SPCAT_VOICES, &cat)))
					{
						IEnumSpObjectTokens* en = nullptr;
						if (SUCCEEDED(cat->EnumTokens(nullptr, nullptr, &en)))
						{
							ULONG n = 0;
							en->GetCount(&n);
							ULONG want = (ULONG)voice_index;
							for (ULONG i = 0; i < n; i++)
							{
								ISpObjectToken* tok = nullptr;
								if (en->Next(1, &tok, nullptr) != S_OK)
									break;
								if (i == want)
								{
									voice->SetVoice(tok);
									tok->Release();
									break;
								}
								tok->Release();
							}
							en->Release();
						}
						cat->Release();
					}
				}
				voice->SetRate(rate < -10 ? -10 : (rate > 10 ? 10 : rate));
				voice->SetVolume(100);
				IStream* file_stream = nullptr;
				if (FAILED(SHCreateStreamOnFileW(Utf8ToWide(path).c_str(), STGM_CREATE | STGM_WRITE, &file_stream)))
				{
					error = "Cannot create wav file";
					break;
				}
				ISpStream* sp_stream = nullptr;
				if (FAILED(CoCreateInstance(CLSID_SpStream, nullptr, CLSCTX_ALL, IID_ISpStream, (void**)&sp_stream)))
				{
					file_stream->Release();
					error = "No sp stream";
					break;
				}
				WAVEFORMATEX wfx = {};
				wfx.wFormatTag = WAVE_FORMAT_PCM;
				wfx.nChannels = 1;
				wfx.nSamplesPerSec = 22050;
				wfx.wBitsPerSample = 16;
				wfx.nBlockAlign = 2;
				wfx.nAvgBytesPerSec = 44100;
				if (FAILED(sp_stream->SetBaseStream(file_stream, SPDFID_WaveFormatEx, &wfx)))
				{
					file_stream->Release();
					sp_stream->Release();
					error = "Stream bind failed";
					break;
				}
				file_stream->Release();
				voice->SetOutput(sp_stream, TRUE);
				std::wstring wtext = Utf8ToWide(text);
				HRESULT hr = voice->Speak(wtext.c_str(), SPF_DEFAULT | SPF_NLP_SPEAK_PUNC, nullptr);
				sp_stream->Close();
				sp_stream->Release();
				if (FAILED(hr))
				{
					error = "Speak failed";
					break;
				}
				done = true;
			} while (false);
			voice->Release();
			if (!done)
				return false;
			return true;
		}

		bool ReadWav(const std::string& path, WavInfo& out, std::string& error)
		{
			out = WavInfo();
			FILE* file = nullptr;
			if (fopen_s(&file, path.c_str(), "rb") != 0 || !file)
			{
				error = "Wav not found";
				return false;
			}
			std::string data;
			{
				std::fseek(file, 0, SEEK_END);
				long size = std::ftell(file);
				std::fseek(file, 0, SEEK_SET);
				if (size > 32 * 1024 * 1024)
				{
					std::fclose(file);
					error = "Wav too big";
					return false;
				}
				data.resize((size_t)size);
				size_t got = std::fread(&data[0], 1, data.size(), file);
				data.resize(got);
				std::fclose(file);
			}
			if (data.size() < 44 || data.compare(0, 4, "RIFF") != 0)
			{
				error = "Bad wav";
				return false;
			}
			size_t at = 12;
			bool fmt_ok = false;
			short bits = 16;
			while (at + 8 <= data.size())
			{
				std::string tag = data.substr(at, 4);
				unsigned size = (unsigned)(unsigned char)data[at + 4] | ((unsigned)(unsigned char)data[at + 5] << 8) | ((unsigned)(unsigned char)data[at + 6] << 16) | ((unsigned)(unsigned char)data[at + 7] << 24);
				if (tag == "fmt " && size >= 16)
				{
					out.channels = (unsigned char)data[at + 10] | ((int)(unsigned char)data[at + 11] << 8);
					out.samples_per_sec = (unsigned char)data[at + 12] | ((int)(unsigned char)data[at + 13] << 8) | ((int)(unsigned char)data[at + 14] << 16) | ((int)(unsigned char)data[at + 15] << 24);
					bits = (unsigned char)data[at + 22] | ((short)(unsigned char)data[at + 23] << 8);
					fmt_ok = true;
				}
				else if (tag == "data")
				{
					size_t end = at + 8 + size;
					if (end > data.size())
						end = data.size();
					if (bits == 16 && out.channels > 0)
					{
						for (size_t i = at + 8; i + 1 < end; i += 2)
						{
							short v = (short)((unsigned char)data[i] | ((unsigned char)data[i + 1] << 8));
							out.pcm.push_back(v);
						}
					}
					at = end;
					continue;
				}
				at += 8 + size + (size & 1);
			}
			if (!fmt_ok || out.samples_per_sec <= 0 || out.pcm.empty())
			{
				error = "Bad wav data";
				return false;
			}
			return true;
		}

		std::string WaveformB64(const WavInfo& info)
		{
			const size_t samples = 128;
			size_t total = info.pcm.size();
			if (!total)
				return "";
			std::string raw;
			raw.reserve(samples);
			short peak = 1;
			for (size_t i = 0; i < total && i < 20000; i++)
			{
				short v = info.pcm[i];
				if (v < 0)
					v = (short)-v;
				if (v > peak)
					peak = v;
			}
			for (size_t s = 0; s < samples; s++)
			{
				size_t start = total * s / samples;
				size_t end = total * (s + 1) / samples;
				if (end <= start)
					end = start + 1;
				short max_v = 0;
				for (size_t i = start; i < end && i < total; i++)
				{
					short v = info.pcm[i];
					if (v < 0)
						v = (short)-v;
					if (v > max_v)
						max_v = v;
				}
				unsigned amp = (unsigned)((long long)max_v * 255 / peak);
				if (amp > 255)
					amp = 255;
				raw.push_back((char)amp);
			}
			return Base64(raw);
		}

		double Duration(const WavInfo& info)
		{
			if (info.samples_per_sec <= 0)
				return 0;
			return (double)info.pcm.size() / info.channels / info.samples_per_sec;
		}
	}
}
