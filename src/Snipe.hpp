#pragma once
#include "AvirA.hpp"
#include "Discord.hpp"
#include "Json.hpp"
#include <mutex>
#include <deque>
#include <map>

namespace AvirA
{
	struct S_SnipeMsg
	{
		std::string m_id;
		std::string m_channel;
		std::string m_guild;
		std::string m_author_id;
		std::string m_author;
		std::string m_content;
		u64 m_stamp = 0;
		std::vector<std::string> m_mentions;
	};

	struct S_SnipeEvent
	{
		u64 m_stamp = 0;
		std::string m_kind;
		std::string m_text;
		std::string m_channel;
	};

	class C_Snipe
	{
	public:
		void SetMe(const std::string& id);
		void SetClient(C_DiscordClient* client);
		void SetWatchUsers(const std::vector<std::string>& ids);
		void SetHook(const std::string& url);
		std::string Hook() const;
		void SetOn(bool value);
		bool On() const;
		void SetLogDeleted(bool value);
		bool LogDeleted() const;
		void SetLogEdited(bool value);
		bool LogEdited() const;
		void SetLogGhost(bool value);
		bool LogGhost() const;
		void SetLogMentions(bool value);
		bool LogMentions() const;
		void SetLogWatchdog(bool value);
		bool LogWatchdog() const;
		void SetLogJoins(bool value);
		bool LogJoins() const;

		void OnEvent(const std::string& kind, const C_Json& data);
		std::vector<S_SnipeEvent> Events() const;
		bool FindCached(const std::string& id, S_SnipeMsg& out) const;
		void ClearEvents();
		size_t CachedCount() const;

	private:
		struct S_WatchState
		{
			std::string m_nick;
			std::string m_roles;
			std::string m_timeout;
		};

		void Push(const std::string& kind, const std::string& text, const std::string& channel, bool allow_hook);
		void Cache(const S_SnipeMsg& msg);
		bool Lookup(const std::string& id, S_SnipeMsg& out) const;

		std::string m_me;
		std::vector<std::string> m_watch;
		std::string m_hook;
		C_DiscordClient* m_client = nullptr;
		bool m_on = true;
		bool m_deleted = true;
		bool m_edited = true;
		bool m_ghost = true;
		bool m_mentions = true;
		bool m_watchdog = true;
		bool m_joins = false;
		std::map<std::string, std::deque<S_SnipeMsg>> m_cache;
		std::vector<S_SnipeEvent> m_events;
		std::map<std::string, S_WatchState> m_watch_state;
		std::map<std::string, int> m_join_minute;
		std::string m_minute;
		mutable std::mutex m_lock;
	};
}
