#include "S2t.hpp"
#include <Windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <ksmedia.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>

namespace AvirA
{
	namespace
	{
		const char* kSentinel = "AVIRA_S2T_EMPTY_7C31";

		std::wstring Widen(const std::string& text)
		{
			if (text.empty()) return std::wstring();
			int need = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
			if (need <= 1) return std::wstring();
			std::wstring out((size_t)need - 1, L'\0');
			MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &out[0], need);
			return out;
		}

		std::string Narrow(const std::wstring& text)
		{
			if (text.empty()) return std::string();
			int need = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
			if (need <= 1) return std::string();
			std::string out((size_t)need - 1, '\0');
			WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &out[0], need, nullptr, nullptr);
			return out;
		}

		std::string LowerAscii(std::string text)
		{
			for (size_t i = 0; i < text.size(); i++)
			{
				unsigned char c = (unsigned char)text[i];
				if (c >= 'A' && c <= 'Z') text[i] = (char)(c + 32);
			}
			return text;
		}

		unsigned Utf8Next(const std::string& text, size_t at, size_t& length)
		{
			if (at >= text.size()) { length = 0; return 0; }
			unsigned char c = (unsigned char)text[at];
			if (c < 0x80) { length = 1; return c; }
			if ((c & 0xE0) == 0xC0 && at + 1 < text.size()) { length = 2; return ((unsigned)(c & 0x1F) << 6) | ((unsigned char)text[at + 1] & 0x3F); }
			if ((c & 0xF0) == 0xE0 && at + 2 < text.size()) { length = 3; return ((unsigned)(c & 0x0F) << 12) | (((unsigned char)text[at + 1] & 0x3F) << 6) | ((unsigned char)text[at + 2] & 0x3F); }
			if ((c & 0xF8) == 0xF0 && at + 3 < text.size()) { length = 4; return ((unsigned)(c & 0x07) << 18) | (((unsigned char)text[at + 1] & 0x3F) << 12) | (((unsigned char)text[at + 2] & 0x3F) << 6) | ((unsigned char)text[at + 3] & 0x3F); }
			length = 1;
			return c;
		}

		void Utf8Append(std::string& out, unsigned cp)
		{
			if (cp < 0x80) out.push_back((char)cp);
			else if (cp < 0x800) { out.push_back((char)(0xC0 | (cp >> 6))); out.push_back((char)(0x80 | (cp & 0x3F))); }
			else if (cp < 0x10000) { out.push_back((char)(0xE0 | (cp >> 12))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
			else { out.push_back((char)(0xF0 | (cp >> 18))); out.push_back((char)(0x80 | ((cp >> 12) & 0x3F))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
		}

		std::string LowerRu(const std::string& text)
		{
			std::string out;
			size_t at = 0;
			while (at < text.size())
			{
				size_t len = 0;
				unsigned cp = Utf8Next(text, at, len);
				if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
				else if (cp == 0x401) cp = 0x451;
				else if (cp >= 'A' && cp <= 'Z') cp += 0x20;
				Utf8Append(out, cp);
				at += len;
			}
			return out;
		}

		bool IsWordChar(unsigned cp)
		{
			if (cp < 128) return (cp >= '0' && cp <= '9') || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || cp == '_';
			return (cp >= 0x410 && cp <= 0x44F) || cp == 0x401 || cp == 0x451;
		}

		bool IsSpaceChar(unsigned cp)
		{
			return cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n';
		}

		std::string ReplaceAll(std::string text, const std::string& from, const std::string& to)
		{
			if (from.empty()) return text;
			size_t at = 0;
			while ((at = text.find(from, at)) != std::string::npos)
			{
				text.replace(at, from.size(), to);
				at += to.size();
			}
			return text;
		}

		std::string CollapseSpaces(const std::string& text)
		{
			std::string out;
			bool space = false;
			for (size_t i = 0; i < text.size(); i++)
			{
				char c = text[i];
				if (c == ' ' || c == '\t')
				{
					if (!space) { out.push_back(' '); space = true; }
				}
				else { out.push_back(c); space = false; }
			}
			return Trimmed(out);
		}

		std::string CleanSpeech(const std::string& input, bool punctuation)
		{
			std::string text = Trimmed(input);
			if (text.empty()) return text;
			if (punctuation)
			{
				text = ReplaceAll(text, " новая строка ", "\n");
				text = ReplaceAll(text, " с новой строки ", "\n");
				text = ReplaceAll(text, " новая строчка ", "\n");
				text = ReplaceAll(text, " запятая ", ", ");
				text = ReplaceAll(text, " двоеточие ", ": ");
				text = ReplaceAll(text, " вопросительный знак", "?");
				text = ReplaceAll(text, " восклицательный знак", "!");
				if (text.size() > 6 && text.compare(text.size() - 6, 6, " точка") == 0) text = text.substr(0, text.size() - 6) + ".";
				text = ReplaceAll(text, " ,", ",");
				text = ReplaceAll(text, " .", ".");
				text = ReplaceAll(text, " ?", "?");
				text = ReplaceAll(text, " !", "!");
			}
			return CollapseSpaces(text);
		}

		std::string TrimChars(const std::string& text, const std::string& chars)
		{
			size_t first = 0;
			while (first < text.size() && chars.find(text[first]) != std::string::npos) first++;
			size_t last = text.size();
			while (last > first && chars.find(text[last - 1]) != std::string::npos) last--;
			return text.substr(first, last - first);
		}

		bool StartsWith(const std::string& text, const std::string& part)
		{
			return text.size() >= part.size() && text.compare(0, part.size(), part) == 0;
		}

		bool Contains(const std::string& text, const std::string& part)
		{
			return text.find(part) != std::string::npos;
		}

		std::string NumberWord(const std::string& text, int fallback)
		{
			static const char* words[] = { "ноль", "один", "два", "три", "четыре", "пять", "шесть", "семь", "восемь", "девять", "десять" };
			for (int i = 2; i <= 10; i++)
			{
				if (Contains(text, words[i])) return words[i];
			}
			if (Contains(text, "одну") || Contains(text, "одно") || Contains(text, "последн") || Contains(text, "ласт")) return "один";
			return FormatI32(fallback);
		}

		bool FindWord(const std::string& text, const std::string& word, size_t& start, size_t& length, bool last);

		int ParseCount(const std::string& text)
		{
			for (size_t i = 0; i < text.size(); i++)
			{
				if (text[i] >= '0' && text[i] <= '9')
				{
					int value = 0;
					while (i < text.size() && text[i] >= '0' && text[i] <= '9') { value = value * 10 + (text[i] - '0'); i++; }
					if (value > 0) return (std::min)(value, 100);
					break;
				}
			}
			struct S_Number { const char* m_word; int m_value; };
			static const S_Number tens[] = {
				{ "сто", 100 }, { "девяносто", 90 }, { "восемьдесят", 80 }, { "семьдесят", 70 },
				{ "шестьдесят", 60 }, { "пятьдесят", 50 }, { "сорок", 40 }, { "тридцать", 30 }, { "двадцать", 20 }
			};
			static const S_Number units[] = {
				{ "девятнадцать", 19 }, { "восемнадцать", 18 }, { "семнадцать", 17 }, { "шестнадцать", 16 },
				{ "пятнадцать", 15 }, { "четырнадцать", 14 }, { "тринадцать", 13 }, { "двенадцать", 12 }, { "одиннадцать", 11 },
				{ "десять", 10 }, { "девять", 9 }, { "восемь", 8 }, { "семь", 7 }, { "шесть", 6 },
				{ "пять", 5 }, { "четыре", 4 }, { "три", 3 }, { "две", 2 }, { "два", 2 }, { "одну", 1 }, { "один", 1 },
				{ "пару", 2 }, { "пара", 2 }, { "несколько", 3 }
			};
			int tens_value = 0;
			for (const S_Number& item : tens)
			{
				size_t start = 0, length = 0;
				if (FindWord(text, item.m_word, start, length, false)) { tens_value = item.m_value; break; }
			}
			int unit_value = 0;
			for (const S_Number& item : units)
			{
				size_t start = 0, length = 0;
				if (FindWord(text, item.m_word, start, length, false)) { unit_value = item.m_value; break; }
			}
			if (tens_value >= 20 && unit_value > 0 && unit_value < 10) return (std::min)(tens_value + unit_value, 100);
			if (tens_value > 0) return tens_value;
			if (unit_value > 0) return unit_value;
			return 1;
		}

		int Utf8Count(const std::string& text)
		{
			int count = 0;
			size_t at = 0;
			while (at < text.size()) { size_t len = 0; Utf8Next(text, at, len); at += len ? len : 1; count++; }
			return count;
		}

		std::string RemoveLastChars(const std::string& text, int count)
		{
			if (count <= 0) return text;
			size_t end = text.size();
			while (end > 0 && count > 0) { end--; while (end > 0 && ((unsigned char)text[end] & 0xC0) == 0x80) end--; count--; }
			return Trimmed(text.substr(0, end));
		}

		std::string RemoveLastWords(const std::string& text, int count)
		{
			std::string out = Trimmed(text);
			for (int n = 0; n < count; n++)
			{
				size_t end = out.size();
				while (end > 0 && IsSpaceChar((unsigned char)out[end - 1])) end--;
				if (end == 0) break;
				size_t start = end;
				while (start > 0 && !IsSpaceChar((unsigned char)out[start - 1])) start--;
				out = Trimmed(out.substr(0, start));
			}
			return out;
		}

		std::string RemoveLastSentences(const std::string& text, int count)
		{
			std::string out = Trimmed(text);
			for (int n = 0; n < count; n++)
			{
				if (out.empty()) break;
				size_t end = out.size();
				while (end > 0 && (out[end - 1] == '.' || out[end - 1] == '!' || out[end - 1] == '?' || IsSpaceChar((unsigned char)out[end - 1]))) end--;
				if (end == 0) { out.clear(); break; }
				size_t cut = end;
				while (cut > 0 && out[cut - 1] != '.' && out[cut - 1] != '!' && out[cut - 1] != '?') cut--;
				out = Trimmed(out.substr(0, cut));
			}
			return out;
		}

		std::string RemoveLastLines(const std::string& text, int count)
		{
			std::string out = text;
			for (int n = 0; n < count; n++)
			{
				size_t at = out.find_last_of('\n');
				if (at == std::string::npos) { out.clear(); break; }
				out = Trimmed(out.substr(0, at));
			}
			return out;
		}

		bool FindWord(const std::string& text, const std::string& word, size_t& start, size_t& length, bool last)
		{
			if (word.empty()) return false;
			std::string hay = LowerRu(text);
			std::string needle = LowerRu(word);
			size_t found = std::string::npos;
			size_t at = 0;
			while ((at = hay.find(needle, at)) != std::string::npos)
			{
				bool left = true;
				if (at > 0)
				{
					size_t prev = at - 1;
					while (prev > 0 && ((unsigned char)hay[prev] & 0xC0) == 0x80) prev--;
					size_t len = 0;
					left = !IsWordChar(Utf8Next(hay, prev, len));
				}
				bool right = true;
				if (at + needle.size() < hay.size())
				{
					size_t len = 0;
					right = !IsWordChar(Utf8Next(hay, at + needle.size(), len));
				}
				if (left && right) { found = at; if (!last) break; }
				at += needle.size();
			}
			if (found == std::string::npos) return false;
			start = found;
			length = needle.size();
			return true;
		}

		std::string RemoveWord(const std::string& text, const std::string& word)
		{
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return text;
			size_t end = start + length;
			while (end < text.size() && IsSpaceChar((unsigned char)text[end])) end++;
			return CollapseSpaces(text.substr(0, start) + text.substr(end));
		}

		std::string ReplaceWord(const std::string& text, const std::string& word, const std::string& replacement)
		{
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return text;
			return text.substr(0, start) + replacement + text.substr(start + length);
		}

		std::string MarkForStyle(const std::string& style)
		{
			if (style == "bold" || style == "bolditalic") return style == "bold" ? "**" : "***";
			if (style == "italic") return "*";
			if (style == "underline") return "__";
			if (style == "strike") return "~~";
			if (style == "spoiler") return "||";
			if (style == "mono") return "`";
			return "";
		}

		bool FormatWord(std::string& text, const std::string& word, const std::string& letter, const std::string& style)
		{
			std::string mark = MarkForStyle(style);
			if (mark.empty()) return false;
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return false;
			size_t a = start;
			size_t b = start + length;
			if (!letter.empty())
			{
				std::string token = text.substr(start, length);
				std::string low = LowerRu(token);
				std::string needle = LowerRu(letter);
				size_t at = low.find(needle);
				if (at == std::string::npos) return false;
				a = start + at;
				b = a + needle.size();
			}
			if (mark.size() <= a && text.compare(a - mark.size(), mark.size(), mark) == 0) return true;
			text = text.substr(0, a) + mark + text.substr(a, b - a) + mark + text.substr(b);
			return true;
		}

		std::string StripMarkdown(const std::string& text)
		{
			std::string out = text;
			const char* marks[] = { "***", "**", "__", "~~", "||", "`", "*" };
			for (const char* mark : marks) out = ReplaceAll(out, mark, "");
			return out;
		}

		int NormalizeHotkeyVk(int vk)
		{
			switch (vk)
			{
			case VK_LCONTROL: case VK_RCONTROL: return VK_CONTROL;
			case VK_LMENU: case VK_RMENU: return VK_MENU;
			case VK_LSHIFT: case VK_RSHIFT: return VK_SHIFT;
			default: return vk;
			}
		}

		std::string KeyName(int vk)
		{
			if (vk <= 0) return "not set";
			if (vk == VK_CONTROL) return "Ctrl";
			if (vk == VK_MENU) return "Alt";
			if (vk == VK_SHIFT) return "Shift";
			if (vk == VK_XBUTTON1) return "Mouse 4";
			if (vk == VK_XBUTTON2) return "Mouse 5";
			UINT scan = MapVirtualKeyA((UINT)vk, MAPVK_VK_TO_VSC);
			char name[64] = {};
			if (GetKeyNameTextA((LONG)(scan << 16), name, sizeof(name)) > 0) return name;
			return "0x" + FormatHexUpper((u64)vk);
		}

		bool HotkeyModifiersMatch(const S_S2tConfig& cfg)
		{
			bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
			bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
			bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
			bool ctrl_ok = cfg.m_hotkey == VK_CONTROL || ctrl == cfg.m_ctrl;
			bool alt_ok = cfg.m_hotkey == VK_MENU || alt == cfg.m_alt;
			bool shift_ok = cfg.m_hotkey == VK_SHIFT || shift == cfg.m_shift;
			return ctrl_ok && alt_ok && shift_ok;
		}

		std::string HotkeyName(const S_S2tConfig& cfg)
		{
			if (!cfg.m_bind || cfg.m_hotkey <= 0) return "always on";
			std::string out;
			if (cfg.m_ctrl) out += "Ctrl+";
			if (cfg.m_alt) out += "Alt+";
			if (cfg.m_shift) out += "Shift+";
			out += KeyName(cfg.m_hotkey);
			return out;
		}

		std::string AppDataDir()
		{
			char path[MAX_PATH] = {};
			if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, path))) return path;
			char env[MAX_PATH] = {};
			DWORD length = GetEnvironmentVariableA("APPDATA", env, MAX_PATH);
			return length > 0 && length < MAX_PATH ? std::string(env) : std::string();
		}

		std::string ConfigPathValue()
		{
			std::string dir = AppDataDir();
			if (dir.empty()) return "AvirA_Discord_Tool_s2t.cfg";
			return dir + "\\AvirA_Discord_Tool_s2t.cfg";
		}

		std::string ReadSelectedFromFile(const std::string& path)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file) return "";
			file.seekg(0, std::ios::end);
			std::streamoff size = file.tellg();
			if (size <= 0) return "";
			if (size > 48 * 1024 * 1024) file.seekg(size - 48 * 1024 * 1024);
			else file.seekg(0);
			std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			const std::string key = "\"selectedChannelId\"";
			std::string found;
			size_t at = 0;
			while ((at = data.find(key, at)) != std::string::npos)
			{
				at += key.size();
				while (at < data.size() && (data[at] == ' ' || data[at] == '\t')) at++;
				if (at >= data.size() || data[at] != ':') continue;
				at++;
				while (at < data.size() && (data[at] == ' ' || data[at] == '\t')) at++;
				if (at >= data.size() || data[at] != '"') continue;
				at++;
				std::string id;
				while (at < data.size() && data[at] >= '0' && data[at] <= '9') id.push_back(data[at++]);
				if (!id.empty()) found = id;
			}
			return found;
		}

		std::string SelectedChannelId()
		{
			static std::mutex cache_lock;
			static std::string cached_path;
			static u64 cached_write = 0;
			static u64 cached_size = 0;
			static std::string cached_id;
			static u64 cached_at = 0;
			std::lock_guard<std::mutex> guard(cache_lock);
			u64 now = NowMillis();
			if (now - cached_at < 450) return cached_id;
			cached_at = now;
			std::string root = AppDataDir();
			if (root.empty()) return "";
			const char* variants[] = { "discord", "discordptb", "discordcanary", "discorddevelopment" };
			struct S_Candidate { u64 m_write = 0; std::string m_path; };
			std::vector<S_Candidate> files;
			for (const char* variant : variants)
			{
				std::string dir = root + "\\" + variant + "\\Local Storage\\leveldb";
				WIN32_FIND_DATAA data = {};
				HANDLE find = FindFirstFileA((dir + "\\*.log").c_str(), &data);
				if (find == INVALID_HANDLE_VALUE) continue;
				do
				{
					if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
					S_Candidate item;
					item.m_path = dir + "\\" + data.cFileName;
					item.m_write = ((u64)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
					files.push_back(item);
				} while (FindNextFileA(find, &data));
				FindClose(find);
			}
			std::sort(files.begin(), files.end(), [](const S_Candidate& a, const S_Candidate& b) { return a.m_write > b.m_write; });
			for (const S_Candidate& item : files)
			{
				if (item.m_write == cached_write && item.m_path == cached_path) return cached_id;
				std::string id = ReadSelectedFromFile(item.m_path);
				if (!id.empty())
				{
					cached_path = item.m_path;
					cached_write = item.m_write;
					cached_id = id;
					return id;
				}
			}
			return cached_id;
		}

		struct S_FindWindow
		{
			HWND m_hwnd = nullptr;
			int m_area = 0;
		};

		bool IsDiscordProcess(HWND hwnd)
		{
			DWORD pid = 0;
			GetWindowThreadProcessId(hwnd, &pid);
			if (!pid) return false;
			HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
			if (!process) return false;
			char path[MAX_PATH] = {};
			DWORD size = MAX_PATH;
			bool ok = QueryFullProcessImageNameA(process, 0, path, &size) != 0;
			CloseHandle(process);
			if (!ok) return false;
			std::string name = LowerAscii(path);
			size_t cut = name.find_last_of("\\/");
			if (cut != std::string::npos) name = name.substr(cut + 1);
			return name == "discord.exe" || name == "discordptb.exe" || name == "discordcanary.exe" || name == "discorddevelopment.exe";
		}

		BOOL CALLBACK FindDiscordProc(HWND hwnd, LPARAM param)
		{
			S_FindWindow* found = (S_FindWindow*)param;
			if (!IsWindowVisible(hwnd) || !IsDiscordProcess(hwnd)) return TRUE;
			if (GetWindowTextLengthA(hwnd) <= 0) return TRUE;
			RECT rect = {};
			if (!GetWindowRect(hwnd, &rect)) return TRUE;
			int area = (rect.right - rect.left) * (rect.bottom - rect.top);
			if (area > found->m_area) { found->m_area = area; found->m_hwnd = hwnd; }
			return TRUE;
		}

		HWND FindDiscordWindow()
		{
			S_FindWindow found;
			EnumWindows(FindDiscordProc, (LPARAM)&found);
			return found.m_hwnd;
		}

		bool OpenClipboardRetry()
		{
			for (int i = 0; i < 8; i++) { if (OpenClipboard(nullptr)) return true; Sleep(15); }
			return false;
		}

		bool SetClipboardText(const std::string& text)
		{
			if (!OpenClipboardRetry()) return false;
			EmptyClipboard();
			std::wstring wide = Widen(text);
			if (wide.empty()) wide = L" ";
			SIZE_T bytes = (wide.size() + 1) * sizeof(wchar_t);
			HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
			if (!memory) { CloseClipboard(); return false; }
			void* data = GlobalLock(memory);
			if (!data) { GlobalFree(memory); CloseClipboard(); return false; }
			memcpy(data, wide.c_str(), bytes);
			GlobalUnlock(memory);
			if (!SetClipboardData(CF_UNICODETEXT, memory)) { GlobalFree(memory); CloseClipboard(); return false; }
			CloseClipboard();
			return true;
		}

		bool GetClipboardText(std::string& out)
		{
			out.clear();
			if (!OpenClipboardRetry()) return false;
			HANDLE handle = GetClipboardData(CF_UNICODETEXT);
			if (!handle) { CloseClipboard(); return true; }
			wchar_t* data = (wchar_t*)GlobalLock(handle);
			if (data) { out = Narrow(data); GlobalUnlock(handle); }
			CloseClipboard();
			return true;
		}

		void SendKey(WORD vk, bool down)
		{
			INPUT input = {};
			input.type = INPUT_KEYBOARD;
			input.ki.wVk = vk;
			input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
			SendInput(1, &input, sizeof(input));
		}

		void TapKey(WORD vk)
		{
			SendKey(vk, true);
			Sleep(12);
			SendKey(vk, false);
			Sleep(18);
		}

		void Chord(WORD key, bool ctrl, bool shift)
		{
			if (ctrl) SendKey(VK_CONTROL, true);
			if (shift) SendKey(VK_SHIFT, true);
			SendKey(key, true);
			Sleep(15);
			SendKey(key, false);
			if (shift) SendKey(VK_SHIFT, false);
			if (ctrl) SendKey(VK_CONTROL, false);
			Sleep(35);
		}

		void ClickDiscordInput(HWND hwnd)
		{
			RECT rect = {};
			if (!GetClientRect(hwnd, &rect)) return;
			int width = rect.right - rect.left;
			int height = rect.bottom - rect.top;
			int margin = height / 12;
			if (margin < 52) margin = 52;
			if (margin > 110) margin = 110;
			POINT point = { width / 2, height - margin };
			ClientToScreen(hwnd, &point);
			SetCursorPos(point.x, point.y);
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
			Sleep(18);
			mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
			Sleep(90);
		}

		bool BringToFront(HWND hwnd)
		{
			if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
			else ShowWindow(hwnd, SW_SHOW);
			SetForegroundWindow(hwnd);
			BringWindowToTop(hwnd);
			for (int i = 0; i < 12; i++)
			{
				if (GetForegroundWindow() == hwnd) return true;
				Sleep(35);
			}
			DWORD target = GetWindowThreadProcessId(hwnd, nullptr);
			DWORD current = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
			if (current && target && current != target)
			{
				AttachThreadInput(current, target, TRUE);
				SetForegroundWindow(hwnd);
				BringWindowToTop(hwnd);
				SetFocus(hwnd);
				AttachThreadInput(current, target, FALSE);
			}
			Sleep(80);
			return GetForegroundWindow() == hwnd;
		}

		std::string EscapeValue(const std::string& text)
		{
			std::string out;
			for (char c : text)
			{
				if (c == '\\') out += "\\\\";
				else if (c == '\n') out += "\\n";
				else if (c == '\r') out += "\\r";
				else out.push_back(c);
			}
			return out;
		}

		std::string UnescapeValue(const std::string& text)
		{
			std::string out;
			for (size_t i = 0; i < text.size(); i++)
			{
				if (text[i] == '\\' && i + 1 < text.size())
				{
					char next = text[++i];
					if (next == 'n') out.push_back('\n');
					else if (next == 'r') out.push_back('\r');
					else out.push_back(next);
				}
				else out.push_back(text[i]);
			}
			return out;
		}
	}

	C_S2t* C_S2t::s_hook_owner = nullptr;

	C_S2t::C_S2t()
	{
		m_status.m_hotkey = "always on";
		m_status.m_state = "Stopped";
	}

	C_S2t::~C_S2t()
	{
		Stop();
	}

	std::string C_S2t::ConfigPath() const
	{
		return ConfigPathValue();
	}

	void C_S2t::LoadConfig()
	{
		S_S2tConfig cfg;
		std::ifstream file(ConfigPathValue());
		if (file)
		{
			std::string line;
			while (std::getline(file, line))
			{
				line = Trimmed(line);
				if (line.empty() || line[0] == '#' || line[0] == ';') continue;
				size_t eq = line.find('=');
				if (eq == std::string::npos) continue;
				std::string key = Trimmed(line.substr(0, eq));
				std::string value = UnescapeValue(Trimmed(line.substr(eq + 1)));
				if (key == "enabled") cfg.m_enabled = value == "1";
				else if (key == "mode") cfg.m_mode = value == "1" ? 1 : 0;
				else if (key == "bind") cfg.m_bind = value == "1";
				else if (key == "hotkey") cfg.m_hotkey = atoi(value.c_str());
				else if (key == "ctrl") cfg.m_ctrl = value == "1";
				else if (key == "alt") cfg.m_alt = value == "1";
				else if (key == "shift") cfg.m_shift = value == "1";
				else if (key == "device") cfg.m_device = value;
				else if (key == "language") cfg.m_language = value;
				else if (key == "stt_provider") cfg.m_stt_provider = value;
				else if (key == "stt_model") cfg.m_stt_model = value;
				else if (key == "llm_model") cfg.m_llm_model = value;
				else if (key == "prompt") cfg.m_prompt = value;
				else if (key == "account") cfg.m_account = value;
				else if (key == "manual_channel") cfg.m_manual_channel = value;
				else if (key == "focus") cfg.m_focus_discord = value == "1";
				else if (key == "punctuation") cfg.m_punctuation = value == "1";
				else if (key == "ctrl_enter") cfg.m_ctrl_enter = value == "1";
				else if (key == "auto_start") cfg.m_auto_start = value == "1";
				else if (key == "silence_ms") cfg.m_silence_ms = atoi(value.c_str());
				else if (key == "max_ms") cfg.m_max_ms = atoi(value.c_str());
			}
		}
		cfg.m_hotkey = NormalizeHotkeyVk(cfg.m_hotkey);
		if (cfg.m_hotkey == VK_CONTROL) cfg.m_ctrl = false;
		if (cfg.m_hotkey == VK_MENU) cfg.m_alt = false;
		if (cfg.m_hotkey == VK_SHIFT) cfg.m_shift = false;
		if (cfg.m_silence_ms < 250) cfg.m_silence_ms = 250;
		if (cfg.m_silence_ms > 3000) cfg.m_silence_ms = 3000;
		if (cfg.m_max_ms < 3000) cfg.m_max_ms = 3000;
		if (cfg.m_max_ms > 60000) cfg.m_max_ms = 60000;
		if (cfg.m_stt_model.empty()) cfg.m_stt_model = "whisper-1";
		if (cfg.m_language.empty()) cfg.m_language = "ru";
		if (cfg.m_mode == 1) cfg.m_bind = true;
		if (cfg.m_hotkey <= 0) cfg.m_hotkey = 0x77;
		std::lock_guard<std::mutex> guard(m_lock);
		m_cfg = cfg;
		m_status.m_hotkey = HotkeyName(cfg);
	}

	void C_S2t::SaveConfig()
	{
		std::lock_guard<std::mutex> guard(m_lock);
		SaveConfigLocked();
	}

	void C_S2t::SaveConfigLocked()
	{
		std::ofstream file(ConfigPathValue(), std::ios::trunc);
		if (!file) return;
		file << "enabled=" << (m_cfg.m_enabled ? 1 : 0) << "\n";
		file << "mode=" << m_cfg.m_mode << "\n";
		file << "bind=" << (m_cfg.m_bind ? 1 : 0) << "\n";
		file << "hotkey=" << m_cfg.m_hotkey << "\n";
		file << "ctrl=" << (m_cfg.m_ctrl ? 1 : 0) << "\n";
		file << "alt=" << (m_cfg.m_alt ? 1 : 0) << "\n";
		file << "shift=" << (m_cfg.m_shift ? 1 : 0) << "\n";
		file << "device=" << EscapeValue(m_cfg.m_device) << "\n";
		file << "language=" << EscapeValue(m_cfg.m_language) << "\n";
		file << "stt_provider=" << EscapeValue(m_cfg.m_stt_provider) << "\n";
		file << "stt_model=" << EscapeValue(m_cfg.m_stt_model) << "\n";
		file << "llm_model=" << EscapeValue(m_cfg.m_llm_model) << "\n";
		file << "prompt=" << EscapeValue(m_cfg.m_prompt) << "\n";
		file << "account=" << EscapeValue(m_cfg.m_account) << "\n";
		file << "manual_channel=" << EscapeValue(m_cfg.m_manual_channel) << "\n";
		file << "focus=" << (m_cfg.m_focus_discord ? 1 : 0) << "\n";
		file << "punctuation=" << (m_cfg.m_punctuation ? 1 : 0) << "\n";
		file << "ctrl_enter=" << (m_cfg.m_ctrl_enter ? 1 : 0) << "\n";
		file << "auto_start=" << (m_cfg.m_auto_start ? 1 : 0) << "\n";
		file << "silence_ms=" << m_cfg.m_silence_ms << "\n";
		file << "max_ms=" << m_cfg.m_max_ms << "\n";
	}

	S_S2tConfig C_S2t::Config() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_cfg;
	}

	void C_S2t::SetConfig(const S_S2tConfig& cfg)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_cfg = cfg;
		m_status.m_hotkey = HotkeyName(cfg);
	}

	S_S2tStatus C_S2t::Status() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		S_S2tStatus copy = m_status;
		copy.m_stamp = NowMillis();
		return copy;
	}

	void C_S2t::SetStatus(const std::string& state, const std::string& error)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_status.m_state = state;
		m_status.m_error = error;
		m_status.m_stamp = NowMillis();
	}

	void C_S2t::SetError(const std::string& error)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_status.m_state = "Configuration error";
		m_status.m_error = error;
		m_status.m_stamp = NowMillis();
	}

	std::string C_S2t::StatusHotkey() const
	{
		std::shared_ptr<const S_S2tConfig> cfg = m_run_cfg;
		if (cfg) return HotkeyName(*cfg);
		return HotkeyName(Config());
	}

	bool C_S2t::Running() const
	{
		return m_running.load();
	}

	bool C_S2t::Start(const std::string& token, const std::string& stt_base, int stt_format, const std::string& stt_key, const std::string& stt_model, const std::string& llm_base, int llm_format, const std::string& llm_key, const std::string& llm_model)
	{
		if (m_running.load()) return true;
		S_S2tConfig cfg;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_cfg.m_enabled = true;
			if (m_cfg.m_mode == 1) m_cfg.m_bind = true;
			m_cfg.m_hotkey = NormalizeHotkeyVk(m_cfg.m_hotkey);
			if (m_cfg.m_hotkey == VK_CONTROL) m_cfg.m_ctrl = false;
			if (m_cfg.m_hotkey == VK_MENU) m_cfg.m_alt = false;
			if (m_cfg.m_hotkey == VK_SHIFT) m_cfg.m_shift = false;
			if (m_cfg.m_hotkey <= 0) m_cfg.m_hotkey = 0x77;
			SaveConfigLocked();
			cfg = m_cfg;
		}
		m_token = token;
		m_llm_model = llm_model.empty() ? cfg.m_llm_model : llm_model;
		m_stt_model = stt_model.empty() ? cfg.m_stt_model : stt_model;
		m_client.SetToken(token);
		m_stt.SetProviderConfig(0, "S2T speech", stt_base, stt_format, stt_key);
		m_stt.SetActiveProvider(0);
		if (!m_stt_model.empty()) m_stt.AddModelAt(0, m_stt_model, true);
		m_llm.SetProviderConfig(0, "S2T text", llm_base, llm_format, llm_key);
		m_llm.SetActiveProvider(0);
		if (!m_llm_model.empty()) m_llm.AddModelAt(0, m_llm_model, true);
		m_run_cfg = std::make_shared<S_S2tConfig>(cfg);
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_status = S_S2tStatus();
			m_status.m_running = true;
			m_status.m_hotkey = HotkeyName(cfg);
			m_status.m_state = "Starting";
			m_status.m_last_action = "Ready";
		}
		m_running.store(true);
		m_hold.store(false);
		m_hotkey_down.store(false);
		try
		{
			m_hook_thread = std::thread([this]() { HookLoop(); });
			m_audio_thread = std::thread([this]() { AudioLoop(); });
			m_worker_thread = std::thread([this]() { WorkerLoop(); });
			m_focus_thread = std::thread([this]() { FocusLoop(); });
		}
		catch (...)
		{
			Stop();
			SetStatus("Stopped", "Cannot start threads");
			return false;
		}
		return true;
	}

	void C_S2t::Stop()
	{
		if (!m_running.exchange(false)) return;
		m_hold.store(false);
		m_queue_cv.notify_all();
		if (m_hook_tid) PostThreadMessageA(m_hook_tid, WM_QUIT, 0, 0);
		if (m_hook_thread.joinable()) m_hook_thread.join();
		if (m_audio_thread.joinable()) m_audio_thread.join();
		if (m_focus_thread.joinable()) m_focus_thread.join();
		if (m_worker_thread.joinable()) m_worker_thread.join();
		m_hook_handle = nullptr;
		m_mouse_hook = nullptr;
		m_hook_tid = 0;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_status.m_running = false;
			m_status.m_recording = false;
			m_status.m_busy = false;
			m_status.m_audio = false;
			m_status.m_level = 0.0f;
			m_status.m_state = "Stopped";
			m_status.m_error.clear();
			m_status.m_last_action = "Stopped";
			m_cfg.m_enabled = false;
			SaveConfigLocked();
		}
		m_run_cfg.reset();
	}

	void C_S2t::Tick()
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_status.m_level = m_mic_level.load();
	}

	std::vector<std::pair<std::string, std::string>> C_S2t::Devices()
	{
		std::vector<std::pair<std::string, std::string>> out;
		HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		IMMDeviceEnumerator* enumerator = nullptr;
		if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&enumerator)) && enumerator)
		{
			IMMDeviceCollection* collection = nullptr;
			if (SUCCEEDED(enumerator->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &collection)) && collection)
			{
				UINT count = 0;
				collection->GetCount(&count);
				for (UINT i = 0; i < count; i++)
				{
					IMMDevice* device = nullptr;
					if (FAILED(collection->Item(i, &device)) || !device) continue;
					LPWSTR id = nullptr;
					std::string sid;
					if (SUCCEEDED(device->GetId(&id)) && id) { sid = Narrow(id); CoTaskMemFree(id); }
					std::string name;
					IPropertyStore* store = nullptr;
					if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &store)) && store)
					{
						PROPVARIANT value;
						PropVariantInit(&value);
						if (SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &value)) && value.vt == VT_LPWSTR && value.pwszVal)
							name = Narrow(value.pwszVal);
						PropVariantClear(&value);
						store->Release();
					}
					if (name.empty()) name = sid.empty() ? ("Microphone " + FormatI32((int)i + 1)) : sid;
					out.push_back({ sid, name });
					device->Release();
				}
				collection->Release();
			}
			enumerator->Release();
		}
		if (SUCCEEDED(init)) CoUninitialize();
		return out;
	}

	bool C_S2t::EnsureDiscord(const char* action, bool click_input, std::string& error)
	{
		error.clear();
		HWND hwnd = FindDiscordWindow();
		if (!hwnd)
		{
			error = "Discord window not found";
			SetStatus("Discord not running", error);
			return false;
		}
		S_S2tConfig cfg = Config();
		if (GetForegroundWindow() != hwnd)
		{
			if (!cfg.m_focus_discord)
			{
				error = "Discord is not focused";
				SetStatus("Waiting for Discord focus", error);
				return false;
			}
			if (!BringToFront(hwnd))
			{
				error = "Cannot focus Discord";
				SetStatus("Focus failed", error);
				return false;
			}
			Sleep(90);
		}
		if (click_input) ClickDiscordInput(hwnd);
		SetStatus("Typing into Discord", "");
		return true;
	}

	bool C_S2t::ReadDraftText(std::string& text, std::string& error)
	{
		text.clear();
		error.clear();
		if (!EnsureDiscord("read", true, error)) return false;
		if (!SetClipboardText(kSentinel))
		{
			error = "Cannot access clipboard";
			return false;
		}
		DWORD before = GetClipboardSequenceNumber();
		Chord('A', true, false);
		Sleep(25);
		Chord('C', true, false);
		DWORD started = GetTickCount();
		while (GetClipboardSequenceNumber() == before && GetTickCount() - started < 700) Sleep(20);
		std::string value;
		if (!GetClipboardText(value))
		{
			error = "Cannot read clipboard";
			return false;
		}
		TapKey(VK_END);
		if (value == kSentinel) value.clear();
		value = ReplaceAll(value, "\r\n", "\n");
		value = ReplaceAll(value, "\r", "\n");
		text = Trimmed(value);
		return true;
	}

	bool C_S2t::ReplaceDraft(const std::string& text, std::string& error)
	{
		error.clear();
		if (!EnsureDiscord("replace", true, error)) return false;
		if (text.empty())
		{
			Chord('A', true, false);
			TapKey(VK_BACK);
			return true;
		}
		if (!SetClipboardText(text))
		{
			error = "Cannot access clipboard";
			return false;
		}
		Chord('A', true, false);
		Chord('V', true, false);
		Sleep(80);
		return true;
	}

	bool C_S2t::AppendToDraft(const std::string& raw, std::string& error)
	{
		error.clear();
		std::string text = Trimmed(raw);
		if (text.empty()) return true;
		std::string current;
		if (!ReadDraftText(current, error)) return false;
		std::string joined = current;
		if (!joined.empty())
		{
			bool punctuation = text[0] == ',' || text[0] == '.' || text[0] == '!' || text[0] == '?' || text[0] == ':' || text[0] == ';';
			bool newline = joined.back() == '\n';
			if (!punctuation && !newline) joined += " ";
		}
		joined += text;
		if (Utf8Count(joined) > 1900)
		{
			error = "Draft is too long for Discord (2000 chars)";
			return false;
		}
		if (!ReplaceDraft(joined, error)) return false;
		m_segments.push_back(text);
		if (m_segments.size() > 40) m_segments.erase(m_segments.begin());
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_status.m_draft = joined;
			m_status.m_last_action = "Inserted: " + text.substr(0, 80);
		}
		return true;
	}

	void C_S2t::RefreshDraft()
	{
		std::lock_guard<std::recursive_mutex> guard(m_action_lock);
		std::string error;
		std::string text;
		if (ReadDraftText(text, error))
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_draft = text;
			m_status.m_error.clear();
		}
		else
		{
			SetStatus("Read failed", error);
		}
	}

	void C_S2t::SendDraft()
	{
		std::lock_guard<std::recursive_mutex> guard(m_action_lock);
		std::string error;
		std::string current;
		if (!ReadDraftText(current, error))
		{
			SetStatus("Send failed", error);
			return;
		}
		if (Trimmed(current).empty())
		{
			SetStatus("Nothing to send", "Draft is empty");
			return;
		}
		if (!EnsureDiscord("send", false, error))
		{
			SetStatus("Send failed", error);
			return;
		}
		S_S2tConfig cfg = Config();
		if (cfg.m_ctrl_enter) Chord(VK_RETURN, true, false);
		else TapKey(VK_RETURN);
		Sleep(120);
		m_undo.clear();
		m_segments.clear();
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_draft.clear();
			m_status.m_last_action = "Sent";
			m_status.m_state = "Listening";
		}
	}

	void C_S2t::ClearDraft()
	{
		std::lock_guard<std::recursive_mutex> guard(m_action_lock);
		std::string error;
		std::string current;
		if (ReadDraftText(current, error)) m_undo = current;
		if (!ReplaceDraft("", error))
		{
			SetStatus("Clear failed", error);
			return;
		}
		m_segments.clear();
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_draft.clear();
			m_status.m_last_action = "Draft cleared";
			m_status.m_error.clear();
		}
	}

	void C_S2t::Undo()
	{
		std::lock_guard<std::recursive_mutex> guard(m_action_lock);
		if (m_undo.empty())
		{
			SetStatus("Nothing to undo", "Undo buffer is empty");
			return;
		}
		std::string error;
		if (!ReplaceDraft(m_undo, error))
		{
			SetStatus("Undo failed", error);
			return;
		}
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_draft = m_undo;
			m_status.m_last_action = "Undone";
		}
	}

	std::string C_S2t::ChatContext()
	{
		S_S2tStatus status = Status();
		if (status.m_channel_id.empty() || m_token.empty()) return "";
		C_DiscordClient client;
		client.SetToken(m_token);
		std::vector<C_Json> raw;
		if (!client.FetchMessages(status.m_channel_id, 18, "", raw)) return "";
		std::sort(raw.begin(), raw.end(), [](const C_Json& a, const C_Json& b) {
			return C_DiscordClient::SnowflakeTime(a.GetText("id")) < C_DiscordClient::SnowflakeTime(b.GetText("id"));
		});
		std::string out;
		for (size_t i = 0; i < raw.size(); i++)
		{
			std::string text = raw[i].GetText("content");
			if (text.empty()) continue;
			if (text.size() > 350) text = text.substr(0, 350) + "...";
			const C_Json* author = raw[i].Find("author");
			std::string name = author ? author->GetText("global_name") : "";
			if (name.empty() && author) name = author->GetText("username");
			if (name.empty()) name = "user";
			out += name + ": " + text + "\n";
			if (out.size() > 5000) break;
		}
		return Trimmed(out);
	}

	bool C_S2t::GenerateWithLlm(const std::string& instruction, std::string& out, std::string& error)
	{
		out.clear();
		error.clear();
		if (m_llm_model.empty())
		{
			error = "LLM model is not configured";
			return false;
		}
		S_S2tStatus status = Status();
		std::string system = "Ты пишешь текст в поле сообщения Discord от лица пользователя. Верни только готовый текст для вставки, без кавычек, без пояснений и без блоков кода. Учитывай черновик и последние сообщения канала: продолжай мысль, отвечай по смыслу, не повторяй уже написанное. Пиши живым русским языком, без канцелярита и без длинных тире. Если просят найти информацию, дай короткий конкретный ответ по знаниям и контексту.";
		std::string user = "Канал: " + status.m_channel_name + "\n";
		user += "Черновик:\n" + (status.m_draft.empty() ? std::string("(пусто)") : status.m_draft) + "\n\n";
		std::string context = ChatContext();
		user += "Последние сообщения:\n" + (context.empty() ? std::string("(нет)") : context) + "\n\n";
		user += "Задача:\n" + instruction;
		bool ok = false;
		if (!m_llm_model.empty()) ok = m_llm.ChatSingle(m_llm_model, system, user, out, error);
		else ok = m_llm.Chat(system, user, out, error);
		if (!ok) return false;
		out = Trimmed(out);
		if (out.size() >= 3 && out.substr(0, 3) == "```")
		{
			size_t end = out.rfind("```");
			if (end != std::string::npos && end > 3)
			{
				out = Trimmed(out.substr(3, end - 3));
				size_t nl = out.find('\n');
				if (nl != std::string::npos && out.substr(0, nl).find(' ') == std::string::npos) out = out.substr(nl + 1);
			}
		}
		if (out.size() >= 2 && ((out.front() == '"' && out.back() == '"') || (out.front() == '«' && out.back() == '»')))
			out = Trimmed(out.substr(1, out.size() - 2));
		if (out.empty())
		{
			error = "LLM returned empty text";
			return false;
		}
		return true;
	}

	namespace
	{
		std::string StripStyleWords(const std::string& text)
		{
			std::string out = text;
			const char* words[] = { " жирным", " жирный", " жирную", " жирная", " болдом", " болд", " курсивом", " курсив", " италиком", " подчеркнутым", " подчеркнутый", " зачеркнутым", " зачеркнутый", " спойлером", " моно", " кодом", " сделай", " поставь", " выдели", " оберни", " примени" };
			for (const char* word : words) out = ReplaceAll(out, word, "");
			return Trimmed(out);
		}

		std::string LastWord(const std::string& text)
		{
			size_t end = text.size();
			while (end > 0)
			{
				size_t p = end - 1;
				while (p > 0 && ((unsigned char)text[p] & 0xC0) == 0x80) p--;
				size_t len = 0;
				unsigned cp = Utf8Next(text, p, len);
				if (IsWordChar(cp)) break;
				end = p;
			}
			size_t start = end;
			while (start > 0)
			{
				size_t p = start - 1;
				while (p > 0 && ((unsigned char)text[p] & 0xC0) == 0x80) p--;
				size_t len = 0;
				unsigned cp = Utf8Next(text, p, len);
				if (!IsWordChar(cp)) break;
				start = p;
			}
			return text.substr(start, end - start);
		}

		std::string FirstWord(const std::string& text)
		{
			size_t at = 0;
			while (at < text.size() && IsSpaceChar((unsigned char)text[at])) at++;
			size_t start = at;
			while (at < text.size())
			{
				size_t len = 0;
				unsigned cp = Utf8Next(text, at, len);
				if (!IsWordChar(cp)) break;
				at += len ? len : 1;
			}
			return text.substr(start, at - start);
		}

		std::string CleanTarget(const std::string& text)
		{
			std::string out = Trimmed(text);
			out = ReplaceAll(out, "\"", "");
			out = ReplaceAll(out, "'" , "");
			out = ReplaceAll(out, "«", "");
			out = ReplaceAll(out, "»", "");
			out = TrimChars(out, " .,!?;:");
			return Trimmed(out);
		}

		std::string AfterMarker(const std::string& text, const std::string& marker)
		{
			size_t at = text.find(marker);
			if (at == std::string::npos) return "";
			return Trimmed(text.substr(at + marker.size()));
		}

		bool IsDeleteVerb(const std::string& text)
		{
			return Contains(text, "удали") || Contains(text, "сотри") || Contains(text, "убери") || Contains(text, "очисти");
		}

		std::string StyleFrom(const std::string& text)
		{
			if ((Contains(text, "жирн") || Contains(text, "болд")) && (Contains(text, "курсив") || Contains(text, "италик"))) return "bolditalic";
			if (Contains(text, "жирн") || Contains(text, "болд")) return "bold";
			if (Contains(text, "курсив") || Contains(text, "италик")) return "italic";
			if (Contains(text, "подчерк")) return "underline";
			if (Contains(text, "зачерк") || Contains(text, "страйк")) return "strike";
			if (Contains(text, "спойлер")) return "spoiler";
			if (Contains(text, "моно") || Contains(text, "код")) return "mono";
			return "";
		}

		std::string TargetAfterWord(const std::string& text, const std::string& marker)
		{
			size_t at = text.find(marker);
			if (at == std::string::npos) return "";
			std::string rest = Trimmed(text.substr(at + marker.size()));
			if (StartsWith(rest, "на ")) rest = Trimmed(rest.substr(3));
			if (StartsWith(rest, "про ")) rest = Trimmed(rest.substr(4));
			return CleanTarget(rest);
		}

		std::string InsertAfterWord(const std::string& text, const std::string& word, const std::string& addition)
		{
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return text;
			size_t at = start + length;
			bool space = at < text.size() && (text[at] == ' ' || text[at] == '\n');
			std::string out = text.substr(0, at) + " " + addition;
			if (space) out += text.substr(at);
			else out += " " + text.substr(at);
			return CollapseSpaces(out);
		}

		std::string InsertBeforeWord(const std::string& text, const std::string& word, const std::string& addition)
		{
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return text;
			return CollapseSpaces(text.substr(0, start) + addition + " " + text.substr(start));
		}

		std::string ReplaceAnchorWord(const std::string& text, const std::string& word, const std::string& addition)
		{
			size_t start = 0, length = 0;
			if (!FindWord(text, word, start, length, true)) return text;
			return CollapseSpaces(text.substr(0, start) + addition + text.substr(start + length));
		}
	}

	bool C_S2t::HandleCommand(const std::string& raw, bool& handled, std::string& error)
	{
		handled = false;
		error.clear();
		std::string base = Trimmed(raw);
		std::string lower = LowerRu(base);
		std::string clean = TrimChars(lower, " .,!?;:");
		if (clean.empty()) return true;

		bool llm = clean == "ллм" || StartsWith(clean, "ллм ") || Contains(clean, " ллм") || Contains(clean, "эл эл эм") || Contains(clean, "найди инфу") || Contains(clean, "найти инфу") || Contains(clean, "поищи инфу") || StartsWith(clean, "найди") || StartsWith(clean, "поищи") || StartsWith(clean, "сгенерируй") || StartsWith(clean, "придумай") || StartsWith(clean, "расскажи") || StartsWith(clean, "объясни") || StartsWith(clean, "ответь на") || StartsWith(clean, "перепиши") || StartsWith(clean, "сократи") || StartsWith(clean, "вставь") || StartsWith(clean, "добавь") || StartsWith(clean, "допиши") || (Contains(clean, "после слова ") && (Contains(clean, "вставь") || Contains(clean, "добавь") || Contains(clean, "напиши") || Contains(clean, "допиши"))) || (Contains(clean, "перед словом ") && (Contains(clean, "вставь") || Contains(clean, "добавь") || Contains(clean, "напиши") || Contains(clean, "допиши"))) || (Contains(clean, "вместо слова ") && !StartsWith(clean, "замени") && (Contains(clean, "напиши") || Contains(clean, "вставь")));
		if (llm)
		{
			handled = true;
			std::string instruction = base;
			std::string low_instruction = lower;
			size_t marker = low_instruction.find("через ллм");
			if (marker != std::string::npos) instruction = Trimmed(instruction.substr(0, marker) + instruction.substr(marker + std::string("через ллм").size()));
			else if (StartsWith(low_instruction, "ллм")) instruction = Trimmed(instruction.substr(3));
			if (instruction.empty())
			{
				error = "LLM instruction is empty";
				return true;
			}
			std::string draft;
			if (!ReadDraftText(draft, error)) return true;
			m_undo = draft;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = draft;
			}
			SetStatus("Generating text", "");
			std::string generated;
			if (!GenerateWithLlm(instruction, generated, error)) return true;
			std::string next = draft;
			if (Contains(clean, "в начало") || Contains(clean, "в начал"))
			{
				next = generated;
				if (!draft.empty()) next += " " + draft;
			}
			else if (Contains(clean, "после слова ")) { std::string target = CleanTarget(FirstWord(AfterMarker(clean, "после слова "))); next = InsertAfterWord(draft, target, generated); if (next == draft) { error = "Anchor word not found"; return true; } }
			else if (Contains(clean, "перед словом ")) { std::string target = CleanTarget(FirstWord(AfterMarker(clean, "перед словом "))); next = InsertBeforeWord(draft, target, generated); if (next == draft) { error = "Anchor word not found"; return true; } }
			else if (Contains(clean, "вместо слова ")) { std::string target = CleanTarget(FirstWord(AfterMarker(clean, "вместо слова "))); next = ReplaceAnchorWord(draft, target, generated); if (next == draft) { error = "Anchor word not found"; return true; } }
			else
			{
				next = draft;
				if (!next.empty()) next += " ";
				next += generated;
			}
			if (!ReplaceDraft(next, error)) return true;
			m_segments.push_back(generated);
			if (m_segments.size() > 40) m_segments.erase(m_segments.begin());
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = next;
				m_status.m_last_action = "LLM inserted";
			}
			return true;
		}

		bool send = clean == "отправь" || clean == "отправить" || clean == "скинь" || clean == "кинь" || clean == "кидай" || clean == "запости" || clean == "опубликуй" || StartsWith(clean, "отправь соо") || StartsWith(clean, "отправь сообщ") || StartsWith(clean, "отправь текст") || StartsWith(clean, "отправь это") || StartsWith(clean, "отправь все") || StartsWith(clean, "отправь всё") || StartsWith(clean, "отправь сейчас") || StartsWith(clean, "отправь ка") || StartsWith(clean, "отправляй") || StartsWith(clean, "скинь соо") || StartsWith(clean, "скинь сообщ") || StartsWith(clean, "скинь текст") || StartsWith(clean, "скинь это") || StartsWith(clean, "скинь всё") || StartsWith(clean, "скинь все") || StartsWith(clean, "кинь сообщ") || StartsWith(clean, "кинь текст");
		if (send)
		{
			handled = true;
			SendDraft();
			return true;
		}

		if (IsDeleteVerb(clean) && (Contains(clean, "все") || Contains(clean, "всё") || Contains(clean, "весь текст") || Contains(clean, "поле") || Contains(clean, "написанное")))
		{
			handled = true;
			ClearDraft();
			return true;
		}

		if (clean == "верни" || clean == "отмени" || clean == "undo" || StartsWith(clean, "верни последн"))
		{
			handled = true;
			Undo();
			return true;
		}

		if ((Contains(clean, "убери") || Contains(clean, "сними")) && (Contains(clean, "формат") || Contains(clean, "разметк") || Contains(clean, "стил")))
		{
			handled = true;
			std::string draft;
			if (!ReadDraftText(draft, error)) return true;
			m_undo = draft;
			std::string next = StripMarkdown(draft);
			if (next == draft)
			{
				error = "Draft has no formatting";
				return true;
			}
			if (!ReplaceDraft(next, error)) return true;
			m_segments.clear();
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = next;
				m_status.m_last_action = "Formatting removed";
			}
			return true;
		}

		std::string style = StyleFrom(clean);
		bool style_action = Contains(clean, "сделай") || Contains(clean, "поставь") || Contains(clean, "выдели") || Contains(clean, "оберни") || Contains(clean, "примени");
		bool style_target_hint = Contains(clean, "слово") || Contains(clean, "слове") || Contains(clean, "букв") || Contains(clean, "текст") || Contains(clean, "предлож");
		bool style_explicit = Contains(clean, "жирным") || Contains(clean, "болдом") || Contains(clean, "курсивом") || Contains(clean, "италиком") || Contains(clean, "подчеркнутым") || Contains(clean, "зачеркнутым") || Contains(clean, "спойлером") || Contains(clean, "моно");
		bool style_direct = StartsWith(clean, "жирным ") || StartsWith(clean, "болдом ") || StartsWith(clean, "курсивом ") || StartsWith(clean, "подчеркнутым ") || StartsWith(clean, "зачеркнутым ") || StartsWith(clean, "спойлером ") || StartsWith(clean, "моно ");
		bool format_cmd = !style.empty() && (style_action || style_direct || (style_target_hint && style_explicit));
		if (format_cmd)
		{
			handled = true;
			std::string target;
			std::string letter;
			size_t b = clean.find("букв");
			if (b != std::string::npos)
			{
				std::string rest = Trimmed(clean.substr(b + std::string("букв").size()));
				if (StartsWith(rest, "у ")) rest = Trimmed(rest.substr(2));
				size_t len = 0;
				Utf8Next(rest, 0, len);
				if (len) letter = rest.substr(0, len);
				size_t w = rest.find("слов");
				if (w != std::string::npos) target = TargetAfterWord(rest, "слове ");
				if (target.empty() && w != std::string::npos) target = TargetAfterWord(rest, "слово ");
			}
			if (target.empty()) target = TargetAfterWord(clean, "слово ");
			if (target.empty()) target = TargetAfterWord(clean, "слове ");
			if (target.empty())
			{
				const char* markers[] = { "жирным ", "жирный ", "болдом ", "болд ", "курсивом ", "курсив ", "италиком ", "подчеркнутым ", "зачеркнутым ", "спойлером ", "моно " };
				for (const char* marker : markers)
				{
					if (!Contains(clean, marker)) continue;
					target = TargetAfterWord(clean, marker);
					if (!target.empty()) break;
				}
			}
			if (target.empty() && letter.empty())
			{
				const char* roots[] = { "жирн", "болд", "курсив", "италик", "подчерк", "зачерк", "спойлер", "моно" };
				for (const char* root : roots)
				{
					size_t at = clean.find(root);
					if (at == std::string::npos) continue;
					std::string prefix = Trimmed(clean.substr(0, at));
					const char* commands[] = { "сделай ", "поставь ", "выдели ", "оберни ", "примени ", "слово ", "слове ", "текст " };
					for (const char* command : commands)
					{
						if (StartsWith(prefix, command)) { prefix = Trimmed(prefix.substr(std::string(command).size())); break; }
					}
					target = LastWord(prefix);
					if (!target.empty()) break;
				}
			}
			target = StripStyleWords(target);
			std::string draft;
			if (!ReadDraftText(draft, error)) return true;
			if (target.empty() && !letter.empty())
			{
				size_t end = draft.size();
				while (end > 0 && !IsWordChar((unsigned char)draft[end - 1])) end--;
				size_t start = end;
				while (start > 0 && IsWordChar((unsigned char)draft[start - 1])) start--;
				if (end > start) target = draft.substr(start, end - start);
			}
			bool whole_text = Contains(clean, "весь текст") || Contains(clean, "все текст") || Contains(clean, "весь черновик") || Contains(clean, "всё сообщение");
			if (target.empty() && !whole_text)
			{
				error = "Say which word to format";
				return true;
			}
			m_undo = draft;
			std::string next = draft;
			if (whole_text)
			{
				if (Trimmed(draft).empty())
				{
					error = "Draft is empty";
					return true;
				}
				std::string mark = MarkForStyle(style);
				next = mark + draft + mark;
			}
			else if (!Contains(clean, "убери") && !Contains(clean, "сними"))
			{
				if (!FormatWord(next, target, letter, style))
				{
					error = "Word not found in the draft";
					return true;
				}
			}
			else
			{
				next = StripMarkdown(next);
			}
			if (!ReplaceDraft(next, error)) return true;
			m_segments.clear();
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = next;
				m_status.m_last_action = "Formatted: " + style;
			}
			return true;
		}

		if (StartsWith(clean, "замени") || Contains(clean, "замени слово"))
		{
			handled = true;
			size_t start = lower.find("замени");
			std::string rest = Trimmed(base.substr(start + std::string("замени").size()));
			size_t on = LowerRu(rest).find(" на ");
			if (on == std::string::npos)
			{
				error = "Say: replace word X with Y";
				return true;
			}
			std::string left = Trimmed(rest.substr(0, on));
			std::string right = CleanTarget(rest.substr(on + 4));
			size_t w = LowerRu(left).find("слово ");
			if (w != std::string::npos) left = Trimmed(left.substr(w + std::string("слово ").size()));
			left = CleanTarget(left);
			if (left.empty() || right.empty())
			{
				error = "Say: replace word X with Y";
				return true;
			}
			std::string draft;
			if (!ReadDraftText(draft, error)) return true;
			m_undo = draft;
			std::string next = ReplaceWord(draft, left, right);
			if (next == draft)
			{
				error = "Word not found in the draft";
				return true;
			}
			if (!ReplaceDraft(next, error)) return true;
			m_segments.clear();
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = next;
				m_status.m_last_action = "Replaced word";
			}
			return true;
		}

		if (IsDeleteVerb(clean))
		{
			handled = true;
			bool target_word = clean.find("слово ") != std::string::npos && !Contains(clean, "последн");
			if (target_word)
			{
				std::string target = CleanTarget(AfterMarker(clean, "слово "));
				if (target.empty())
				{
					error = "Say which word to delete";
					return true;
				}
				std::string draft;
				if (!ReadDraftText(draft, error)) return true;
				m_undo = draft;
				std::string next = RemoveWord(draft, target);
				if (next == draft)
				{
					error = "Word not found in the draft";
					return true;
				}
				if (!ReplaceDraft(next, error)) return true;
				m_segments.clear();
				{
					std::lock_guard<std::mutex> guard(m_lock);
					m_status.m_draft = next;
					m_status.m_last_action = "Deleted word";
				}
				return true;
			}
			int count = ParseCount(clean);
			int kind = 0;
			if (Contains(clean, "символ")) kind = 3;
			else if (Contains(clean, "предлож")) kind = 1;
			else if (Contains(clean, "строк") || Contains(clean, "строч")) kind = 2;
			else if (Contains(clean, "соо") || Contains(clean, "сообщ")) kind = 4;
			std::string draft;
			if (!ReadDraftText(draft, error)) return true;
			if (Trimmed(draft).empty())
			{
				SetStatus("Ready", "Draft is already empty");
				return true;
			}
			m_undo = draft;
			std::string next = draft;
			if (kind == 4)
			{
				int removed = 0;
				while (removed < count && !m_segments.empty())
				{
					std::string segment = m_segments.back();
					size_t at = next.rfind(segment);
					if (at == std::string::npos) break;
					std::string before = Trimmed(next.substr(0, at));
					std::string after = Trimmed(next.substr(at + segment.size()));
					next = before;
					if (!after.empty()) next += (next.empty() ? "" : " ") + after;
					m_segments.pop_back();
					removed++;
				}
				if (removed == 0) next = RemoveLastWords(draft, count);
			}
			else if (kind == 3) next = RemoveLastChars(draft, count);
			else if (kind == 1) next = RemoveLastSentences(draft, count);
			else if (kind == 2) next = RemoveLastLines(draft, count);
			else next = RemoveLastWords(draft, count);
			if (kind != 4) m_segments.clear();
			if (next == draft)
			{
				error = "Nothing to delete";
				return true;
			}
			if (!ReplaceDraft(next, error)) return true;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_draft = next;
				m_status.m_last_action = "Deleted " + FormatI32(count);
			}
			return true;
		}

		return true;
	}

	void C_S2t::PushTranscript(const std::string& text)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_status.m_last_text = text;
	}

	void C_S2t::HandleCommandOrInsert(const std::string& text)
	{
		bool handled = false;
		std::string error;
		HandleCommand(text, handled, error);
		if (handled)
		{
			if (!error.empty()) SetStatus("Command error", error);
			else SetStatus("Ready", "");
			return;
		}
		S_S2tConfig cfg = Config();
		std::string clean = CleanSpeech(text, cfg.m_punctuation);
		if (clean.empty()) return;
		if (!AppendToDraft(clean, error))
		{
			SetStatus("Insert failed", error);
			return;
		}
		SetStatus("Ready", "");
	}

	void C_S2t::HandleTranscript(const std::string& text)
	{
		std::string trimmed = Trimmed(text);
		if (trimmed.empty()) return;
		PushTranscript(trimmed);
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_status.m_busy = true;
			m_status.m_state = "Handling";
		}
		std::lock_guard<std::recursive_mutex> guard(m_action_lock);
		HandleCommandOrInsert(trimmed);
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_busy = false;
			if (m_status.m_state == "Handling") m_status.m_state = "Ready";
		}
	}

	namespace
	{
		std::vector<float> Resample(const std::vector<float>& input, int from, int to)
		{
			if (input.empty() || from <= 0 || to <= 0) return std::vector<float>();
			if (from == to) return input;
			size_t count = (size_t)((double)input.size() * (double)to / (double)from);
			if (count < 1) count = 1;
			std::vector<float> out(count);
			for (size_t i = 0; i < count; i++)
			{
				double pos = (double)i * (double)from / (double)to;
				size_t a = (size_t)pos;
				size_t b = a + 1 < input.size() ? a + 1 : a;
				double frac = pos - (double)a;
				out[i] = (float)(input[a] * (1.0 - frac) + input[b] * frac);
			}
			return out;
		}

		bool WriteWav(const std::string& path, const std::vector<short>& samples, int rate)
		{
			std::ofstream file(path, std::ios::binary | std::ios::trunc);
			if (!file) return false;
			u32 data_size = (u32)(samples.size() * sizeof(short));
			u32 riff_size = 36 + data_size;
			u16 channels = 1;
			u16 bits = 16;
			u32 byte_rate = (u32)rate * channels * bits / 8;
			u16 block_align = channels * bits / 8;
			char header[44] = {};
			memcpy(header, "RIFF", 4);
			memcpy(header + 4, &riff_size, 4);
			memcpy(header + 8, "WAVEfmt ", 8);
			u32 fmt_size = 16;
			memcpy(header + 16, &fmt_size, 4);
			u16 pcm = 1;
			memcpy(header + 20, &pcm, 2);
			memcpy(header + 22, &channels, 2);
			memcpy(header + 24, &rate, 4);
			memcpy(header + 28, &byte_rate, 4);
			memcpy(header + 32, &block_align, 2);
			memcpy(header + 34, &bits, 2);
			memcpy(header + 36, "data", 4);
			memcpy(header + 40, &data_size, 4);
			file.write(header, sizeof(header));
			if (data_size) file.write((const char*)samples.data(), data_size);
			return file.good();
		}

		std::string TempWavPath()
		{
			static std::atomic<unsigned> counter{ 0 };
			char dir[MAX_PATH] = {};
			GetTempPathA(MAX_PATH, dir);
			return std::string(dir) + "AvirA_s2t_" + FormatU32(GetCurrentProcessId()) + "_" + FormatU32(counter.fetch_add(1)) + ".wav";
		}

		int BytesPerSample(const WAVEFORMATEX* fmt, bool& is_float)
		{
			is_float = false;
			if (!fmt) return 2;
			if (fmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) is_float = true;
			else if (fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE && fmt->cbSize >= 22)
			{
				const WAVEFORMATEXTENSIBLE* ext = (const WAVEFORMATEXTENSIBLE*)fmt;
				if (IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) is_float = true;
			}
			return fmt->wBitsPerSample / 8;
		}
	}

	void C_S2t::AudioLoop()
	{
		HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		IMMDeviceEnumerator* enumerator = nullptr;
		IMMDevice* device = nullptr;
		IAudioClient* client = nullptr;
		IAudioCaptureClient* capture = nullptr;
		bool ready = false;
		int rate = 48000;
		int channels = 1;
		int bytes = 4;
		bool is_float = true;
		float noise = 0.0025f;
		DWORD listen_started = 0;
		auto release = [&]() {
			if (client) { client->Stop(); client->Release(); client = nullptr; }
			if (capture) { capture->Release(); capture = nullptr; }
			if (device) { device->Release(); device = nullptr; }
			if (enumerator) { enumerator->Release(); enumerator = nullptr; }
			ready = false;
		};
		auto set_recording = [this](bool value) {
			std::lock_guard<std::mutex> guard(m_lock);
			m_status.m_recording = value;
			m_status.m_state = value ? "Recording" : (m_cfg.m_bind && m_cfg.m_mode == 1 ? "Hold to talk" : "Listening");
		};
		while (m_running.load())
		{
			std::shared_ptr<const S_S2tConfig> cfg = m_run_cfg;
			if (!cfg) break;
			if (!ready)
			{
				release();
				HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&enumerator);
				if (SUCCEEDED(hr) && enumerator)
				{
					if (!cfg->m_device.empty()) hr = enumerator->GetDevice(Widen(cfg->m_device).c_str(), &device);
					else
					{
						hr = enumerator->GetDefaultAudioEndpoint(eCapture, eCommunications, &device);
						if (FAILED(hr) || !device) hr = enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &device);
					}
				}
				if (SUCCEEDED(hr) && device) hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&client);
				WAVEFORMATEX* format = nullptr;
				if (SUCCEEDED(hr) && client) hr = client->GetMixFormat(&format);
				if (SUCCEEDED(hr) && client && format)
				{
					rate = (int)format->nSamplesPerSec;
					channels = format->nChannels > 0 ? format->nChannels : 1;
					bytes = BytesPerSample(format, is_float);
					if (bytes <= 0) bytes = 4;
					hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 10000000, 0, format, nullptr);
				}
				if (format) CoTaskMemFree(format);
				if (SUCCEEDED(hr) && client) hr = client->GetService(__uuidof(IAudioCaptureClient), (void**)&capture);
				if (SUCCEEDED(hr) && client) hr = client->Start();
				if (FAILED(hr) || !client || !capture)
				{
					release();
					{
						std::lock_guard<std::mutex> guard(m_lock);
						m_status.m_audio = false;
						m_status.m_state = "Microphone error";
						m_status.m_error = "Cannot open the selected microphone";
					}
					for (int i = 0; i < 15 && m_running.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
					continue;
				}
				ready = true;
				m_segment_rate = rate;
				m_segment.clear();
				m_pre_roll.clear();
				m_speech_active = false;
				m_speech_frames = 0;
				m_silence_frames = 0;
				listen_started = 0;
				m_hold_state.store(0);
				{
					std::lock_guard<std::mutex> guard(m_lock);
					m_status.m_audio = true;
					m_status.m_state = cfg->m_bind && cfg->m_mode == 1 ? "Hold to talk" : "Listening";
					m_status.m_error.clear();
				}
			}
			UINT32 packet = 0;
			HRESULT hr = capture ? capture->GetNextPacketSize(&packet) : E_FAIL;
			if (FAILED(hr))
			{
				release();
				std::this_thread::sleep_for(std::chrono::milliseconds(400));
				continue;
			}
			if (!packet)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
				continue;
			}
			BYTE* data = nullptr;
			UINT32 frames = 0;
			DWORD flags = 0;
			hr = capture ? capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr) : E_FAIL;
			if (FAILED(hr))
			{
				release();
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				continue;
			}
			std::vector<float> mono;
			mono.reserve(frames);
			if (frames && data)
			{
				for (UINT32 f = 0; f < frames; f++)
				{
					double sum = 0.0;
					for (int c = 0; c < channels; c++)
					{
						size_t index = (size_t)f * (size_t)channels + (size_t)c;
						if (flags & AUDCLNT_BUFFERFLAGS_SILENT) continue;
						if (is_float && bytes == 4) sum += ((const float*)data)[index];
						else if (bytes == 2) sum += ((const short*)data)[index] / 32768.0;
						else if (bytes == 4) sum += ((const int*)data)[index] / 2147483648.0;
						else if (bytes == 3)
						{
							const unsigned char* p = data + index * 3;
							int value = (int)p[0] | ((int)p[1] << 8) | ((int)p[2] << 16);
							if (value & 0x800000) value |= ~0xFFFFFF;
							sum += value / 8388608.0;
						}
					}
					mono.push_back((float)(sum / (double)channels));
				}
			}
			if (capture) capture->ReleaseBuffer(frames);
			if (mono.empty()) continue;
			double energy = 0.0;
			for (float value : mono) energy += (double)value * value;
			float rms = (float)sqrt(energy / (double)mono.size());
			m_mic_level.store((std::min)(1.0f, rms * 9.0f));
			bool hold_mode = cfg->m_bind && cfg->m_mode == 1 && cfg->m_hotkey > 0;
			bool hold = hold_mode && m_hold.load();
			int previous_hold = m_hold_state.exchange(hold ? 1 : 0);
			if (hold_mode)
			{
				if (hold && previous_hold == 0)
				{
					m_segment.clear();
					m_segment_rate = rate;
					m_voiced_ms = 100000;
					set_recording(true);
				}
				if (hold)
				{
					m_segment.insert(m_segment.end(), mono.begin(), mono.end());
					size_t max_samples = (size_t)((u64)cfg->m_max_ms * (u64)rate / 1000ull);
					if (m_segment.size() >= max_samples)
					{
						FinalizeSegment();
						m_voiced_ms = 100000;
						set_recording(true);
					}
				}
				else if (!hold && previous_hold != 0)
				{
					set_recording(false);
					FinalizeSegment();
					set_recording(false);
				}
				continue;
			}
			if (!listen_started) listen_started = GetTickCount();
			if (!m_speech_active && GetTickCount() - listen_started < 550)
			{
				if (rms < 0.06f) noise = noise * 0.55f + rms * 0.45f;
				m_pre_roll.push_back(mono);
				if (m_pre_roll.size() > 8) m_pre_roll.erase(m_pre_roll.begin());
				continue;
			}
			float threshold = (std::min)(0.10f, (std::max)(0.009f, noise * 2.5f));
			bool speech = rms > threshold;
			int frame_ms = (int)((u64)frames * 1000ull / (u64)(rate > 0 ? rate : 16000));
			if (!m_speech_active) noise = noise * 0.995f + rms * 0.005f;
			else noise = noise * 0.999f + rms * 0.001f;
			if (!m_speech_active && !speech)
			{
				m_speech_frames = 0;
				m_speech_ms = 0;
				m_pre_roll.push_back(mono);
				if (m_pre_roll.size() > 8) m_pre_roll.erase(m_pre_roll.begin());
				continue;
			}
			if (!m_speech_active && speech)
			{
				m_speech_frames++;
				m_speech_ms += frame_ms;
				if (m_speech_frames < 2 || m_speech_ms < 90) continue;
				m_segment.clear();
				for (const std::vector<float>& item : m_pre_roll) m_segment.insert(m_segment.end(), item.begin(), item.end());
				m_pre_roll.clear();
				m_speech_active = true;
				m_silence_frames = 0;
				m_voiced_ms = 0;
				set_recording(true);
			}
			m_segment.insert(m_segment.end(), mono.begin(), mono.end());
			if (speech) { m_silence_frames = 0; m_voiced_ms += frame_ms; }
			else m_silence_frames += frame_ms;
			size_t max_samples = (size_t)((u64)cfg->m_max_ms * (u64)rate / 1000ull);
			if (m_silence_frames >= cfg->m_silence_ms || m_segment.size() >= max_samples) FinalizeSegment();
		}
		release();
		if (SUCCEEDED(com)) CoUninitialize();
	}

	void C_S2t::FinalizeSegment()
	{
		if (m_segment.size() < (size_t)(m_segment_rate / 8) || m_voiced_ms < 110)
		{
			m_segment.clear();
			m_speech_active = false;
			m_silence_frames = 0;
			m_speech_ms = 0;
			m_voiced_ms = 0;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_recording = false;
				if (m_status.m_state == "Recording") m_status.m_state = "Listening";
			}
			return;
		}
		std::vector<float> samples;
		samples.swap(m_segment);
		EnqueueSegment(std::move(samples), m_segment_rate);
		m_speech_active = false;
		m_silence_frames = 0;
		m_speech_frames = 0;
		m_speech_ms = 0;
		m_voiced_ms = 0;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_status.m_recording = false;
			if (m_status.m_state == "Recording") m_status.m_state = "Listening";
		}
	}

	void C_S2t::EnqueueSegment(std::vector<float>&& samples, int rate)
	{
		if (samples.empty()) return;
		{
			std::lock_guard<std::mutex> guard(m_queue_lock);
			S_Segment segment;
			segment.m_samples = std::move(samples);
			segment.m_rate = rate;
			m_queue.push_back(std::move(segment));
			while (m_queue.size() > 6) m_queue.pop_front();
		}
		m_queue_cv.notify_one();
	}

	void C_S2t::WorkerLoop()
	{
		while (true)
		{
			S_Segment segment;
			{
				std::unique_lock<std::mutex> lock(m_queue_lock);
				m_queue_cv.wait_for(lock, std::chrono::milliseconds(200), [this]() { return !m_running.load() || !m_queue.empty(); });
				if (!m_running.load() && m_queue.empty()) break;
				if (m_queue.empty()) continue;
				segment = std::move(m_queue.front());
				m_queue.pop_front();
			}
			std::shared_ptr<const S_S2tConfig> cfg = m_run_cfg;
			if (!cfg) break;
			std::vector<float> resampled = Resample(segment.m_samples, segment.m_rate, 16000);
			if (resampled.empty()) continue;
			std::vector<short> pcm;
			pcm.reserve(resampled.size());
			for (float value : resampled)
			{
				if (value > 1.0f) value = 1.0f;
				if (value < -1.0f) value = -1.0f;
				pcm.push_back((short)(value * 32767.0f));
			}
			std::string path = TempWavPath();
			if (!WriteWav(path, pcm, 16000))
			{
				SetStatus("Audio error", "Cannot write temporary WAV");
				continue;
			}
			std::ifstream file(path, std::ios::binary);
			std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			file.close();
			DeleteFileA(path.c_str());
			if (bytes.empty())
			{
				SetStatus("Audio error", "Temporary WAV is empty");
				continue;
			}
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_busy = true;
				m_status.m_state = "Transcribing";
			}
			std::string text;
			std::string error;
			bool ok = m_stt.TranscribeEx(bytes, "audio/wav", "s2t.wav", m_stt_model.empty() ? cfg->m_stt_model : m_stt_model, cfg->m_language == "auto" ? "" : cfg->m_language, cfg->m_prompt, text, error);
			if (!ok)
			{
				{
					std::string friendly = error.empty() ? std::string("Transcription failed") : error;
					if (Contains(friendly, "model_not_found") || Contains(friendly, "speech model or endpoint not found")) friendly = "This speech model is not available on the selected provider. Choose a provider that supports audio transcription and a valid speech model.";
					else if (Contains(friendly, "HTTP 402") || Contains(friendly, "paid audio credit") || Contains(friendly, "insufficient_user_quota") || Contains(friendly, "requires at least $0.50")) friendly = "The speech provider has no audio credit. Top up its balance or choose another speech provider with audio access.";
					else if (Contains(friendly, "HTTP 401") || Contains(friendly, "invalid speech API key")) friendly = "The speech provider rejected its API key. Update the key in Settings or choose another speech provider.";
					std::lock_guard<std::mutex> guard(m_lock);
					m_status.m_busy = false;
					m_status.m_state = "Transcription error";
					m_status.m_error = friendly;
				}
				continue;
			}
			text = Trimmed(text);
			if (text.empty())
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_status.m_busy = false;
				m_status.m_state = "Listening";
				continue;
			}
			HandleTranscript(text);
		}
	}

	void C_S2t::RefreshChannel()
	{
		m_last_channel.clear();
		RefreshChannelNow();
	}

	void C_S2t::RefreshChannelNow()
	{
		std::lock_guard<std::mutex> guard(m_focus_lock);
		std::shared_ptr<const S_S2tConfig> run = m_run_cfg;
		S_S2tConfig cfg = run ? *run : Config();
		if (!FindDiscordWindow())
		{
			m_last_channel.clear();
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_channel_id.clear();
			m_status.m_channel_name = "not detected";
			m_status.m_guild_id.clear();
			m_status.m_guild_name.clear();
			m_status.m_state = "Discord is not running";
			m_status.m_error = "Open Discord and select a text channel";
			return;
		}
		std::string channel = cfg.m_manual_channel.empty() ? SelectedChannelId() : Trimmed(cfg.m_manual_channel);
		if (channel.empty())
		{
			std::lock_guard<std::mutex> lock(m_lock);
			if (m_status.m_channel_id.empty())
			{
				m_status.m_state = "Select a text channel";
				m_status.m_channel_name = "not detected";
			}
			return;
		}
		{
			std::lock_guard<std::mutex> lock(m_lock);
			if (channel == m_last_channel && !m_status.m_channel_name.empty()) return;
		}
		S_Channel info;
		std::string error;
		std::string recipient;
		bool ok = false;
		if (!m_token.empty()) ok = m_client.FetchChannel(channel, info, error, &recipient);
		std::string guild_id;
		std::string guild_name;
		std::string channel_name;
		if (ok)
		{
			guild_id = info.m_guild;
			channel_name = info.m_name.empty() ? ("channel " + channel.substr(channel.size() > 5 ? channel.size() - 5 : 0)) : info.m_name;
			if (guild_id.empty()) guild_name = "Direct Messages";
			else if (guild_id == m_status.m_guild_id && !m_guild_name.empty()) guild_name = m_guild_name;
			else
			{
				S_Guild guild;
				if (m_client.FetchGuildInfo(guild_id, guild) && !guild.m_name.empty()) guild_name = guild.m_name;
				else guild_name = "Server " + guild_id;
			}
		}
		else
		{
			channel_name = "channel " + channel.substr(channel.size() > 5 ? channel.size() - 5 : 0);
			guild_name = m_guild_name.empty() ? "Discord" : m_guild_name;
			if (m_token.empty()) error = "Account token is not configured";
		}
		m_guild_name = guild_name;
		m_last_channel = channel;
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_status.m_channel_id = channel;
			m_status.m_channel_name = channel_name;
			m_status.m_guild_id = guild_id;
			m_status.m_guild_name = guild_name;
			if (!error.empty()) m_status.m_error = error;
			else if (m_status.m_error == "Open Discord and select a text channel" || m_status.m_error == "Discord is not running") m_status.m_error.clear();
			if (m_status.m_state == "Starting" || m_status.m_state == "Select a text channel" || m_status.m_state == "Discord is not running") m_status.m_state = cfg.m_bind && cfg.m_mode == 1 ? "Hold to talk" : "Listening";
		}
	}

	void C_S2t::FocusLoop()
	{
		while (m_running.load())
		{
			RefreshChannelNow();
			for (int i = 0; i < 7 && m_running.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}

	void C_S2t::HookLoop()
	{
		m_hook_tid = GetCurrentThreadId();
		s_hook_owner = this;
		HHOOK keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, HookProc, GetModuleHandleW(nullptr), 0);
		HHOOK mouse = SetWindowsHookExW(WH_MOUSE_LL, MouseHookProc, GetModuleHandleW(nullptr), 0);
		if (!keyboard || !mouse)
		{
			if (keyboard) UnhookWindowsHookEx(keyboard);
			if (mouse) UnhookWindowsHookEx(mouse);
			SetStatus("Hotkey error", "Cannot install the keyboard or mouse hook");
			s_hook_owner = nullptr;
			return;
		}
		m_hook_handle = keyboard;
		m_mouse_hook = mouse;
		MSG message;
		while (GetMessageW(&message, nullptr, 0, 0) > 0)
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		UnhookWindowsHookEx(keyboard);
		UnhookWindowsHookEx(mouse);
		m_hook_handle = nullptr;
		m_mouse_hook = nullptr;
		s_hook_owner = nullptr;
	}

	LRESULT CALLBACK C_S2t::HookProc(int code, WPARAM wparam, LPARAM lparam)
	{
		C_S2t* owner = s_hook_owner;
		if (code == HC_ACTION && owner)
		{
			std::shared_ptr<const S_S2tConfig> cfg = owner->m_run_cfg;
			if (cfg && cfg->m_bind && cfg->m_mode == 1 && cfg->m_hotkey > 0)
			{
				const KBDLLHOOKSTRUCT* key = (const KBDLLHOOKSTRUCT*)lparam;
				if (key && NormalizeHotkeyVk((int)key->vkCode) == cfg->m_hotkey)
				{
					bool down = wparam == WM_KEYDOWN || wparam == WM_SYSKEYDOWN;
					if (down)
					{
						if (HotkeyModifiersMatch(*cfg) && !owner->m_hotkey_down.exchange(true)) owner->m_hold.store(true);
					}
					else if (owner->m_hotkey_down.exchange(false)) owner->m_hold.store(false);
				}
			}
		}
		return CallNextHookEx(nullptr, code, wparam, lparam);
	}

	LRESULT CALLBACK C_S2t::MouseHookProc(int code, WPARAM wparam, LPARAM lparam)
	{
		C_S2t* owner = s_hook_owner;
		if (code == HC_ACTION && owner && (wparam == WM_XBUTTONDOWN || wparam == WM_XBUTTONUP))
		{
			std::shared_ptr<const S_S2tConfig> cfg = owner->m_run_cfg;
			if (cfg && cfg->m_bind && cfg->m_mode == 1 && (cfg->m_hotkey == VK_XBUTTON1 || cfg->m_hotkey == VK_XBUTTON2))
			{
				const MSLLHOOKSTRUCT* mouse = (const MSLLHOOKSTRUCT*)lparam;
				if (mouse)
				{
					WORD button = HIWORD(mouse->mouseData);
					int vk = button == XBUTTON1 ? VK_XBUTTON1 : (button == XBUTTON2 ? VK_XBUTTON2 : 0);
					if (vk == cfg->m_hotkey)
					{
						if (wparam == WM_XBUTTONDOWN)
						{
							if (HotkeyModifiersMatch(*cfg))
							{
								if (!owner->m_hotkey_down.exchange(true)) owner->m_hold.store(true);
								return 1;
							}
						}
						else if (owner->m_hotkey_down.exchange(false))
						{
							owner->m_hold.store(false);
							return 1;
						}
					}
				}
			}
		}
		return CallNextHookEx(nullptr, code, wparam, lparam);
	}
}
