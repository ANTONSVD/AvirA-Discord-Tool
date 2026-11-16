#include "Responder.hpp"
#include "TextFx.hpp"
#include "Sapi.hpp"
#include <Windows.h>

namespace AvirA
{
	static const char* kDefaultPersona = "You are a regular Discord user having a normal conversation in a server. Talk casual and human: short sentences, natural slang is fine, dry humor is fine. Never be formal, never write essays.";

	static const char* kAiPersona = "You are a helpful assistant answering inside a Discord chat. Write clear formal plain text: complete sentences, precise and informative, like a standard AI assistant reply. No markdown lists, no headers, no bullet points.";

	static std::string Utf8Lowered(const std::string& text)
	{
		std::string out;
		for (size_t i = 0; i < text.size();)
		{
			unsigned char c = (unsigned char)text[i];
			if (c < 0x80)
			{
				out.push_back((char)tolower(c));
				i++;
			}
			else if (c == 0xD0 && i + 1 < text.size())
			{
				unsigned char d = (unsigned char)text[i + 1];
				if (d >= 0x90 && d <= 0x9F)
				{
					out.push_back((char)0xD0);
					out.push_back((char)(d + 32));
				}
				else if (d >= 0xA0 && d <= 0xAF)
				{
					out.push_back((char)0xD1);
					out.push_back((char)(d - 32));
				}
				else if (d == 0x81)
				{
					out.push_back((char)0xD1);
					out.push_back((char)0x91);
				}
				else
				{
					out.push_back(text[i]);
					out.push_back(text[i + 1]);
				}
				i += 2;
			}
			else if (c == 0xD1 && i + 1 < text.size())
			{
				out.push_back(text[i]);
				out.push_back(text[i + 1]);
				i += 2;
			}
			else if ((c & 0xE0) == 0xC0 && i + 1 < text.size())
			{
				out.push_back(text[i]);
				out.push_back(text[i + 1]);
				i += 2;
			}
			else if ((c & 0xF0) == 0xE0 && i + 2 < text.size())
			{
				out.push_back(text[i]);
				out.push_back(text[i + 1]);
				out.push_back(text[i + 2]);
				i += 3;
			}
			else if ((c & 0xF8) == 0xF0 && i + 3 < text.size())
			{
				out.push_back(text[i]);
				out.push_back(text[i + 1]);
				out.push_back(text[i + 2]);
				out.push_back(text[i + 3]);
				i += 4;
			}
			else
			{
				out.push_back(text[i]);
				i++;
			}
		}
		return out;
	}

	static std::string ShortEmojiMarks(const std::string& text)
	{
		std::string out;
		size_t at = 0;
		while (at < text.size())
		{
			size_t open = text.find('<', at);
			if (open == std::string::npos)
			{
				out += text.substr(at);
				break;
			}
			bool animated = text.compare(open, 3, "<a:") == 0;
			bool plain = text.compare(open, 2, "<:") == 0;
			if (!animated && !plain)
			{
				out += text.substr(at, open - at + 1);
				at = open + 1;
				continue;
			}
			size_t name_at = open + (animated ? 3 : 2);
			size_t colon = text.find(':', name_at);
			size_t close = colon == std::string::npos ? std::string::npos : text.find('>', colon + 1);
			if (colon == std::string::npos || close == std::string::npos || close - colon > 32 || colon - name_at == 0 || colon - name_at > 32)
			{
				out += text.substr(at, open - at + 1);
				at = open + 1;
				continue;
			}
			out += text.substr(at, open - at);
			out += ":" + text.substr(name_at, colon - name_at) + ":";
			at = close + 1;
		}
		return out;
	}

	static std::string ReplaceMentions(const std::string& text, const std::unordered_map<std::string, std::string>& names)
	{
		std::string out;
		size_t at = 0;
		while (at < text.size())
		{
			size_t open = text.find("<@", at);
			if (open == std::string::npos)
			{
				out += text.substr(at);
				break;
			}
			size_t id_at = open + 2;
			if (id_at < text.size() && text[id_at] == '!')
				id_at++;
			size_t close = text.find('>', id_at);
			if (close == std::string::npos)
			{
				out += text.substr(at);
				break;
			}
			std::string id = text.substr(id_at, close - id_at);
			bool digits = !id.empty();
			for (size_t i = 0; i < id.size() && digits; i++)
			{
				if (id[i] < '0' || id[i] > '9')
					digits = false;
			}
			auto found = names.find(id);
			if (!digits || found == names.end())
			{
				out += text.substr(at, close - at + 1);
				at = close + 1;
				continue;
			}
			out += text.substr(at, open - at);
			out += "@" + found->second;
			at = close + 1;
		}
		return out;
	}

	static std::string ShortStamp(u64 seconds)
	{
		std::string full = TimeString(seconds);
		size_t space = full.find(' ');
		if (space == std::string::npos)
			return full;
		std::string time = full.substr(space + 1);
		size_t colon = time.rfind(':');
		if (colon != std::string::npos)
			time = time.substr(0, colon);
		return time;
	}

	static std::string TempWavPath()
	{
		char temp[MAX_PATH] = {};
		GetTempPathA(MAX_PATH, temp);
		return std::string(temp) + "AvirA_tts.wav";
	}

	static std::string CutText(const std::string& text, size_t max)
	{
		if (text.size() <= max)
			return text;
		size_t at = max;
		while (at > 0 && (text[at] & 0xC0) == 0x80)
			at--;
		if (at == 0)
			return text.substr(0, max);
		return text.substr(0, at) + "...";
	}

	static std::string DisplayName(const C_Json* author, const std::string& fallback)
	{
		if (!author)
			return fallback;
		std::string global = author->GetText("global_name");
		if (!global.empty())
			return global;
		std::string user = author->GetText("username");
		if (!user.empty())
			return user;
		return fallback;
	}

	static bool KnownId(const std::vector<S_ResponderAccount>& writers, const std::string& id)
	{
		for (size_t i = 0; i < writers.size(); i++)
		{
			if (writers[i].m_id == id)
				return true;
		}
		return false;
	}

	static std::string ImageAttachment(const C_Json& item)
	{
		const C_Json* atts = item.Find("attachments");
		if (!atts || atts->m_type != E_JsonType::List)
			return "";
		for (size_t i = 0; i < atts->Size(); i++)
		{
			const C_Json& a = atts->At(i);
			std::string ctype = a.GetText("content_type");
			std::string url = a.GetText("url");
			i64 size = a.GetInt("size", 0);
			if (url.empty())
				continue;
			if (ctype.rfind("image/", 0) == 0 && size > 0 && size <= 1500000)
				return url;
		}
		return "";
	}

	static std::string ReplacedAll(std::string text, const std::string& from, const std::string& to)
	{
		if (from.empty())
			return text;
		size_t at = 0;
		while ((at = text.find(from, at)) != std::string::npos)
		{
			text.replace(at, from.size(), to);
			at += to.size();
		}
		return text;
	}

	static size_t Utf8Chars(const std::string& text)
	{
		size_t count = 0;
		for (size_t i = 0; i < text.size(); i++)
		{
			if (((unsigned char)text[i] & 0xC0) != 0x80)
				count++;
		}
		return count;
	}

