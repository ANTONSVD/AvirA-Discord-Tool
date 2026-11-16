#include "Snipe.hpp"

namespace AvirA
{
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

	static std::string AuthorName(const C_Json& data)
	{
		const C_Json* author = data.Find("author");
		if (!author)
			return "user";
		std::string g = author->GetText("global_name");
		if (!g.empty())
			return g;
		std::string u = author->GetText("username");
		return u.empty() ? "user" : u;
	}

	static std::vector<std::string> SplitIds(const std::string& text)
	{
		std::vector<std::string> out;
		size_t at = 0;
		while (at < text.size())
		{
			size_t end = text.find(',', at);
			std::string part = Trimmed(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
			if (!part.empty())
				out.push_back(part);
			if (end == std::string::npos)
				break;
			at = end + 1;
		}
		return out;
	}

	static std::string JoinedIds(const C_Json& data)
	{
		std::string out;
		const C_Json* arr = data.Find("roles");
		if (!arr || arr->m_type != E_JsonType::List)
			return out;
		for (size_t i = 0; i < arr->Size(); i++)
		{
			std::string id = arr->At(i).m_type == E_JsonType::Dict ? arr->At(i).GetText("id") : arr->At(i).AsText();
			if (!id.empty())
			{
				if (!out.empty())
					out += ",";
				out += id;
			}
		}
		return out;
	}

	static std::string SortJoin(const std::vector<std::string>& ids)
	{
		std::vector<std::string> copy = ids;
		std::sort(copy.begin(), copy.end());
		std::string out;
		for (size_t i = 0; i < copy.size(); i++)
		{
			if (i)
				out += ",";
			out += copy[i];
		}
		return out;
	}

	void C_Snipe::SetMe(const std::string& id)
	{
		m_me = id;
	}

	void C_Snipe::SetWatchUsers(const std::vector<std::string>& ids)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_watch = ids;
	}

