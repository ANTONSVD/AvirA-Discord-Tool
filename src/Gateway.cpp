#include "Gateway.hpp"
#include <Windows.h>
#include <winhttp.h>

namespace AvirA
{
	static void SleepGate(int millis, std::atomic<bool>* alive)
	{
		for (int left = millis; left > 0; left -= 100)
		{
			if (alive && !*alive)
				break;
			std::this_thread::sleep_for(std::chrono::milliseconds(left > 100 ? 100 : left));
		}
	}

	static bool WsSend(HINTERNET ws, std::mutex& send, const std::string& text)
	{
		std::lock_guard<std::mutex> guard(send);
		if (!ws)
			return false;
		return WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (PVOID)text.data(), (DWORD)text.size()) == NO_ERROR;
	}

	static bool WsRecv(HINTERNET ws, std::string& out)
	{
		out.clear();
		BYTE buffer[32768];
		while (true)
		{
			DWORD got = 0;
			WINHTTP_WEB_SOCKET_BUFFER_TYPE kind = WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE;
			DWORD result = WinHttpWebSocketReceive(ws, buffer, sizeof(buffer), &got, &kind);
			if (result != NO_ERROR)
				return false;
			if (kind == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
				return false;
			out.append((char*)buffer, got);
			if (kind == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || kind == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)
				return true;
			if (out.size() > 64 * 1024 * 1024)
				return false;
		}
	}

	static void EmitNode(const C_Json& node, C_Gateway::PresenceFn& callback)
	{
		if (!callback)
			return;
		const C_Json* user = node.Find("user");
		std::string id = user ? user->GetText("id") : "";
		std::string status = node.GetText("status");
		if (id.empty() || status.empty())
			return;
		callback(id, status, C_DiscordClient::ActivitiesFromJson(node));
	}

	void C_Gateway::SetToken(const std::string& token)
	{
		m_token = Trimmed(token);
	}

	void C_Gateway::SetPresence(const PresenceFn& callback)
	{
		m_presence = callback;
	}

	void C_Gateway::SetChunk(const ChunkFn& callback)
	{
		m_chunk = callback;
	}

	void C_Gateway::SetEvent(const EventFn& callback)
	{
		m_event = callback;
	}

	void C_Gateway::RequestMembers(const std::string& guild, const std::string& user)
	{
		if (guild.empty() || user.empty())
			return;
		HINTERNET ws = nullptr;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			ws = (HINTERNET)m_ws;
		}
		if (!ws)
			return;
		WsSend(ws, m_send, "{\"op\":8,\"d\":{\"guild_id\":\"" + guild + "\",\"user_ids\":[\"" + user + "\"],\"limit\":5,\"presences\":true}}");
	}

	bool C_Gateway::SendRaw(const std::string& text)
	{
		if (text.empty())
			return false;
		HINTERNET ws = nullptr;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			ws = (HINTERNET)m_ws;
		}
		if (!ws)
			return false;
		return WsSend(ws, m_send, text);
	}

	bool C_Gateway::SendVoice(const std::string& guild, const std::string& channel, bool mute, bool deaf, bool video, bool corrupt)
	{
		std::string frame = "{\"op\":4,\"d\":{\"guild_id\":";
		if (guild.empty())
			frame += "null";
		else
			frame += "\"" + guild + "\"";
		frame += ",\"channel_id\":";
		if (channel.empty())
			frame += "null";
		else
			frame += "\"" + channel + "\"";
		frame += ",\"self_mute\":";
		frame += mute ? "true" : "false";
		frame += ",\"self_deaf\":";
		frame += deaf ? "true" : "false";
		frame += ",\"self_video\":";
		frame += video ? "true" : "false";
		frame += "}}";
		if (corrupt)
		{
			size_t at = frame.find("\"self_mute\":false");
			if (at != std::string::npos)
				frame.replace(at, 17, "NiceOneDiscord");
			else
			{
				at = frame.find("\"self_mute\":true");
				if (at != std::string::npos)
					frame.replace(at, 16, "NiceOneDiscor");
			}
		}
		return SendRaw(frame);
	}

	void C_Gateway::Start()
	{
		bool expected = false;
		if (!m_running.compare_exchange_strong(expected, true))
			return;
		if (m_token.empty())
		{
			m_running = false;
			return;
		}
		m_thread = std::thread(&C_Gateway::Worker, this);
	}

	void C_Gateway::Stop()
	{
		m_running = false;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_ws)
				WinHttpWebSocketClose((HINTERNET)m_ws, 1002, nullptr, 0);
		}
		if (m_thread.joinable())
			m_thread.join();
		SetState("off");
	}

	bool C_Gateway::Running() const
	{
		return m_running;
	}

	bool C_Gateway::SendPresence(int type, const std::string& name)
	{
		C_Json acts = C_Json::MakeList();
		if (!Trimmed(name).empty())
		{
			C_Json act = C_Json::MakeDict();
			act.Set("name", name);
			act.Set("type", type);
			acts.Push(act);
		}
		C_Json body = C_Json::MakeDict();
		body.Set("op", 3);
		C_Json d = C_Json::MakeDict();
		d.Set("since", 0);
		d.Set("activities", acts);
		d.Set("status", "online");
		d.Set("afk", false);
		body.Set("d", d);
		return SendRaw(body.Dump());
	}

	bool C_Gateway::OtherVoice(std::string& user, std::string& channel) const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		for (auto it = m_voice_users.begin(); it != m_voice_users.end(); ++it)
		{
			if (it->first == m_self || it->second.empty())
				continue;
			user = it->first;
			channel = it->second;
			return true;
		}
		user.clear();
		channel.clear();
		return false;
	}

	bool C_Gateway::VoiceUsers(const std::string& channel, std::vector<std::string>& users) const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		users.clear();
		for (auto it = m_voice_users.begin(); it != m_voice_users.end(); ++it)
		{
			if (it->first != m_self && it->second == channel)
				users.push_back(it->first);
		}
		return !users.empty();
	}

	std::string C_Gateway::SelfId() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_self;
	}

	void C_Gateway::Dispatch(const std::string& kind, const C_Json& data)
	{
		if (!m_event)
			return;
		static const char* kinds[] = { "MESSAGE_CREATE", "MESSAGE_UPDATE", "MESSAGE_DELETE", "GUILD_MEMBER_UPDATE", "GUILD_BAN_ADD", "GUILD_DELETE", "RELATIONSHIP_ADD", "RELATIONSHIP_DELETE", "GUILD_MEMBER_ADD" };
		for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
		{
			if (kind == kinds[i])
			{
				m_event(kind, data);
				return;
			}
		}
	}

	bool C_Gateway::SelfVoice(std::string& guild, std::string& channel)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		guild = m_self_guild;
		channel = m_self_channel;
		return !channel.empty();
	}

	bool C_Gateway::WaitLive(int millis)
	{
		for (int left = 0; left < millis; left += 100)
		{
			if (!m_running)
				return false;
			if (State() == "live")
				return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
		return State() == "live";
	}

	std::string C_Gateway::State() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_state;
	}

	void C_Gateway::SetState(const std::string& value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_state = value;
	}

	void C_Gateway::Worker()
	{
		while (m_running)
		{
			SetState("connecting");
			std::string host = "gateway.discord.gg";
			{
				C_Http http;
				S_HttpResult result = http.Get("/gateway");
				if (result.m_ok)
				{
					std::string url = C_Json::Parse(result.m_body).GetText("url");
					if (url.rfind("wss://", 0) == 0)
					{
						url = url.substr(6);
						size_t slash = url.find('/');
						host = slash == std::string::npos ? url : url.substr(0, slash);
					}
				}
			}
			if (!m_running)
				break;
			std::wstring wide_host(host.begin(), host.end());
			HINTERNET session = WinHttpOpen(L"AvirA-Discord-Tool/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
			if (!session)
			{
				SleepGate(5000, &m_running);
				continue;
			}
			WinHttpSetTimeouts(session, 15000, 15000, 30000, 90000);
			HINTERNET connect = WinHttpConnect(session, wide_host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
			HINTERNET request = nullptr;
			HINTERNET ws = nullptr;
			if (connect)
			{
				request = WinHttpOpenRequest(connect, L"GET", L"/?v=10&encoding=json", nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
				if (request && WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr))
					ws = WinHttpWebSocketCompleteUpgrade(request, NULL);
			}
			if (!ws)
			{
				if (request)
					WinHttpCloseHandle(request);
				if (connect)
					WinHttpCloseHandle(connect);
				WinHttpCloseHandle(session);
				SleepGate(5000, &m_running);
				continue;
			}
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_ws = ws;
			}
			std::string hello;
			int interval = 0;
			if (WsRecv(ws, hello))
			{
				C_Json root = C_Json::Parse(hello);
				if ((int)root.GetInt("op", -1) == 10)
				{
					const C_Json* data = root.Find("d");
					interval = data ? (int)data->GetInt("heartbeat_interval", 0) : 0;
				}
			}
			if (interval <= 0)
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_ws = nullptr;
				WinHttpCloseHandle(ws);
				WinHttpCloseHandle(request);
				WinHttpCloseHandle(connect);
				WinHttpCloseHandle(session);
				SleepGate(5000, &m_running);
				continue;
			}
			std::atomic<int> seq(-1);
			std::atomic<u64> ack(NowMillis());
			std::atomic<bool> beat(true);
			std::thread pulse([&]() {
				while (beat && m_running)
				{
					int current = seq.load();
					std::string frame = current < 0 ? "{\"op\":1,\"d\":null}" : "{\"op\":1,\"d\":" + FormatI32(current) + "}";
					WsSend(ws, m_send, frame);
					SleepGate(interval, &beat);
					if (beat && m_running && NowMillis() - ack.load() > (u64)interval * 2 + 15000)
					{
						WinHttpWebSocketClose(ws, 1002, nullptr, 0);
						break;
					}
				}
			});
			std::string identify = "{\"op\":2,\"d\":{\"token\":\"" + m_token + "\",\"capabilities\":16381,\"properties\":{\"os\":\"Windows\",\"browser\":\"Chrome\",\"device\":\"\"},\"presence\":{\"status\":\"online\",\"since\":0,\"activities\":[],\"afk\":false},\"compress\":false,\"intents\":131071}}";
			bool identified = WsSend(ws, m_send, identify);
			bool dead = !identified;
			while (m_running && !dead)
			{
				std::string message;
				if (!WsRecv(ws, message))
				{
					dead = true;
					break;
				}
				C_Json root = C_Json::Parse(message);
				if (!root.Valid())
					continue;
				int op = (int)root.GetInt("op", -1);
				if (op == 11)
				{
					ack.store(NowMillis());
					continue;
				}
				if (op == 7 || op == 9)
				{
					dead = true;
					break;
				}
				if (op != 0)
					continue;
				const C_Json* number = root.Find("s");
				if (number && number->m_type == E_JsonType::Number)
					seq.store((int)number->m_number);
				std::string kind = root.GetText("t");
				const C_Json* data = root.Find("d");
				if (kind.empty() || !data)
					continue;
				Dispatch(kind, *data);
				if (kind == "READY")
				{
					SetState("live");
					const C_Json* user = data->Find("user");
					std::string id = user ? user->GetText("id") : "";
					if (!id.empty())
					{
						std::lock_guard<std::mutex> guard(m_lock);
						m_self = id;
						m_voice_users.clear();
						m_other_user.clear();
						m_other_channel.clear();
						m_self_guild.clear();
						m_self_channel.clear();
					}
				}
				else if (kind == "VOICE_STATE_UPDATE")
				{
					std::string user = data->GetText("user_id");
					std::string chan = data->GetText("channel_id");
					std::lock_guard<std::mutex> guard(m_lock);
					if (user.empty())
					{
					}
					else if (user == m_self)
					{
						m_self_guild = data->GetText("guild_id");
						m_self_channel = chan;
					}
					else if (chan.empty())
					{
						m_voice_users.erase(user);
					}
					else
					{
						m_voice_users[user] = chan;
						m_other_user = user;
						m_other_channel = chan;
					}
				}
				else if (kind == "GUILD_MEMBERS_CHUNK")
				{
					std::vector<std::string> members;
					std::vector<S_ChunkPresence> presences;
					const C_Json* list = data->Find("members");
					if (list && list->m_type == E_JsonType::List)
					{
						for (size_t i = 0; i < list->m_list.size(); i++)
						{
							const C_Json* user = list->m_list[i].Find("user");
							std::string id = user ? user->GetText("id") : "";
							if (!id.empty())
								members.push_back(id);
						}
					}
					list = data->Find("presences");
					if (list && list->m_type == E_JsonType::List)
					{
						for (size_t i = 0; i < list->m_list.size(); i++)
						{
							const C_Json* user = list->m_list[i].Find("user");
							std::string id = user ? user->GetText("id") : "";
							std::string status = list->m_list[i].GetText("status");
							if (id.empty() || status.empty())
								continue;
							S_ChunkPresence presence;
							presence.m_id = id;
							presence.m_status = status;
							presence.m_games = C_DiscordClient::ActivitiesFromJson(list->m_list[i]);
							presences.push_back(presence);
						}
					}
					if (m_chunk && (!members.empty() || !presences.empty()))
						m_chunk(data->GetText("guild_id"), members, presences);
				}
				else if (kind == "GUILD_CREATE")
				{
					const C_Json* list = data->Find("presences");
					if (list && list->m_type == E_JsonType::List)
					{
						for (size_t i = 0; i < list->m_list.size(); i++)
							EmitNode(list->m_list[i], m_presence);
					}
					const C_Json* voices = data->Find("voice_states");
					if (voices && voices->m_type == E_JsonType::List)
					{
						std::string guild = data->GetText("id");
						std::lock_guard<std::mutex> guard(m_lock);
						for (size_t i = 0; i < voices->m_list.size(); i++)
						{
							std::string user = voices->m_list[i].GetText("user_id");
							std::string chan = voices->m_list[i].GetText("channel_id");
							if (user.empty())
								continue;
							if (user == m_self && !m_self.empty())
							{
								m_self_guild = guild;
								m_self_channel = chan;
							}
							else if (chan.empty())
								m_voice_users.erase(user);
							else
								m_voice_users[user] = chan;
						}
					}
				}
				else if (kind == "PRESENCE_UPDATE")
					EmitNode(*data, m_presence);
			}
			beat.store(false);
			if (pulse.joinable())
				pulse.join();
			{
				std::lock_guard<std::mutex> guard(m_lock);
				m_ws = nullptr;
			}
			WinHttpCloseHandle(ws);
			WinHttpCloseHandle(request);
			WinHttpCloseHandle(connect);
			WinHttpCloseHandle(session);
			if (m_running)
				SleepGate(5000, &m_running);
		}
	}
}