	static bool JunkWord(const std::string& lowered)
	{
		// laughter: ахахах / хихи / hahaha — word made only of laugh letters, 3+ chars
		if (Utf8Chars(lowered) >= 3)
		{
			std::string stripped = lowered;
			stripped = ReplacedAll(stripped, "\xD1\x85", ""); // х
			stripped = ReplacedAll(stripped, "\xD0\xB0", ""); // а
			stripped = ReplacedAll(stripped, "\xD0\xB8", ""); // и
			stripped = ReplacedAll(stripped, "\xD1\x83", ""); // у
			stripped = ReplacedAll(stripped, "\xD0\xBE", ""); // о
			stripped = ReplacedAll(stripped, "h", "");
			stripped = ReplacedAll(stripped, "a", "");
			stripped = ReplacedAll(stripped, "i", "");
			if (stripped.empty())
				return true;
		}
		static const char* fillers[] = {
			"ок", "окей", "лол", "кек", "лмао", "ржу", "изи", "брух", "ага", "угу", "ну", "да", "нет", "спс", "бб",
			"мдэ", "мда", "крч", "пон", "понял", "понятно", "ясно", "хм", "эм", "ваще", "ф", "ж", "г", "д", "в", "а", "и",
			"го", "ok", "okay", "lol", "kek", "lmao", "xd", "bruh", "yeah", "yep", "yea", "nah", "no", "huh", "wow"
		};
		for (size_t i = 0; i < sizeof(fillers) / sizeof(fillers[0]); i++)
		{
			if (lowered == fillers[i])
				return true;
		}
		return false;
	}

	static bool IsJunk(const std::string& raw)
	{
		std::string clean;
		{
			size_t at = 0;
			while (at < raw.size())
			{
				size_t open = raw.find('<', at);
				if (open == std::string::npos)
				{
					clean += raw.substr(at);
					break;
				}
				size_t close = raw.find('>', open);
				if (close == std::string::npos)
				{
					clean += raw.substr(at);
					break;
				}
				clean += raw.substr(at, open - at);
				at = close + 1;
			}
		}
		std::vector<std::string> tokens;
		{
			std::string cur;
			bool cyr_wait = false;
			for (size_t i = 0; i < clean.size(); i++)
			{
				unsigned char c = (unsigned char)clean[i];
				if (cyr_wait)
				{
					cur.push_back(clean[i]);
					cyr_wait = false;
					continue;
				}
				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
				{
					cur.push_back(clean[i]);
					continue;
				}
				if (c == 0xD0 || c == 0xD1)
				{
					cur.push_back(clean[i]);
					cyr_wait = true;
					continue;
				}
				if (!cur.empty())
				{
					tokens.push_back(cur);
					cur.clear();
				}
			}
			if (!cur.empty())
				tokens.push_back(cur);
		}
		if (tokens.empty())
			return true;
		for (size_t i = 0; i < tokens.size(); i++)
		{
			if (!JunkWord(Utf8Lowered(tokens[i])))
				return false;
		}
		return true;
	}

	C_Responder::C_Responder()
	{
		m_alive = std::make_shared<std::atomic<bool>>(true);
	}

	void C_Responder::Attach(C_DiscordClient* client)
	{
		m_client = client;
	}

	void C_Responder::SetInterval(int seconds)
	{
		if (seconds < 2)
			seconds = 2;
		if (seconds > 300)
			seconds = 300;
		std::lock_guard<std::mutex> guard(m_lock);
		m_interval = seconds;
	}

