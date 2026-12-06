#pragma once
#include "AvirA.hpp"
#include "Json.hpp"
#include "Discord.hpp"
#include <functional>
#include <unordered_map>

namespace AvirA
{
	struct S_ChunkPresence
	{
		std::string m_id;
		std::string m_status;
		std::vector<S_Activity> m_games;
	};

	class C_Gateway
	{
	public:
		using PresenceFn = std::function<void(const std::string&, const std::string&, const std::vector<S_Activity>&)>;
		using ChunkFn = std::function<void(const std::string&, const std::vector<std::string>&, const std::vector<S_ChunkPresence>&)>;
		using EventFn = std::function<void(const std::string&, const C_Json&)>;

		void SetToken(const std::string& token);
		void SetPresence(const PresenceFn& callback);
		void SetChunk(const ChunkFn& callback);
		void SetEvent(const EventFn& callback);
		void RequestMembers(const std::string& guild, const std::string& user);
		bool SendRaw(const std::string& text);
		bool SendVoice(const std::string& guild, const std::string& channel, bool mute, bool deaf, bool video, bool corrupt);
		bool SendPresence(int type, const std::string& name);
		bool SelfVoice(std::string& guild, std::string& channel);
		bool OtherVoice(std::string& user, std::string& channel) const;
		bool VoiceUsers(const std::string& channel, std::vector<std::string>& users) const;
		std::string SelfId() const;
		void Start();
		void Stop();
		bool Running() const;
		bool WaitLive(int millis);
		std::string State() const;

	private:
		void Worker();
		void SetState(const std::string& value);
		void Dispatch(const std::string& kind, const C_Json& data);

		std::string m_token;
		std::string m_self;
		std::string m_self_guild;
		std::string m_self_channel;
		std::string m_other_user;
		std::string m_other_channel;
		std::unordered_map<std::string, std::string> m_voice_users;
		PresenceFn m_presence;
		ChunkFn m_chunk;
		EventFn m_event;
		std::thread m_thread;
		std::atomic<bool> m_running = false;
		mutable std::mutex m_lock;
		std::string m_state = "off";
		void* m_ws = nullptr;
		std::mutex m_send;
	};
}
