#pragma once
#include "AvirA.hpp"

namespace AvirA
{
	namespace TextFx
	{
		enum
		{
			FxNone = 0,
			FxGhost,
			FxBold,
			FxItalic,
			FxMono,
			FxSmallCaps,
			FxStrike,
			FxUnderline,
			FxZalgo
		};

		inline size_t Utf8Size(unsigned char c)
		{
			if (c < 0x80)
				return 1;
			if ((c & 0xE0) == 0xC0)
				return 2;
			if ((c & 0xF0) == 0xE0)
				return 3;
			if ((c & 0xF8) == 0xF0)
				return 4;
			return 1;
		}

		inline size_t CharCount(const std::string& text)
		{
			size_t n = 0;
			for (size_t i = 0; i < text.size(); i += Utf8Size((unsigned char)text[i]))
				n++;
			return n;
		}

		inline std::string Utf8FromCode(unsigned cp)
		{
			std::string out;
			if (cp < 0x80)
				out.push_back((char)cp);
			else if (cp < 0x800)
			{
				out.push_back((char)(0xC0 | (cp >> 6)));
				out.push_back((char)(0x80 | (cp & 0x3F)));
			}
			else if (cp < 0x10000)
			{
				out.push_back((char)(0xE0 | (cp >> 12)));
				out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
				out.push_back((char)(0x80 | (cp & 0x3F)));
			}
			else
			{
				out.push_back((char)(0xF0 | (cp >> 18)));
				out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
				out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
				out.push_back((char)(0x80 | (cp & 0x3F)));
			}
			return out;
		}

		inline std::string Ghost(const std::string& text)
		{
			size_t n = CharCount(text);
			if (n < 8)
				n = 8;
			std::string out;
			out.reserve(n * 3);
			for (size_t i = 0; i < n; i++)
			{
				if (i % 4 == 3)
					out += "\xE2\x80\x8B";
				else
					out += "\xE2\xA0\x80";
			}
			return out;
		}

		inline char ToBase(char c)
		{
			if (c >= 'A' && c <= 'Z')
				return 'A';
			if (c >= 'a' && c <= 'z')
				return 'a';
			return 0;
		}

		inline const char* SmallCap(char c)
		{
			switch (c)
			{
			case 'a': return "\xE1\xB4\x80";
			case 'b': return "\xCA\x99";
			case 'c': return "\xE1\xB4\x84";
			case 'd': return "\xE1\xB4\x85";
			case 'e': return "\xE1\xB4\x87";
			case 'f': return "\xEA\x9C\xB0";
			case 'g': return "\xC9\xA2";
			case 'h': return "\xCA\x9C";
			case 'i': return "\xC9\xAA";
			case 'j': return "\xE1\xB4\x8A";
			case 'k': return "\xE1\xB4\x8B";
			case 'l': return "\xCA\x9F";
			case 'm': return "\xE1\xB4\x8D";
			case 'n': return "\xC9\xB4";
			case 'o': return "\xE1\xB4\x8F";
			case 'p': return "\xE1\xB4\x98";
			case 'q': return "\xEA\x9F\xAF";
			case 'r': return "\xCA\x80";
			case 's': return "\xEA\x9C\xB1";
			case 't': return "\xE1\xB4\x9B";
			case 'u': return "\xE1\xB4\x9C";
			case 'v': return "\xE1\xB4\xA0";
			case 'w': return "\xE1\xB4\xA1";
			case 'x': return "x";
			case 'y': return "\xCA\x8F";
			case 'z': return "\xE1\xB4\x9A";
			default: return nullptr;
			}
		}