	int C_Responder::Interval() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_interval;
	}

	void C_Responder::SetContext(int count)
	{
		if (count < 4)
			count = 4;
		if (count > 40)
			count = 40;
		std::lock_guard<std::mutex> guard(m_lock);
		m_context = count;
	}

	int C_Responder::Context() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_context;
	}

	void C_Responder::SetCooldown(int seconds)
	{
		if (seconds < 0)
			seconds = 0;
		if (seconds > 120)
			seconds = 120;
		std::lock_guard<std::mutex> guard(m_lock);
		m_cooldown = seconds;
	}

	int C_Responder::Cooldown() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_cooldown;
	}

	void C_Responder::SetDelay(int seconds)
	{
		if (seconds < 0)
			seconds = 0;
		if (seconds > 15)
			seconds = 15;
		std::lock_guard<std::mutex> guard(m_lock);
		m_delay = seconds;
	}

	int C_Responder::Delay() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_delay;
	}

	void C_Responder::SetReplyMine(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_reply_mine = value;
	}

	bool C_Responder::ReplyMine() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_reply_mine;
	}

	void C_Responder::SetMentionMe(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_mention_me = value;
	}

	bool C_Responder::MentionMe() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_mention_me;
	}

	void C_Responder::SetTypingOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_typing_on = value;
	}

	bool C_Responder::TypingOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_typing_on;
	}

	void C_Responder::SetEnglish(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_english = value;
	}

	bool C_Responder::English() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_english;
	}

	void C_Responder::SetAiText(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_ai_text = value;
	}

	bool C_Responder::AiText() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_ai_text;
	}

	void C_Responder::SetAggressive(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_tone = value ? 1 : 0;
	}

	bool C_Responder::Aggressive() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_tone != 0;
	}

	void C_Responder::SetTone(int tone)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_tone = tone < 0 ? 0 : (tone > 2 ? 2 : tone);
	}

	int C_Responder::Tone() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_tone;
	}

	void C_Responder::SetMemOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_mem_on = value;
	}

	bool C_Responder::MemOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_mem_on;
	}

	void C_Responder::SetReadDelay(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_read_delay = value;
	}

	bool C_Responder::ReadDelay() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_read_delay;
	}

	void C_Responder::SetSummaryOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_summ = value;
	}

	bool C_Responder::SummaryOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_summ;
	}

	std::vector<std::pair<std::string, std::string>> C_Responder::MemoryDump() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		std::vector<std::pair<std::string, std::string>> out;
		for (auto& pair : m_memory)
			out.push_back(pair);
		return out;
	}

	std::vector<std::pair<std::string, std::string>> C_Responder::SummaryDump() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		std::vector<std::pair<std::string, std::string>> out;
		for (auto& pair : m_summaries)
			out.push_back(pair);
		return out;
	}

	void C_Responder::RestoreMemory(const std::string& id, const std::string& text)
	{
		if (id.empty() || Trimmed(text).empty())
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		m_memory[id] = Trimmed(text);
		if (m_memory.size() > 20)
			m_memory.erase(m_memory.begin());
	}

	void C_Responder::RestoreSummary(const std::string& id, const std::string& text)
	{
		if (id.empty() || Trimmed(text).empty())
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		m_summaries[id] = Trimmed(text);
		if (m_summaries.size() > 10)
			m_summaries.erase(m_summaries.begin());
	}

	void C_Responder::SaveMemory(const std::string& id, const std::string& text)
	{
		if (id.empty() || Trimmed(text).empty())
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		m_memory[id] = Trimmed(text);
		if (m_memory.size() > 20)
			m_memory.erase(m_memory.begin());
	}

	void C_Responder::SaveSummary(const std::string& id, const std::string& text)
	{
		if (id.empty() || Trimmed(text).empty())
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		m_summaries[id] = Trimmed(text);
		if (m_summaries.size() > 10)
			m_summaries.erase(m_summaries.begin());
	}

	void C_Responder::SetEmojis(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_emojis = value;
	}

	bool C_Responder::Emojis() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_emojis;
	}

	void C_Responder::SetLowercase(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_lowercase = value;
	}

	bool C_Responder::Lowercase() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_lowercase;
	}

	void C_Responder::SetLoose(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_loose = value;
	}

	bool C_Responder::Loose() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_loose;
	}

	void C_Responder::SetVaried(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_varied = value;
	}

	bool C_Responder::Varied() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_varied;
	}

	void C_Responder::SetMirror(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_mirror = value;
	}

	bool C_Responder::Mirror() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_mirror;
	}

	void C_Responder::SetMinLen(int count)
	{
		if (count < 0)
			count = 0;
		if (count > 50)
			count = 50;
		std::lock_guard<std::mutex> guard(m_lock);
		m_min_len = count;
	}

	int C_Responder::MinLen() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_min_len;
	}

	void C_Responder::SetFillSkip(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_fill_skip = value;
	}

	bool C_Responder::FillSkip() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_fill_skip;
	}

	void C_Responder::SetFilterMode(int mode)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_filter_mode = mode < 0 ? 0 : (mode > 2 ? 2 : mode);
	}

	int C_Responder::FilterMode() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_filter_mode;
	}

	void C_Responder::SetFilterIds(const std::vector<std::string>& ids)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_filter_ids.clear();
		for (size_t i = 0; i < ids.size() && i < 60; i++)
		{
			if (!Trimmed(ids[i]).empty())
				m_filter_ids.push_back(Trimmed(ids[i]));
		}
	}

	std::vector<std::string> C_Responder::FilterIds() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_filter_ids;
	}

	void C_Responder::SetDmOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_dm_on = value;
	}

	bool C_Responder::DmOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_dm_on;
	}

	void C_Responder::SetJudgeOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_judge_on = value;
	}

	bool C_Responder::JudgeOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_judge_on;
	}

	void C_Responder::SetJudgeModel(const std::string& model)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_judge_model = Trimmed(model);
	}

	std::string C_Responder::JudgeModel() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_judge_model;
	}

	void C_Responder::SetVisionOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_vision_on = value;
	}

	bool C_Responder::VisionOn() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_vision_on;
	}

	void C_Responder::SetFx(int fx)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_fx = fx < 0 ? 0 : (fx > 8 ? 8 : fx);
	}

	int C_Responder::Fx() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_fx;
	}

	void C_Responder::SetVoiceReply(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_voice_reply = value;
	}

	bool C_Responder::VoiceReply() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_voice_reply;
	}

	void C_Responder::SetPrompt(const std::string& prompt)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_prompt = Trimmed(prompt);
	}

	std::string C_Responder::Prompt() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_prompt;
	}

	void C_Responder::SetKeywords(const std::vector<std::string>& keywords)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_keywords.clear();
		for (size_t i = 0; i < keywords.size() && i < 30; i++)
		{
			std::string clean = Trimmed(keywords[i]);
			if (!clean.empty() && clean.size() <= 120)
				m_keywords.push_back(clean);
		}
	}

	std::vector<std::string> C_Responder::Keywords() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_keywords;
	}

	void C_Responder::SetIdentity(const std::string& name)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_my_name = name;
	}

	void C_Responder::SetMyId(const std::string& id)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_my_id = id;
	}

	void C_Responder::SetAccounts(const std::vector<S_ResponderAccount>& accounts)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_accts.clear();
		for (size_t i = 0; i < accounts.size() && i < 10; i++)
		{
			if (accounts[i].m_id.empty() || accounts[i].m_id == m_my_id)
				continue;
			if (accounts[i].m_client.Token().empty())
				continue;
			m_accts.push_back(accounts[i]);
		}
	}

	C_Llm& C_Responder::Llm()
	{
		return m_llm;
	}

	void C_Responder::SetSnapshot(const std::vector<S_Channel>& channels)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_snapshot = channels;
	}

	void C_Responder::SetWatch(const std::string& id, bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		for (size_t i = 0; i < m_watch.size(); i++)
		{
			if (m_watch[i] == id)
			{
				if (!value)
					m_watch.erase(m_watch.begin() + i);
				return;
			}
		}
		if (value)
			m_watch.push_back(id);
	}

	bool C_Responder::IsWatched(const std::string& id) const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		for (size_t i = 0; i < m_watch.size(); i++)
		{
			if (m_watch[i] == id)
				return true;
		}
		return false;
	}

	size_t C_Responder::WatchCount() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_watch.size();
	}

	std::vector<S_Channel> C_Responder::WatchedChannels() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		std::vector<S_Channel> out;
		for (size_t i = 0; i < m_snapshot.size(); i++)
		{
			for (size_t k = 0; k < m_watch.size(); k++)
			{
				if (m_snapshot[i].m_id == m_watch[k])
				{
					out.push_back(m_snapshot[i]);
					break;
				}
			}
		}
		return out;
	}

	void C_Responder::Start()
	{
		bool expected = false;
		if (!m_running.compare_exchange_strong(expected, true))
			return;
		m_started_at = NowSeconds();
		srand((unsigned)(NowMillis() & 0xFFFFFFFFu));
		m_alive = std::make_shared<std::atomic<bool>>(true);
		m_thread = std::thread(&C_Responder::Worker, this);
	}

	void C_Responder::Stop()
	{
		m_running = false;
		if (m_alive)
			*m_alive = false;
		if (m_thread.joinable())
			m_thread.join();
	}

	bool C_Responder::Running() const
	{
		return m_running;
	}

	void C_Responder::PollOnce()
	{
		if (!m_client || !m_client->HasToken())
			return;
		bool expected = false;
		if (!m_polling.compare_exchange_strong(expected, true))
			return;
		std::vector<S_Channel> channels = WatchedChannels();
		if (channels.empty())
		{
			std::lock_guard<std::mutex> guard(m_lock);
			channels.clear();
			for (size_t i = 0; i < m_snapshot.size() && channels.size() < 30; i++)
				channels.push_back(m_snapshot[i]);
		}
		{
			bool dm = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				dm = m_dm_on;
			}
			if (dm && m_client->HasToken())
			{
				std::vector<S_Channel> dms;
				if (m_client->FetchDMs(dms))
				{
					for (size_t i = 0; i < dms.size(); i++)
					{
						bool dup = false;
						for (size_t k = 0; k < channels.size(); k++)
						{
							if (channels[k].m_id == dms[i].m_id)
							{
								dup = true;
								break;
							}
						}
						if (!dup && dms[i].m_kind == 1)
							channels.push_back(dms[i]);
					}
				}
			}
		}
		for (size_t i = 0; i < channels.size(); i++)
		{
			ScanChannel(channels[i]);
			std::this_thread::sleep_for(std::chrono::milliseconds(120));
		}
		m_polling = false;
	}

	void C_Responder::Worker()
	{
		while (m_running)
		{
			PollOnce();
			for (int i = 0; i < m_interval * 2 && m_running; i++)
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
		}
	}

	void C_Responder::ScanChannel(const S_Channel& channel)
	{
		std::string after;
		bool first = false;
		u64 started = 0;
		S_Settings snap;
		std::vector<S_ResponderAccount> writers;
		std::string my_id;
		std::vector<std::string> mine;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			auto found = m_seen.find(channel.m_id);
			if (found != m_seen.end())
				after = found->second;
			else
				first = true;
			started = m_started_at;
			snap.m_reply_mine = m_reply_mine;
			snap.m_mention_me = m_mention_me;
			snap.m_typing = m_typing_on;
			snap.m_english = m_english;
			snap.m_ai_text = m_ai_text;
			snap.m_aggressive = m_aggressive;
			snap.m_emojis = m_emojis;
			snap.m_lowercase = m_lowercase;
			snap.m_loose = m_loose;
			snap.m_varied = m_varied;
			snap.m_mirror = m_mirror;
			snap.m_fill_skip = m_fill_skip;
			snap.m_min_len = m_min_len;
			snap.m_tone = m_tone;
			snap.m_mem_on = m_mem_on;
			snap.m_read_delay = m_read_delay;
			snap.m_summ = m_summ;
			snap.m_dm_on = m_dm_on;
			snap.m_filter_mode = m_filter_mode;
			snap.m_filter_ids = m_filter_ids;
			snap.m_judge_on = m_judge_on;
			snap.m_judge_model = m_judge_model;
			snap.m_vision_on = m_vision_on;
			snap.m_fx = m_fx;
			snap.m_voice_reply = m_voice_reply;
			snap.m_context = m_context;
			if (!m_my_name.empty())
				snap.m_our_names.push_back(Utf8Lowered(m_my_name));
			for (size_t w = 0; w < m_accts.size(); w++)
			{
				std::string lowered = Utf8Lowered(m_accts[w].m_name);
				if (!lowered.empty())
					snap.m_our_names.push_back(lowered);
			}
			snap.m_cooldown = m_cooldown;
			snap.m_delay = m_delay;
			snap.m_prompt = m_prompt;
			snap.m_keywords = m_keywords;
			writers = m_accts;
			my_id = m_my_id;
			auto got = m_mine.find(channel.m_id);
			if (got != m_mine.end())
				mine = got->second;
		}
		std::vector<C_Json> recent;
		if (!m_client->FetchRecent(channel.m_id, first ? 12 : 25, after, recent))
			return;
		if (recent.empty())
			return;
		struct S_Candidate
		{
			C_Json m_item;
			std::string m_id;
			std::string m_author_id;
			std::string m_reason;
			bool m_loose = false;
		};
		std::vector<S_Candidate> pending;
		for (int i = (int)recent.size() - 1; i >= 0 && m_polling; i--)
		{
			const C_Json& item = recent[i];
			std::string message_id = item.GetText("id");
			const C_Json* author = item.Find("author");
			std::string author_id = author ? author->GetText("id") : "";
			bool bot = author ? author->GetBool("bot", false) : false;
			bool mine_msg = !author_id.empty() && (author_id == my_id || KnownId(writers, author_id));
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_seen[channel.m_id] = message_id;
				if (mine_msg)
				{
					std::vector<std::string>& list = m_mine[channel.m_id];
					list.push_back(message_id);
					if (list.size() > 80)
						list.erase(list.begin());
				}
			}
			if (mine_msg)
			{
				mine.push_back(message_id);
				continue;
			}
			if (author_id.empty() || bot)
				continue;
			if (first && started > 0 && C_DiscordClient::SnowflakeTime(message_id) < started)
				continue;
			bool triggered = false;
			std::string reason;
			if (channel.m_kind == 1)
			{
				triggered = true;
				reason = "direct message";
			}
			if (snap.m_reply_mine)
			{
				std::string ref_id;
				const C_Json* referenced = item.Find("referenced_message");
				if (referenced)
					ref_id = referenced->GetText("id");
				if (ref_id.empty())
				{
					const C_Json* reference = item.Find("message_reference");
					if (reference)
						ref_id = reference->GetText("message_id");
				}
				if (!ref_id.empty() && std::find(mine.begin(), mine.end(), ref_id) != mine.end())
				{
					triggered = true;
					reason = "replied to our message";
				}
			}
			if (!triggered && snap.m_mention_me)
			{
				const C_Json* mentions = item.Find("mentions");
				if (mentions && mentions->m_type == E_JsonType::List)
				{
					for (size_t k = 0; k < mentions->Size() && !triggered; k++)
					{
						std::string id = mentions->At(k).GetText("id");
						if (id == my_id || KnownId(writers, id))
						{
							triggered = true;
							reason = "mentioned us";
						}
					}
				}
				if (!triggered)
				{
					std::string content = item.GetText("content");
					if (!my_id.empty() && (content.find("<@" + my_id + ">") != std::string::npos || content.find("<@!" + my_id + ">") != std::string::npos))
					{
						triggered = true;
						reason = "mentioned us";
					}
					for (size_t k = 0; k < writers.size() && !triggered; k++)
					{
						if (content.find("<@" + writers[k].m_id + ">") != std::string::npos || content.find("<@!" + writers[k].m_id + ">") != std::string::npos)
						{
							triggered = true;
							reason = "mentioned us";
						}
					}
					if (!triggered)
					{
						std::string low = Utf8Lowered(content);
						for (size_t k = 0; k < snap.m_our_names.size() && !triggered; k++)
						{
							if (Utf8Chars(snap.m_our_names[k]) >= 3 && low.find(snap.m_our_names[k]) != std::string::npos)
							{
								triggered = true;
								reason = "name reference";
							}
						}
					}
				}
			}
			bool loose = false;
			if (!triggered && snap.m_loose && !mine.empty())
			{
				std::string content = Trimmed(item.GetText("content"));
				if (!content.empty())
				{
					triggered = true;
					loose = true;
					reason = "context scan";
					bool partner = false;
					u64 pnow = NowSeconds();
					{
						std::lock_guard<std::mutex> guard(m_lock);
						auto found = m_partners.find(channel.m_id + "|" + author_id);
						partner = found != m_partners.end() && pnow < found->second + 600;
					}
					if (partner)
					{
						loose = false;
						reason = "ongoing dialogue with us";
					}
				}
			}
			if (!triggered)
				continue;
			if (!snap.m_filter_ids.empty())
			{
				bool hit = false;
				for (size_t k = 0; k < snap.m_filter_ids.size(); k++)
				{
					if (snap.m_filter_ids[k] == author_id)
					{
						hit = true;
						break;
					}
				}
				if (snap.m_filter_mode == 1 && hit)
					continue;
				if (snap.m_filter_mode == 2 && !hit)
					continue;
			}
			{
				std::string content = item.GetText("content");
				bool has_image = snap.m_vision_on && !ImageAttachment(item).empty();
				bool question = content.find('?') != std::string::npos;
				if (snap.m_min_len > 0 && !question && !has_image && (int)Trimmed(content).size() < snap.m_min_len)
				{
					Emit("skip", "Skipped in #" + channel.m_name + " (" + DisplayName(author, "user") + "): too short, nothing to answer");
					continue;
				}
				if (snap.m_fill_skip && !question && !has_image && IsJunk(content))
				{
					Emit("skip", "Skipped in #" + channel.m_name + " (" + DisplayName(author, "user") + "): filler, nothing to answer");
					continue;
				}
			}
			if (!snap.m_keywords.empty())
			{
				std::string low = Utf8Lowered(item.GetText("content"));
				bool hit = false;
				for (size_t k = 0; k < snap.m_keywords.size(); k++)
				{
					if (!snap.m_keywords[k].empty() && low.find(Utf8Lowered(snap.m_keywords[k])) != std::string::npos)
					{
						hit = true;
						break;
					}
				}
				if (!hit)
					continue;
			}
			S_Candidate cand;
			cand.m_item = item;
			cand.m_id = message_id;
			cand.m_author_id = author_id;
			cand.m_reason = reason;
			cand.m_loose = loose;
			pending.push_back(cand);
		}
		std::unordered_map<std::string, size_t> last_per_author;
		for (size_t i = 0; i < pending.size(); i++)
			last_per_author[pending[i].m_author_id] = i;
		int dispatched = 0;
		bool cap_logged = false;
		for (size_t i = 0; i < pending.size() && dispatched < 3; i++)
		{
			if (last_per_author[pending[i].m_author_id] != i)
				continue;
			u64 now = NowSeconds();
			{
				std::lock_guard<std::mutex> guard(m_lock);
				std::string cd_key = channel.m_id + "|" + pending[i].m_author_id;
				auto last = m_last_reply.find(cd_key);
				if (last != m_last_reply.end() && now < last->second + (u64)snap.m_cooldown)
					continue;
				if (m_active.load() >= 4)
				{
					if (!cap_logged)
					{
						Emit("skip", "Skipped replies in #" + channel.m_name + ": too many parallel LLM jobs");
						cap_logged = true;
					}
					break;
				}
				m_last_reply[cd_key] = now;
				m_partners[cd_key] = now;
				if (m_partners.size() > 100)
					m_partners.erase(m_partners.begin());
			}
			dispatched++;
			m_active++;
			S_Channel channel_copy = channel;
			C_Json item_copy = pending[i].m_item;
			const C_Json* author_copy = item_copy.Find("author");
			std::string message_copy = pending[i].m_id;
			std::string author_id_copy = pending[i].m_author_id;
			std::string reason_copy = pending[i].m_reason;
			bool loose_copy = pending[i].m_loose;
			S_Settings snap_copy = snap;
			std::vector<S_ResponderAccount> writers_copy = writers;
			std::string my_copy = my_id;
			std::vector<std::string> mine_copy = mine;
			std::shared_ptr<std::atomic<bool>> alive = m_alive;
			std::thread([this, alive, channel_copy, item_copy, author_copy, message_copy, author_id_copy, reason_copy, snap_copy, writers_copy, my_copy, mine_copy, loose_copy]() mutable {
				HandleTrigger(channel_copy, item_copy, message_copy, author_copy, author_id_copy, reason_copy, snap_copy, writers_copy, my_copy, mine_copy, loose_copy);
				m_active--;
			}).detach();
		}
	}

	static std::string JsonSlice(const std::string& text)
	{
		size_t open = text.find('{');
		size_t close = text.rfind('}');
		if (open == std::string::npos || close == std::string::npos || close <= open)
			return "";
		return text.substr(open, close - open + 1);
	}

	void C_Responder::HandleTrigger(const S_Channel& channel, const C_Json& item, const std::string& message_id, const C_Json* author, const std::string& author_id, const std::string& reason, const S_Settings& snap, const std::vector<S_ResponderAccount>& writers, const std::string& my_id, std::vector<std::string>& mine, bool loose)
	{
		(void)my_id;
		(void)author_id;
		std::vector<C_Json> history;
		if (m_client->FetchMessages(channel.m_id, snap.m_context, message_id, history))
			std::reverse(history.begin(), history.end());
		struct S_Person
		{
			std::string m_id;
			std::string m_name;
			std::string m_handle;
			bool m_bot = false;
		};
		std::vector<S_Person> people;
		auto collect_people = [&people](const C_Json& msg) {
			const C_Json* a = msg.Find("author");
			if (a)
			{
				S_Person p;
				p.m_id = a->GetText("id");
				p.m_name = DisplayName(a, p.m_id);
				p.m_handle = a->GetText("username");
				p.m_bot = a->GetBool("bot", false);
				if (!p.m_id.empty())
					people.push_back(p);
			}
			const C_Json* mentions = msg.Find("mentions");
			if (mentions && mentions->m_type == E_JsonType::List)
			{
				for (size_t k = 0; k < mentions->Size(); k++)
				{
					const C_Json& who = mentions->At(k);
					S_Person p;
					p.m_id = who.GetText("id");
					p.m_name = DisplayName(&who, p.m_id);
					p.m_handle = who.GetText("username");
					p.m_bot = who.GetBool("bot", false);
					if (!p.m_id.empty())
						people.push_back(p);
				}
			}
		};
		for (size_t i = 0; i < history.size(); i++)
			collect_people(history[i]);
		collect_people(item);
		std::unordered_map<std::string, std::string> alias;
		std::unordered_map<std::string, std::string> author_line;
		{
			std::unordered_set<std::string> seen;
			int counter = 1;
			auto ours = [&writers, &my_id](const std::string& id) {
				if (!my_id.empty() && id == my_id)
					return true;
				for (size_t i = 0; i < writers.size(); i++)
				{
					if (writers[i].m_id == id)
						return true;
				}
				return false;
			};
			for (size_t i = 0; i < people.size(); i++)
			{
				const S_Person& p = people[i];
				if (seen.count(p.m_id))
					continue;
				seen.insert(p.m_id);
				std::string tag;
				if (ours(p.m_id))
					tag = "[us]";
				else if (p.m_bot)
					tag = "[bot]";
				else
					tag = "[u" + FormatI32(counter++) + "]";
				std::string name = p.m_name.empty() ? "user" : p.m_name;
				alias[p.m_id] = name + " " + tag;
				std::string line = tag + " " + name;
				std::string handle = Trimmed(p.m_handle);
				if (!handle.empty())
				{
					std::string handle_low = handle;
					std::string name_low = name;
					for (char& c : handle_low)
						c = (char)tolower(c);
					for (char& c : name_low)
						c = (char)tolower(c);
					if (handle_low != name_low)
						line += " (@" + handle + ")";
				}
				author_line[p.m_id] = line;
			}
		}
		std::string transcript;
		for (size_t i = 0; i < history.size(); i++)
		{
			const C_Json& msg = history[i];
			const C_Json* msg_author = msg.Find("author");
			std::string who = "user";
			if (msg_author)
			{
				auto found = author_line.find(msg_author->GetText("id"));
				who = found != author_line.end() ? found->second : DisplayName(msg_author, "user");
			}
			std::string text = ReplaceMentions(ShortEmojiMarks(msg.GetText("content")), alias);
			if (Trimmed(text).empty())
				text = "[no text]";
			transcript += "[" + ShortStamp(C_DiscordClient::SnowflakeTime(msg.GetText("id"))) + "] " + who + ": " + CutText(text, 400) + "\n";
		}
		std::string trigger_name = DisplayName(author, "user");
		std::string trigger_who = trigger_name;
		if (author)
		{
			auto found = author_line.find(author->GetText("id"));
			if (found != author_line.end())
				trigger_who = found->second;
		}
		std::string trigger_text = ReplaceMentions(ShortEmojiMarks(item.GetText("content")), alias);
		if (Trimmed(trigger_text).empty())
			trigger_text = "[no text]";
		transcript += "[" + ShortStamp(C_DiscordClient::SnowflakeTime(message_id)) + "] " + trigger_who + ": " + CutText(trigger_text, 400);

		bool saturated = snap.m_summ && (int)history.size() >= snap.m_context;
		std::string summary_head;
		if (saturated)
		{
			size_t split = history.size() / 2;
			std::string prev_summary;
			std::string old_block;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto found = m_summaries.find(channel.m_id);
				if (found != m_summaries.end())
					prev_summary = found->second;
			}
			for (size_t i = 0; i < split; i++)
			{
				const C_Json& msg = history[i];
				const C_Json* msg_author = msg.Find("author");
				std::string who = "user";
				if (msg_author)
				{
					auto found = author_line.find(msg_author->GetText("id"));
					who = found != author_line.end() ? found->second : DisplayName(msg_author, "user");
				}
				std::string text = ReplaceMentions(ShortEmojiMarks(msg.GetText("content")), alias);
				if (Trimmed(text).empty())
					text = "[no text]";
				old_block += who + ": " + CutText(text, 200) + "\n";
			}
			if (!prev_summary.empty())
			{
				summary_head = "What happened earlier in this channel (summary):\n" + prev_summary + "\n\nRecent messages:\n";
				std::string recent_only;
				for (size_t i = split; i < history.size(); i++)
				{
					const C_Json& msg = history[i];
					const C_Json* msg_author = msg.Find("author");
					std::string who = "user";
					if (msg_author)
					{
						auto found = author_line.find(msg_author->GetText("id"));
						who = found != author_line.end() ? found->second : DisplayName(msg_author, "user");
					}
					std::string text = ReplaceMentions(ShortEmojiMarks(msg.GetText("content")), alias);
					if (Trimmed(text).empty())
						text = "[no text]";
					recent_only += "[" + ShortStamp(C_DiscordClient::SnowflakeTime(msg.GetText("id"))) + "] " + who + ": " + CutText(text, 400) + "\n";
				}
				size_t trigger_at = transcript.rfind("\n[" + ShortStamp(C_DiscordClient::SnowflakeTime(message_id)) + "] " + trigger_who + ":");
				if (trigger_at != std::string::npos)
					transcript = summary_head + recent_only + transcript.substr(trigger_at + 1);
				else
					transcript = summary_head + recent_only;
			}
			bool can_spawn = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				can_spawn = m_summ_busy.insert(channel.m_id).second;
			}
			if (can_spawn)
			{
				std::string channel_id_copy = channel.m_id;
				std::string prev_copy = prev_summary;
				std::string block_copy = old_block;
				std::thread([this, channel_id_copy, prev_copy, block_copy]() {
					std::string sys = "You compress Discord chat logs into tiny summaries. Output at most 3 short lines: who discussed what, keep the author tags like [u1], keep unresolved conflicts and running topics. Plain text only, no markdown, no quotes.";
					std::string usr = "Previous summary:\n" + (prev_copy.empty() ? "(none)" : prev_copy) + "\n\nAdditional earlier messages:\n" + block_copy + "\n\nOutput the merged summary, at most 3 lines.";
					std::string out, err;
					if (m_llm.Chat(sys, usr, out, err) && !Trimmed(out).empty())
						SaveSummary(channel_id_copy, CutText(Trimmed(out), 600));
					{
						std::lock_guard<std::mutex> guard(m_lock);
						m_summ_busy.erase(channel_id_copy);
					}
				}).detach();
			}
		}

		S_ResponderAccount writer;
		bool use_writer = false;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			if (!m_accts.empty())
			{
				writer = m_accts[m_writer_rr % m_accts.size()];
				m_writer_rr++;
				use_writer = true;
			}
		}
		C_DiscordClient& sender = use_writer ? writer.m_client : *m_client;
		std::string identity = use_writer ? (writer.m_name.empty() ? m_my_name : writer.m_name) : m_my_name;
		if (identity.empty())
			identity = "user";

		if (snap.m_typing)
		{
			std::string terr;
			m_client->SendTyping(channel.m_id, terr);
		}
		if (snap.m_read_delay)
		{
			int chars = (int)Utf8Chars(Trimmed(item.GetText("content")));
			int cap_ms = snap.m_delay > 0 ? snap.m_delay * 1000 : 3000;
			int ms = 800 + chars * 30;
			if (ms > cap_ms)
				ms = cap_ms;
			int ticks = ms / 100;
			if (ticks < 5)
				ticks = 5;
			for (int left = ticks; left > 0 && *m_alive && m_running; left--)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				if (snap.m_typing && left % 50 == 0)
				{
					std::string terr;
					m_client->SendTyping(channel.m_id, terr);
				}
			}
		}

		std::string persona = snap.m_prompt.empty() ? (snap.m_ai_text ? kAiPersona : kDefaultPersona) : snap.m_prompt;
		std::string system_prompt = persona + "\n\nHard rules: you are a Discord user called " + identity + ", never say you are an AI, a bot or a language model, never break character.";
		system_prompt += " In the chat log every line starts with the author's tag in brackets, like [u1], [u2], followed by their display name and @username: the same tag and the same @username is always the exact same person, different tags are different people, never merge them, never attribute one person's words to another.";
		system_prompt += " Lines tagged [us] are YOUR OWN messages that you already sent earlier. They are not other people and not their words: never quote them, never reuse expressions, jokes or phrases from [us] lines, and never answer your own messages. You only ever reply to the last line as instructed.";
		system_prompt += " Messages tagged [bot] are bots: do not treat them as humans and do not copy their style.";
		if (snap.m_english)
			system_prompt += " Always write in English no matter what language the chat uses.";
		if (snap.m_mirror)
			system_prompt += " Mirror the tone of the person who wrote the last line (their tag is in the last line): judge their mood and style from their own lines in the log. If they are rude, hostile or insult you, reply equally rude and hostile with the same intensity, swearing is allowed and welcome. If they are polite and friendly, reply polite and friendly. Match their slang, energy and formality level. Never stay calm and neutral when the other side is aggressive, never be rude when they are polite.";
		else if (snap.m_tone == 1)
			system_prompt += " Tone: aggressive, rude and hostile, swearing is allowed, no politeness.";
		else if (snap.m_tone == 2)
			system_prompt += " Tone: Xivivide troll server style, the legendary absurd troll slang. Greet with 'че папе', 'чо маме', 'чо бабке гренни', 'че деду', 'как тя факали', 'чем тя ебали', 'в зеркало че', 'на пенис че'. Counter EVERY provocation, insult or question with the sacred deflection: everything is 'все ты' — 'рассуждение в хуй', 'описание себя в хуй все ты', 'фантазируй на член', 'твои речи тебе на плечи', 'оправдание в хуй', 'сказку в хуй все ты', 'отрицай в хуяку все ты', 'с какой такой провокацией тебя ебали в рот и в жопу'. Decorate phrases with 'в хуй', 'в дик', 'на пенисе', 'в зеркальный хуй', 'под сменой', 'в астрале', 'все слова были сказаны в зеркальный хуй'. Use the mirror-world lore: claim you were in a 'зеркальный облик', throw their words back at them ('все ты', 'мое не считается', 'вообрази ниже'), deny everything, claim their messages are fairy tales. If the other person also speaks this xivivide style, out-troll them: return their own patterns back with 'все ты' added. Short bursts, maximum absurd vulgarity, never explain yourself seriously, never answer questions directly, never admit anything.";
		if (snap.m_emojis)
			system_prompt += " You may use at most one emoji per reply.";
		else
			system_prompt += " Never use emojis.";
		if (snap.m_lowercase)
			system_prompt += " Type in all lowercase, no capital letters.";
		if (snap.m_ai_text)
			system_prompt += " Write like a standard AI assistant: formal, neutral, complete structured plain-text paragraphs, as long as the answer needs.";
		else
			system_prompt += " Keep the reply short, 1-2 sentences max. Plain text only: no markdown lists, no hashtags, no signatures.";
		if (loose)
			system_prompt += " When the task asks for JSON, output only that JSON object with no extra text, no markdown fences.";
		else
			system_prompt += " Output ONLY the reply text itself.";

		std::string memory_block;
		if (snap.m_mem_on && !author_id.empty())
		{
			std::string card;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto found = m_memory.find(author_id);
				if (found != m_memory.end())
					card = found->second;
			}
			if (!card.empty())
				memory_block = "\n\nWhat you remember about " + trigger_who + " from your past conversations:\n" + card + "\nUse this memory naturally, do not quote it directly.\n";
		}
		std::string varied_block;
		if (snap.m_varied)
		{
			std::vector<std::string> recent;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto found = m_recent.find(channel.m_id);
				if (found != m_recent.end())
					recent = found->second;
			}
			if (!recent.empty())
			{
				varied_block = "\n\nBelow are your previous replies in this channel. Hard rules about them:\n";
				varied_block += "- a reply that merely rearranges the word order, swaps one or two words or slightly rephrases any listed reply still counts as repetition and is FORBIDDEN;\n";
				varied_block += "- your new reply must be structurally different: a different opening word than any listed reply's first word, a different sentence structure, ideally a different angle or joke on the same topic;\n";
				varied_block += "- do not reuse the key expressions, adjectives or punchlines from the listed replies.\nList:\n";
				for (size_t i = 0; i < recent.size(); i++)
					varied_block += "- " + recent[i] + "\n";
			}
		}
		std::string reply_text;
		std::string error;
		std::string model;
		std::string user_prompt;
		std::string image_uri;
		if (snap.m_vision_on)
		{
			std::string url = ImageAttachment(item);
			if (!url.empty())
			{
				std::string bytes, mime;
				if (m_client->Http()->GetFull(url, bytes, mime) && !bytes.empty() && bytes.size() <= 1500000)
					image_uri = "data:" + (mime.empty() ? "image/png" : mime) + ";base64," + Base64Encode(bytes);
			}
		}
		if (loose)
		{
			std::string names_line;
			for (size_t i = 0; i < snap.m_our_names.size(); i++)
				names_line += (i ? ", " : "") + snap.m_our_names[i];
			user_prompt = "Chat log of Discord channel #" + channel.m_name + ", oldest first. The last line is a brand new message, written by " + trigger_who + ".\n\n" + transcript + memory_block + varied_block + "\n\nStep 1: decide if the last message is addressed to us. We post through these names: " + (names_line.empty() ? "unknown" : names_line) + ". It IS for us if: it asks us something directly; it continues a conversation we were part of (our older messages, our replies, a topic we were discussing); it mentions or mocks us, our name, our nickname, our model name or our behavior, even without a tag or explicit reply; it jokes about us or about what we said. It is NOT for us only when the message is clearly a conversation between other people about something unrelated to us. A person who has been exchanging messages with us in this log counts as talking to us. When in doubt, count it as for us.\nStep 2: if it is for us, write one reply to it as " + identity + " (your own messages are tagged [us]).\nOutput ONLY one JSON object: {\"for_us\": true, \"reply\": \"the reply text\"} or {\"for_us\": false, \"reply\": \"\"}. No markdown, no explanations.";
			if (!m_llm.Chat(system_prompt, user_prompt, reply_text, error, &model, image_uri))
			{
				Emit("error", "LLM #" + channel.m_name + ": " + error);
				return;
			}
			std::string clean = Trimmed(reply_text);
			if (clean.rfind("```", 0) == 0)
			{
				size_t nl = clean.find('\n');
				size_t tail = clean.rfind("```");
				if (nl != std::string::npos && tail != std::string::npos && tail > nl)
					clean = Trimmed(clean.substr(nl + 1, tail - nl - 1));
			}
			C_Json verdict = C_Json::Parse(JsonSlice(clean));
			bool for_us = verdict.GetBool("for_us", false);
			std::string answer = Trimmed(verdict.GetText("reply"));
			if (!for_us || answer.empty())
			{
				Emit("skip", "Skipped in #" + channel.m_name + " (" + trigger_name + "): not addressed to us");
				return;
			}
			reply_text = answer;
		}
		else
		{
			user_prompt = "Chat log of Discord channel #" + channel.m_name + ", oldest first. The last line is the message you must answer, it was written by " + trigger_who + " (we were " + reason + "):\n\n" + transcript + memory_block + varied_block + "\n\nWrite one reply to that last message as " + identity + " (your own messages are tagged [us]). Only the reply text.";
			if (!m_llm.Chat(system_prompt, user_prompt, reply_text, error, &model, image_uri))
			{
				Emit("error", "LLM #" + channel.m_name + ": " + error);
				return;
			}
		}
		reply_text = Trimmed(reply_text);
		if (reply_text.size() >= 2 && ((reply_text.front() == '"' && reply_text.back() == '"') || (reply_text.front() == '`' && reply_text.back() == '`')))
			reply_text = reply_text.substr(1, reply_text.size() - 2);
		reply_text = Trimmed(reply_text);
		if (reply_text.empty())
		{
			Emit("error", "LLM #" + channel.m_name + ": empty reply");
			return;
		}
		if (reply_text.size() > 1900)
			reply_text = CutText(reply_text, 1900);
		if (snap.m_judge_on)
		{
			std::vector<std::string> recent;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto found = m_recent.find(channel.m_id);
				if (found != m_recent.end())
					recent = found->second;
			}
			std::string prev_list;
			for (size_t i = 0; i < recent.size(); i++)
				prev_list += "- " + recent[i] + "\n";
			std::string jsys = "You are a strict reviewer. Given the chat context, previous replies and a candidate reply, output exactly BAD if the candidate sounds like an AI assistant, reveals being a bot, breaks the persona, or is a near-duplicate of any previous reply (only minor word changes count as duplicate). Otherwise output exactly OK. Output one word only.";
			std::string jusr = "Chat context:\n" + CutText(transcript, 800) + (prev_list.empty() ? "" : "\n\nPrevious replies:\n" + prev_list) + "\n\nCandidate reply:\n" + CutText(reply_text, 400) + "\n\nOutput exactly BAD or OK.";
			std::string verdict, jerr;
			if (snap.m_judge_model.empty())
				m_llm.Chat(jsys, jusr, verdict, jerr);
			else
				m_llm.ChatSingle(snap.m_judge_model, jsys, jusr, verdict, jerr);
			if (Utf8Lowered(verdict).find("bad") != std::string::npos)
			{
				Emit("skip", "Judge rejected reply in #" + channel.m_name + ", rewriting");
				std::string retry = user_prompt + "\n\nIMPORTANT: your previous attempt was rejected as sounding robotic, repetitive or revealing. Write a clearly different, natural, human reply.";
				std::string out2, err2;
				if (m_llm.Chat(system_prompt, retry, out2, err2, &model, image_uri))
				{
					out2 = Trimmed(out2);
					if (out2.size() >= 2 && ((out2.front() == '"' && out2.back() == '"') || (out2.front() == '`' && out2.back() == '`')))
						out2 = out2.substr(1, out2.size() - 2);
					out2 = Trimmed(out2);
					if (!out2.empty())
						reply_text = out2;
				}
			}
		}
		std::string plain_reply = reply_text;
		if (snap.m_fx)
			reply_text = TextFx::Apply(snap.m_fx, reply_text, 5);
		if (reply_text.empty())
		{
			Emit("error", "LLM #" + channel.m_name + ": empty reply");
			return;
		}

		if (!snap.m_read_delay && snap.m_delay > 0)
		{
			int wait = rand() % (snap.m_delay + 1);
			for (int left = wait * 10; left > 0 && *m_alive && m_running; left--)
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
		if (!*m_alive || !m_running)
			return;
		if (snap.m_typing)
		{
			std::string terr;
			m_client->SendTyping(channel.m_id, terr);
		}

		std::string send_error;
		std::string reply_id;
		if (!sender.ReplyText(channel.m_id, message_id, reply_text, send_error, &reply_id))
		{
			Emit("error", "Send failed #" + channel.m_name + ": " + send_error);
			return;
		}
		if (!reply_id.empty())
		{
			std::lock_guard<std::mutex> guard(m_lock);
			std::vector<std::string>& list = m_mine[channel.m_id];
			list.push_back(reply_id);
			if (list.size() > 80)
				list.erase(list.begin());
			if (!author_id.empty())
				m_partners[channel.m_id + "|" + author_id] = NowSeconds();
			if (m_partners.size() > 100)
				m_partners.erase(m_partners.begin());
		}
		if (snap.m_voice_reply)
		{
			std::string wav = TempWavPath();
			std::string serr;
			Sapi::WavInfo info;
			if (Sapi::ToWav(plain_reply, wav, 0, 0, serr) && Sapi::ReadWav(wav, info, serr))
			{
				std::string verr, vid;
				if (sender.SendVoiceMessage(channel.m_id, wav, verr, &vid))
					Emit("reply", "Voice message sent in #" + channel.m_name);
				else
					Emit("error", "Voice send failed #" + channel.m_name + ": " + verr);
			}
			else
				Emit("error", "TTS failed #" + channel.m_name + ": " + serr);
			std::remove(wav.c_str());
		}
		mine.push_back(reply_id);
		{
			std::lock_guard<std::mutex> guard(m_lock);
			std::vector<std::string>& recent_list = m_recent[channel.m_id];
			recent_list.push_back(CutText(reply_text, 120));
			if (recent_list.size() > 10)
				recent_list.erase(recent_list.begin());
		}
		Emit("reply", "Model " + model + " " + reason + " in #" + channel.m_name + " (" + trigger_name + "): " + CutText(reply_text, 120));
		if (snap.m_mem_on && !author_id.empty())
		{
			u64 now = NowSeconds();
			bool can_mem = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto last = m_last_mem.find(author_id);
				if (last == m_last_mem.end() || now >= last->second + 60)
				{
					m_last_mem[author_id] = now;
					can_mem = true;
				}
			}
			if (can_mem)
			{
				std::string card;
				{
					std::lock_guard<std::mutex> guard(m_lock);
					auto found = m_memory.find(author_id);
					if (found != m_memory.end())
						card = found->second;
				}
				std::string mem_block;
				size_t from = history.size() > 8 ? history.size() - 8 : 0;
				for (size_t i = from; i < history.size(); i++)
				{
					const C_Json& msg = history[i];
					const C_Json* msg_author = msg.Find("author");
					std::string who = "user";
					if (msg_author)
					{
						auto found = author_line.find(msg_author->GetText("id"));
						who = found != author_line.end() ? found->second : DisplayName(msg_author, "user");
					}
					std::string text = ReplaceMentions(ShortEmojiMarks(msg.GetText("content")), alias);
					if (Trimmed(text).empty())
						text = "[no text]";
					mem_block += who + ": " + CutText(text, 160) + "\n";
				}
				mem_block += trigger_who + ": " + CutText(trigger_text, 160) + "\n";
				std::string id_copy = author_id;
				std::string who_copy = trigger_who;
				std::string card_copy = card;
				std::string block_copy = mem_block;
				std::thread([this, id_copy, who_copy, card_copy, block_copy]() {
					std::string sys = "You maintain a small memory file about a Discord user from your conversations with them. Rules: output ONLY the updated fact list, one short line per fact, maximum 8 lines, plain text, no markdown, no quotes, no numbering. Facts are durable things only: who they are, their preferences, their attitude to us, conflicts, running topics, useful context. Do not invent facts that are not visible from the conversation. If nothing new was learned, output exactly: [unchanged]";
					std::string usr = "Current memory file about " + who_copy + ":\n" + (card_copy.empty() ? "(empty)" : card_copy) + "\n\nRecent conversation lines:\n" + block_copy + "\n\nOutput the updated memory file, or exactly [unchanged].";
					std::string out, err;
					if (m_llm.Chat(sys, usr, out, err))
					{
						std::string clean = Trimmed(out);
						if (clean.size() > 4 && Utf8Lowered(clean).find("unchanged") == std::string::npos)
							SaveMemory(id_copy, CutText(clean, 800));
					}
				}).detach();
			}
		}
	}

	void C_Responder::Emit(const std::string& kind, const std::string& text)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		S_ResponderLog log;
		log.m_stamp = NowSeconds();
		log.m_kind = kind;
		log.m_text = text;
		m_logs.push_back(log);
		if (m_logs.size() > 200)
			m_logs.erase(m_logs.begin());
	}

	std::vector<S_ResponderLog> C_Responder::Logs() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_logs;
	}

	void C_Responder::ClearLogs()
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_logs.clear();
	}
}