	void C_Snipe::SetHook(const std::string& url)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_hook = Trimmed(url);
	}

	std::string C_Snipe::Hook() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_hook;
	}

	void C_Snipe::SetClient(C_DiscordClient* client)
	{
		m_client = client;
	}

	void C_Snipe::SetOn(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_on = value;
	}

	bool C_Snipe::On() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_on;
	}

	void C_Snipe::SetLogDeleted(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_deleted = value;
	}

	bool C_Snipe::LogDeleted() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_deleted;
	}

	void C_Snipe::SetLogEdited(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_edited = value;
	}

	bool C_Snipe::LogEdited() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_edited;
	}

	void C_Snipe::SetLogGhost(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_ghost = value;
	}

	bool C_Snipe::LogGhost() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_ghost;
	}

	void C_Snipe::SetLogMentions(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_mentions = value;
	}

	bool C_Snipe::LogMentions() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_mentions;
	}

	void C_Snipe::SetLogWatchdog(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_watchdog = value;
	}

	bool C_Snipe::LogWatchdog() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_watchdog;
	}

	void C_Snipe::SetLogJoins(bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_joins = value;
	}

	bool C_Snipe::LogJoins() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_joins;
	}

	void C_Snipe::Cache(const S_SnipeMsg& msg)
	{
		std::deque<S_SnipeMsg>& list = m_cache[msg.m_channel];
		list.push_back(msg);
		while (list.size() > 100)
			list.pop_front();
		size_t total = 0;
		for (auto& pair : m_cache)
			total += pair.second.size();
		while (total > 3000 && !m_cache.empty())
		{
			auto it = m_cache.begin();
			while (total > 3000 && !it->second.empty())
			{
				it->second.pop_front();
				total--;
			}
			if (it->second.empty())
				m_cache.erase(it++);
			else
				++it;
		}
	}

	bool C_Snipe::Lookup(const std::string& id, S_SnipeMsg& out) const
	{
		for (auto& pair : m_cache)
		{
			for (auto& msg : pair.second)
			{
				if (msg.m_id == id)
				{
					out = msg;
					return true;
				}
			}
		}
		return false;
	}

	void C_Snipe::Push(const std::string& kind, const std::string& text, const std::string& channel, bool allow_hook)
	{
		S_SnipeEvent ev;
		ev.m_stamp = NowSeconds();
		ev.m_kind = kind;
		ev.m_text = text;
		ev.m_channel = channel;
		m_events.push_back(ev);
		if (m_events.size() > 300)
			m_events.erase(m_events.begin(), m_events.begin() + (m_events.size() - 300));
		if (allow_hook && !m_hook.empty() && m_client)
		{
			if (kind == "ghost" || kind == "mention" || kind == "watchdog")
				m_client->PostWebhook(m_hook, text);
		}
	}

	std::vector<S_SnipeEvent> C_Snipe::Events() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_events;
	}

	bool C_Snipe::FindCached(const std::string& id, S_SnipeMsg& out) const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return Lookup(id, out);
	}

	void C_Snipe::ClearEvents()
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_events.clear();
	}

	size_t C_Snipe::CachedCount() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		size_t total = 0;
		for (auto& pair : m_cache)
			total += pair.second.size();
		return total;
	}

	void C_Snipe::OnEvent(const std::string& kind, const C_Json& data)
	{
		{
			std::lock_guard<std::mutex> guard(m_lock);
			if (!m_on)
				return;
		}
		if (kind == "MESSAGE_CREATE")
		{
			S_SnipeMsg msg;
			msg.m_id = data.GetText("id");
			msg.m_channel = data.GetText("channel_id");
			msg.m_guild = data.GetText("guild_id");
			const C_Json* author = data.Find("author");
			msg.m_author_id = author ? author->GetText("id") : "";
			msg.m_author = AuthorName(data);
			msg.m_content = data.GetText("content");
			msg.m_stamp = NowSeconds();
			const C_Json* mentions = data.Find("mentions");
			if (mentions && mentions->m_type == E_JsonType::List)
			{
				for (size_t i = 0; i < mentions->Size(); i++)
				{
					std::string id = mentions->At(i).GetText("id");
					if (!id.empty())
						msg.m_mentions.push_back(id);
				}
			}
			bool pinged = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				Cache(msg);
				for (size_t i = 0; i < msg.m_mentions.size(); i++)
				{
					if (msg.m_mentions[i] == m_me)
					{
						pinged = true;
						break;
					}
				}
			}
			if (pinged && m_mentions)
			{
				std::lock_guard<std::mutex> guard(m_lock);
				Push("mention", "Pinged by " + msg.m_author + " in " + msg.m_channel + ": " + CutText(msg.m_content, 300), msg.m_channel, true);
			}
		}
		else if (kind == "MESSAGE_UPDATE")
		{
			std::string id = data.GetText("id");
			std::string new_content = data.GetText("content");
			S_SnipeMsg cached;
			bool have = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				have = Lookup(id, cached);
			}
			if (have && !new_content.empty() && new_content != cached.m_content && m_edited)
			{
				std::string text = AuthorName(data) + " edited in " + cached.m_channel + ":\nwas: " + CutText(cached.m_content, 200) + "\nnow: " + CutText(new_content, 200);
				{
					std::lock_guard<std::mutex> guard(m_lock);
					Push("edited", text, cached.m_channel, false);
					for (auto& pair : m_cache)
					{
						for (auto& msg : pair.second)
						{
							if (msg.m_id == id)
								msg.m_content = new_content;
						}
					}
				}
			}
		}
		else if (kind == "MESSAGE_DELETE")
		{
			std::string id = data.GetText("id");
			S_SnipeMsg cached;
			bool have = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				have = Lookup(id, cached);
			}
			if (have)
			{
				std::string log_kind;
				std::string text;
				if (!cached.m_mentions.empty() && m_ghost)
				{
					log_kind = "ghost";
					text = "GHOST PING: " + cached.m_author + " deleted in " + cached.m_channel + " (pinged " + FormatU64(cached.m_mentions.size()) + " users): " + CutText(cached.m_content, 250);
				}
				else if (m_deleted)
				{
					log_kind = "deleted";
					text = cached.m_author + " deleted in " + cached.m_channel + ": " + CutText(cached.m_content, 250);
				}
				{
					std::lock_guard<std::mutex> guard(m_lock);
					if (!log_kind.empty())
						Push(log_kind, text, cached.m_channel, true);
					auto& list = m_cache[cached.m_channel];
					for (size_t i = 0; i < list.size(); i++)
					{
						if (list[i].m_id == id)
						{
							list.erase(list.begin() + i);
							break;
						}
					}
				}
			}
		}
		else if (kind == "GUILD_MEMBER_UPDATE")
		{
			std::string uid = data.GetText("user_id");
			const C_Json* user = data.Find("user");
			if (uid.empty() && user)
				uid = user->GetText("id");
			if (uid.empty())
				return;
			std::string nick = data.GetText("nick");
			std::string roles = SortJoin(SplitIds(JoinedIds(data)));
			std::string timeout = data.GetText("communication_disabled_until");
			bool watch = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				if (uid == m_me)
					watch = true;
				for (size_t i = 0; i < m_watch.size(); i++)
				{
					if (m_watch[i] == uid)
					{
						watch = true;
						break;
					}
				}
				if (!watch || !m_watchdog)
					return;
			}
			std::string guild = data.GetText("guild_id");
			std::string key = guild + "|" + uid;
			std::string name = user ? AuthorName(*user) : uid;
			S_WatchState prev;
			bool had = false;
			{
				std::lock_guard<std::mutex> guard(m_lock);
				auto found = m_watch_state.find(key);
				if (found != m_watch_state.end())
				{
					prev = found->second;
					had = true;
				}
				S_WatchState next;
				next.m_nick = nick;
				next.m_roles = roles;
				next.m_timeout = timeout;
				m_watch_state[key] = next;
			}
			if (!had)
				return;
			if (prev.m_nick != nick && !nick.empty())
			{
				std::lock_guard<std::mutex> guard(m_lock);
				Push("watchdog", name + " (" + uid + ") guild " + guild + " nick: " + (prev.m_nick.empty() ? "(none)" : prev.m_nick) + " -> " + nick, guild, true);
			}
			std::vector<std::string> before = prev.m_roles.empty() ? std::vector<std::string>() : SplitIds(prev.m_roles);
			std::vector<std::string> after = SplitIds(roles);
			std::vector<std::string> added;
			std::vector<std::string> removed;
			for (size_t i = 0; i < after.size(); i++)
			{
				bool was = false;
				for (size_t k = 0; k < before.size(); k++)
				{
					if (before[k] == after[i])
					{
						was = true;
						break;
					}
				}
				if (!was)
					added.push_back(after[i]);
			}
			for (size_t i = 0; i < before.size(); i++)
			{
				bool still = false;
				for (size_t k = 0; k < after.size(); k++)
				{
					if (after[k] == before[i])
					{
						still = true;
						break;
					}
				}
				if (!still)
					removed.push_back(before[i]);
			}
			if (!added.empty() || !removed.empty())
			{
				std::string text = name + " (" + uid + ") guild " + guild + " roles:";
				for (size_t i = 0; i < added.size(); i++)
					text += " +" + added[i];
				for (size_t i = 0; i < removed.size(); i++)
					text += " -" + removed[i];
				std::lock_guard<std::mutex> guard(m_lock);
				Push("watchdog", text, guild, true);
			}
			if (prev.m_timeout != timeout)
			{
				std::string text = name + " (" + uid + ") guild " + guild + (timeout.size() < 12 ? " timeout removed" : " TIMED OUT until " + timeout);
				std::lock_guard<std::mutex> guard(m_lock);
				Push("watchdog", text, guild, true);
			}
		}
		else if (kind == "GUILD_BAN_ADD")
		{
			const C_Json* user = data.Find("user");
			std::string uid = user ? user->GetText("id") : "";
			std::string name = user ? AuthorName(*user) : uid;
			std::string text = name + " (" + uid + ") BANNED from guild " + data.GetText("guild_id");
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_watchdog)
				Push("watchdog", text, data.GetText("guild_id"), true);
		}
		else if (kind == "GUILD_DELETE")
		{
			if (data.GetBool("unavailable", false))
				return;
			std::string text = "Kicked or left guild " + data.GetText("id") + " (account no longer in it)";
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_watchdog)
				Push("watchdog", text, data.GetText("id"), true);
		}
		else if (kind == "RELATIONSHIP_ADD")
		{
			const C_Json* user = data.Find("user");
			int type = (int)data.GetInt("type", 0);
			std::string name = user ? AuthorName(*user) : "user";
			std::string uid = user ? user->GetText("id") : "";
			const char* what = type == 1 ? "friend added" : (type == 3 ? "incoming friend request" : (type == 4 ? "outgoing friend request" : "relationship add"));
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_watchdog)
				Push("watchdog", name + " (" + uid + ") " + what, "", false);
		}
		else if (kind == "RELATIONSHIP_DELETE")
		{
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_watchdog)
				Push("watchdog", "Friend/relationship removed: " + data.GetText("id"), "", false);
		}
		else if (kind == "GUILD_MEMBER_ADD")
		{
			std::string guild = data.GetText("guild_id");
			const C_Json* user = data.Find("user");
			std::string name = user ? AuthorName(*user) : "user";
			std::string uid = user ? user->GetText("id") : "";
			u64 minute = NowSeconds() / 60;
			std::string key = guild + "|" + FormatU64(minute);
			{
				std::lock_guard<std::mutex> guard(m_lock);
				int& count = m_join_minute[key];
				count++;
				if (m_join_minute.size() > 120)
					m_join_minute.clear();
				if (m_joins)
					Push("join", "Member joined guild " + guild + ": " + name + " (" + uid + ")", guild, false);
				if (count == 5 && m_watchdog)
					Push("watchdog", "JOIN BURST: 5+ joins/min in guild " + guild, guild, true);
			}
		}
	}
}