		inline std::string Fancy(const std::string& text, int mode)
		{
			std::string out;
			for (size_t i = 0; i < text.size();)
			{
				unsigned char c = (unsigned char)text[i];
				size_t sz = Utf8Size(c);
				std::string ch = text.substr(i, sz);
				i += sz;
				bool ascii_letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
				bool ascii_digit = (c >= '0' && c <= '9');
				if (mode == FxBold || mode == FxItalic || mode == FxMono)
				{
					if (ascii_letter || ascii_digit)
					{
						char base = ToBase((char)c);
						unsigned cp = 0;
						if (mode == FxBold)
						{
							if (ascii_digit)
								cp = 0x1D7CE + (unsigned)(c - '0');
							else if (base == 'A')
								cp = 0x1D400 + (unsigned)(c - 'A');
							else
								cp = 0x1D41A + (unsigned)(c - 'a');
						}
						else if (mode == FxItalic)
						{
							if (base == 'A')
								cp = 0x1D434 + (unsigned)(c - 'A');
							else
								cp = 0x1D44E + (unsigned)(c - 'a');
							if ((char)c == 'h')
							{
								out += "\xE2\x84\x8E";
								continue;
							}
						}
						else
						{
							if (ascii_digit)
								cp = 0x1D7F6 + (unsigned)(c - '0');
							else if (base == 'A')
								cp = 0x1D670 + (unsigned)(c - 'A');
							else
								cp = 0x1D68A + (unsigned)(c - 'a');
						}
						out += Utf8FromCode(cp);
						continue;
					}
					out += ch;
					continue;
				}
				if (mode == FxSmallCaps && ascii_letter && c >= 'a' && c <= 'z')
				{
					const char* sc = SmallCap((char)c);
					if (sc)
						out += sc;
					else
						out += ch;
					continue;
				}
				if (mode == FxStrike || mode == FxUnderline)
				{
					out += ch;
					out += mode == FxStrike ? "\xCC\xB6" : "\xCC\xB2";
					continue;
				}
				out += ch;
			}
			return out;
		}

		inline std::string Zalgo(const std::string& text, int intensity)
		{
			static const char* ups[] = { "\xCC\x80", "\xCC\x81", "\xCC\x82", "\xCC\x83", "\xCC\x86", "\xCC\x88", "\xCC\x89", "\xCC\x8C", "\xCD\x80", "\xCD\x81" };
			static const char* downs[] = { "\xCC\x96", "\xCC\x98", "\xCC\x99", "\xCC\x9C", "\xCC\x9D", "\xCC\xA0", "\xCC\xA3", "\xCC\xA5", "\xCC\xA7", "\xCC\xA8" };
			static const char* mids[] = { "\xCC\xB4", "\xCC\xB5", "\xCC\xB6", "\xCC\xB7", "\xCC\xB8" };
			std::string out;
			int up_n = intensity / 3 + 1;
			int down_n = intensity / 4 + 1;
			int mid_n = intensity / 6;
			for (size_t i = 0; i < text.size();)
			{
				size_t sz = Utf8Size((unsigned char)text[i]);
				out += text.substr(i, sz);
				i += sz;
				if (sz == 1 && (text[i - sz] == '\n' || text[i - sz] == ' '))
					continue;
				for (int k = 0; k < up_n; k++)
					out += ups[rand() % (sizeof(ups) / sizeof(ups[0]))];
				for (int k = 0; k < down_n; k++)
					out += downs[rand() % (sizeof(downs) / sizeof(downs[0]))];
				for (int k = 0; k < mid_n; k++)
					out += mids[rand() % (sizeof(mids) / sizeof(mids[0]))];
			}
			return out;
		}

		inline std::string Apply(int fx, const std::string& text, int zalgo_intensity)
		{
			if (text.empty())
				return text;
			switch (fx)
			{
			case FxGhost:
				return Ghost(text);
			case FxBold:
			case FxItalic:
			case FxMono:
			case FxSmallCaps:
			case FxStrike:
			case FxUnderline:
				return Fancy(text, fx);
			case FxZalgo:
				return Zalgo(text, zalgo_intensity < 1 ? 1 : (zalgo_intensity > 10 ? 10 : zalgo_intensity));
			default:
				return text;
			}
		}

		inline const char* Name(int fx)
		{
			const char* names[] = { "Text fx: none", "Text fx: ghost", "Text fx: bold", "Text fx: italic", "Text fx: mono", "Text fx: small caps", "Text fx: strikethrough", "Text fx: underline", "Text fx: zalgo" };
			if (fx < 0 || fx > 8)
				return names[0];
			return names[fx];
		}
	}
}
