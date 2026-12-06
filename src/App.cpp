#include "App.hpp"
#include "Theme.hpp"
#include "TextFx.hpp"
#include "Sapi.hpp"
#include "imgui.h"
#include <Windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <ShlObj.h>
#include <fstream>
#include <sstream>

namespace AvirA
{
	bool C_App::Initialize()
	{
		m_boot = NowMillis();
		m_store.Initialize();
		m_track_interval = m_store.Tracker()->Interval();
		m_auto_interval = m_store.Auto()->Interval();
		m_typing_interval = m_store.Typing()->Interval();
		m_rsp_open = m_store.ResponderOpen();
		m_rsp_interval = m_store.Responder()->Interval();
		m_rsp_context = m_store.Responder()->Context();
		m_rsp_min_len = m_store.Responder()->MinLen();
		m_rsp_cooldown = m_store.Responder()->Cooldown();
		m_rsp_delay = m_store.Responder()->Delay();
		m_rsp_reply_mine = m_store.Responder()->ReplyMine();
		m_rsp_mention_me = m_store.Responder()->MentionMe();
		m_rsp_typing = m_store.Responder()->TypingOn();
		m_rsp_min_len = m_store.Responder()->MinLen();
		m_rsp_dm_on = m_store.Responder()->DmOn();
		m_rsp_judge_on = m_store.Responder()->JudgeOn();
		m_rsp_vision_on = m_store.Responder()->VisionOn();
		m_rsp_voice_on = m_store.Responder()->VoiceOn();
		m_rsp_fx = m_store.Responder()->Fx();
		m_rsp_voice_reply = m_store.Responder()->VoiceReply();
		m_rsp_ref_reply = m_store.Responder()->RefReply();
		m_rsp_batch_on = m_store.Responder()->BatchOn();
		strncpy_s(m_rsp_judge_model, m_store.Responder()->JudgeModel().c_str(), sizeof(m_rsp_judge_model) - 1);
		{
			auto ids = m_store.Responder()->FilterIds();
			std::string joined;
			for (size_t i = 0; i < ids.size(); i++)
			{
				if (i)
					joined += ",";
				joined += ids[i];
			}
			strncpy_s(m_rsp_filter_ids, joined.c_str(), sizeof(m_rsp_filter_ids) - 1);
		}
		m_rsp_provider = m_store.Responder()->Llm().ActiveProvider();
		SyncRspProvider();
		strncpy_s(m_rsp_prompt, m_store.Responder()->Prompt().c_str(), sizeof(m_rsp_prompt) - 1);
		{
			C_Store::S_SnipeCfg sc = m_store.SnipeCfg();
			m_snipe_on = sc.m_on;
			m_snipe_deleted = sc.m_deleted;
			m_snipe_edited = sc.m_edited;
			m_snipe_ghost = sc.m_ghost;
			m_snipe_mentions = sc.m_mentions;
			m_snipe_watchdog = sc.m_watchdog;
			m_snipe_joins = sc.m_joins;
			strncpy_s(m_snipe_hook, sc.m_hook.c_str(), sizeof(m_snipe_hook) - 1);
		}
		{
			C_Store::S_RotCfg rc = m_store.RotCfg();
			strncpy_s(m_rot_status, rc.m_status.c_str(), sizeof(m_rot_status) - 1);
			m_rot_status_int = rc.m_status_int;
			m_rot_status_on = rc.m_status_on;
			strncpy_s(m_rot_act, rc.m_act.c_str(), sizeof(m_rot_act) - 1);
			m_rot_act_type = rc.m_act_type;
			m_rot_act_int = rc.m_act_int;
			m_rot_act_on = rc.m_act_on;
			strncpy_s(m_rot_bio, rc.m_bio.c_str(), sizeof(m_rot_bio) - 1);
			strncpy_s(m_rot_pron, rc.m_pron.c_str(), sizeof(m_rot_pron) - 1);
			m_dump_pages = m_store.DumpPages();
			m_dump_msgs = m_store.DumpMsgs();
			m_dump_all = m_store.DumpAll();
		}
		Sapi::Voices(m_tts_voices);
		m_store.Accent(m_accent[0], m_accent[1], m_accent[2]);
		C_Theme::m_accent_r = m_accent[0];
		C_Theme::m_accent_g = m_accent[1];
		C_Theme::m_accent_b = m_accent[2];
		C_Theme::Apply();
		m_clean_guild_id = m_store.PendingCleanGuild();
		m_clean_channel_id = m_store.PendingCleanChannel();
		m_clean_resolve = true;
		m_spam_mode = m_store.SpamOn();
		m_spam_count = m_store.SpamCount();
		m_spam_delay = m_store.SpamDelay();
		m_spam_numbers = m_store.SpamNumbers();
		m_spam_threads = m_store.SpamThreads();
		m_sender_del_count = m_store.SenderDelCount();
		strncpy_s(m_wh_url, m_store.LastHook().c_str(), sizeof(m_wh_url) - 1);
		m_filter.m_limit = m_store.CleanLimit();
		m_filter.m_only_text = m_store.CleanOnly();
		strncpy_s(m_clean_text, m_store.CleanText().c_str(), sizeof(m_clean_text) - 1);
		{
			int hours = m_store.CleanHours();
			int values[] = { 0, 1, 6, 24, 168, 720 };
			for (int i = 0; i < 6; i++)
			{
				if (values[i] == hours)
				{
					m_clean_hours_index = i;
					break;
				}
			}
		}
		std::string active = m_store.ActiveAccount();
		std::string saved_token = m_store.TokenFor(active);
		if (!active.empty() && !saved_token.empty())
		{
			strncpy_s(m_token_edit, saved_token.c_str(), sizeof(m_token_edit) - 1);
			m_login_error = "Logging in...";
			std::thread([this]() {
				Login();
			}).detach();
		}
		std::string hook = m_store.Tracker()->Webhook()->Url();
		strncpy_s(m_hook_edit, hook.c_str(), sizeof(m_hook_edit) - 1);
		m_nicks.Attach(m_store.Client());
		m_nicks.SetCaptchaKey(m_store.CaptchaKey());
		m_nicks.SetGuilds(m_store.NickGuilds());
		strncpy_s(m_captcha_key, m_store.CaptchaKey().c_str(), sizeof(m_captcha_key) - 1);
		m_nicks.ApplyNames(m_store.NickNames());
		m_nicks.SetSeconds(m_store.NickSeconds());
		m_nick_seconds = m_store.NickSeconds();
		m_nicks_loaded = true;
		m_filter.m_limit = 200;
		m_s2t.LoadConfig();
		m_s2t_cfg = m_s2t.Config();
		strncpy_s(m_s2t_prompt, m_s2t_cfg.m_prompt.c_str(), sizeof(m_s2t_prompt) - 1);
		strncpy_s(m_s2t_device, m_s2t_cfg.m_device.c_str(), sizeof(m_s2t_device) - 1);
		strncpy_s(m_s2t_manual, m_s2t_cfg.m_manual_channel.c_str(), sizeof(m_s2t_manual) - 1);
		strncpy_s(m_s2t_llm_model, m_s2t_cfg.m_llm_model.c_str(), sizeof(m_s2t_llm_model) - 1);
		strncpy_s(m_s2t_language, m_s2t_cfg.m_language.c_str(), sizeof(m_s2t_language) - 1);
		strncpy_s(m_s2t_stt_model, m_s2t_cfg.m_stt_model.c_str(), sizeof(m_s2t_stt_model) - 1);
		strncpy_s(m_s2t_account, m_s2t_cfg.m_account.c_str(), sizeof(m_s2t_account) - 1);
		m_ready = true;
		return true;
	}

	void C_App::SyncRspProvider()
	{
		C_Llm& llm = m_store.Responder()->Llm();
		auto providers = llm.Providers();
		if (providers.empty())
			return;
		int active = llm.ActiveProvider();
		if (active < 0 || (size_t)active >= providers.size())
		{
			active = 0;
			llm.SetActiveProvider(0);
		}
		m_rsp_provider = active;
		m_rsp_format = providers[active].m_format;
		strncpy_s(m_rsp_provider_name, providers[active].m_name.c_str(), sizeof(m_rsp_provider_name) - 1);
		strncpy_s(m_rsp_base, providers[active].m_base.c_str(), sizeof(m_rsp_base) - 1);
		strncpy_s(m_rsp_key, providers[active].m_key.c_str(), sizeof(m_rsp_key) - 1);
	}

	void C_App::StartS2t()
	{
		S_S2tConfig cfg = m_s2t_cfg;
		std::string account = cfg.m_account.empty() ? m_store.ActiveAccount() : cfg.m_account;
		std::string token = m_store.TokenFor(account);
		if (token.empty())
		{
			m_s2t.SetError("No Discord account token. Add or select an account first.");
			return;
		}
		C_Llm& llm = m_store.Responder()->Llm();
		auto providers = llm.Providers();
		int active = llm.ActiveProvider();
		if (providers.empty())
		{
			m_s2t.SetError("No speech provider. Add an OpenAI-compatible provider in Settings.");
			return;
		}
		if (active < 0 || (size_t)active >= providers.size()) active = 0;
		int speech = active;
		if (!cfg.m_stt_provider.empty())
		{
			bool found = false;
			for (size_t i = 0; i < providers.size(); i++)
			{
				if (providers[i].m_name == cfg.m_stt_provider) { speech = (int)i; found = true; break; }
			}
			if (!found)
			{
				m_s2t.SetError("The selected speech provider no longer exists. Pick another one on the Speech page.");
				return;
			}
		}
		if (providers[speech].m_key.empty())
		{
			m_s2t.SetError("The speech provider has no API key. Add one in Settings.");
			return;
		}
		std::string model = cfg.m_llm_model;
		if (model.empty() && !providers[active].m_models.empty())
		{
			for (const auto& item : providers[active].m_models)
			{
				if (item.m_on) { model = item.m_name; break; }
			}
			if (model.empty()) model = providers[active].m_models.front().m_name;
		}
		if (cfg.m_account.empty()) cfg.m_account = account;
		std::string speech_model = cfg.m_stt_model.empty() ? std::string("whisper-1") : cfg.m_stt_model;
		if (speech_model == "whisper-1" && providers[speech].m_base.find("openrouter") != std::string::npos) speech_model = "openai/whisper-1";
		if (speech_model != cfg.m_stt_model)
		{
			cfg.m_stt_model = speech_model;
			m_s2t_cfg.m_stt_model = speech_model;
			strncpy_s(m_s2t_stt_model, speech_model.c_str(), sizeof(m_s2t_stt_model) - 1);
		}
		m_s2t.SetConfig(cfg);
		m_s2t.SaveConfig();
		m_s2t.Start(token,
			providers[speech].m_base, providers[speech].m_format, providers[speech].m_key, speech_model,
			providers[active].m_base, providers[active].m_format, providers[active].m_key, model);
	}

	void C_App::Shutdown()
	{
		m_s2t.Stop();
		WaitBackground();
		m_nicks.Stop();
		m_store.Shutdown();
	}

	void C_App::SpawnBackground(std::function<void()> job)
	{
		{
			std::lock_guard<std::mutex> guard(m_bg_lock);
			m_bg_jobs++;
		}
		try
		{
			std::thread([this, job]() mutable {
				job();
				FinishBackground();
			}).detach();
		}
		catch (...)
		{
			FinishBackground();
		}
	}

	void C_App::FinishBackground()
	{
		std::lock_guard<std::mutex> guard(m_bg_lock);
		if (m_bg_jobs > 0)
			m_bg_jobs--;
		if (m_bg_jobs == 0)
			m_bg_cv.notify_all();
	}

	void C_App::WaitBackground()
	{
		std::unique_lock<std::mutex> guard(m_bg_lock);
		m_bg_cv.wait(guard, [this]() { return m_bg_jobs == 0; });
	}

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

	static std::string Utf8Cut(const std::string& text, size_t max)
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

	static std::vector<std::string> SplitIds(const std::string& text)
	{
		std::vector<std::string> out;
		std::unordered_set<std::string> seen;
		size_t at = 0;
		while (at < text.size())
		{
			size_t end = text.find_first_of(",; \n\t", at);
			std::string part = Trimmed(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
			if (!part.empty() && seen.insert(part).second)
				out.push_back(part);
			if (end == std::string::npos)
				break;
			at = end + 1;
		}
		return out;
	}

	void C_App::PickFilesViaDialog()
	{
		wchar_t buffer[32768] = {};
		OPENFILENAMEW dialog = {};
		dialog.lStructSize = sizeof(dialog);
		dialog.lpstrFile = buffer;
		dialog.nMaxFile = 32767;
		dialog.lpstrFilter = L"All files\0*.*\0Images\0*.png;*.jpg;*.jpeg;*.gif;*.webp;*.bmp\0Videos\0*.mp4;*.mov;*.webm;*.mkv;*.avi\0";
		dialog.nFilterIndex = 1;
		dialog.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
		if (!GetOpenFileNameW(&dialog))
			return;
		std::wstring first = buffer;
		size_t offset = first.size() + 1;
		if (offset >= 32767 || buffer[offset] == L'\0')
		{
			std::string path = WideToUtf8(first);
			if (!path.empty() && m_files.size() < 10)
				m_files.push_back(path);
			return;
		}
		std::wstring dir = first;
		while (offset < 32767 && buffer[offset] != L'\0' && m_files.size() < 10)
		{
			std::wstring name = &buffer[offset];
			offset += name.size() + 1;
			std::string path = WideToUtf8(dir + L"\\" + name);
			if (!path.empty())
				m_files.push_back(path);
		}
	}

	bool C_App::PickSingleFile(std::string& out)
	{
		wchar_t buffer[32768] = {};
		OPENFILENAMEW dialog = {};
		dialog.lStructSize = sizeof(dialog);
		dialog.lpstrFile = buffer;
		dialog.nMaxFile = 32767;
		dialog.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.gif;*.webp;*.bmp\0All files\0*.*\0";
		dialog.nFilterIndex = 1;
		dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
		if (!GetOpenFileNameW(&dialog))
			return false;
		out = WideToUtf8(buffer);
		return !out.empty();
	}

	std::vector<S_Channel> C_App::FlatChannels()
	{
		std::vector<S_Channel> out;
		auto& entries = m_store.Spammer()->Entries();
		for (size_t i = 0; i < entries.size(); i++)
		{
			for (size_t k = 0; k < entries[i].m_channels.size(); k++)
				out.push_back(entries[i].m_channels[k]);
		}
		return out;
	}

	void C_App::Login()
	{
		m_login_error.clear();
		std::string token = Trimmed(m_token_edit);
		if (token.empty())
		{
			m_login_error = "Paste token first";
			return;
		}
		m_store.SetToken(token);
		m_store.Client()->SetToken(token);
		std::string name;
		std::string id;
		if (!m_store.Client()->CheckToken(name, id))
		{
			m_login_error = "Bad token";
			m_store.SetMe("", "");
			return;
		}
		m_store.SetMe(name, id);
		m_store.AddOrUpdateAccount(id, name, token);
		m_store.SetActiveAccount(id);
		m_store.Save();
		m_login_error.clear();
		m_sender_auto_tried = false;
		m_sender_channels_auto_tried = false;
		RefreshSender();
	}

	void C_App::LogoutSession()
	{
		m_voip_on = false;
		m_rot_status_on = false;
		m_rot_act_on = false;
		m_store.Tracker()->Stop();
		m_store.Auto()->Stop();
		m_store.Responder()->Stop();
		m_store.Typing()->Stop();
		m_store.SetToken("");
		m_store.Client()->Clear();
		m_store.SetMe("", "");
		m_store.Spammer()->Entries().clear();
		m_store.Spammer()->ClearLastBatch();
		m_store.Cleaner()->Clear();
		m_dm_channels.clear();
		m_dm_loaded = false;
		m_sender_auto_tried = false;
		m_sender_channels_auto_tried = false;
	}

	void C_App::Logout()
	{
		LogoutSession();
		memset(m_token_edit, 0, sizeof(m_token_edit));
	}

	void C_App::ExportTrackLog(const std::string& id)
	{
		m_track_saved.clear();
		S_Tracked* item = m_store.Tracker()->Find(id);
		if (!item)
			return;
		S_Tracked copy = *item;
		char docs[MAX_PATH] = {};
		std::string dir = ".";
		if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, docs)))
			dir = docs;
		std::string name = copy.m_last.m_name.empty() ? copy.m_id : copy.m_last.m_name;
		std::string safe;
		for (char c : name)
		{
			if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
				safe.push_back(c);
			else
				safe.push_back('_');
		}
		if (safe.empty())
			safe = copy.m_id;
		std::string path = dir + "\\AvirA_track_" + safe + "_" + copy.m_id + ".txt";
		std::string out = "\xEF\xBB\xBF";
		out += "AvirA track " + (copy.m_last.m_name.empty() ? copy.m_id : copy.m_last.m_name + " (" + copy.m_id + ")") + "\n";
		out += "Exported " + TimeString(NowSeconds()) + "\n";
		out += "Status: " + (copy.m_last.m_status.empty() ? "-" : copy.m_last.m_status) + "\n";
		out += "Game: " + (copy.m_last.GameText().empty() ? "-" : copy.m_last.GameText()) + "\n";
		out += "Bio: " + (copy.m_last.m_bio.empty() ? "-" : copy.m_last.m_bio) + "\n";
		out += "--- logs ---\n";
		for (size_t i = 0; i < copy.m_logs.size(); i++)
			out += "[" + TimeString(copy.m_logs[i].m_stamp) + "] [" + copy.m_logs[i].m_kind + "] " + copy.m_logs[i].m_text + "\n";
		out += "--- avatars ---\n";
		for (size_t i = 0; i < copy.m_avatars.size(); i++)
			out += "[" + TimeString(copy.m_avatars[i].m_stamp) + "] " + copy.m_avatars[i].m_url + "\n";
		out += "--- banners ---\n";
		for (size_t i = 0; i < copy.m_banners.size(); i++)
			out += "[" + TimeString(copy.m_banners[i].m_stamp) + "] " + copy.m_banners[i].m_url + "\n";
		FILE* file = nullptr;
		if (fopen_s(&file, path.c_str(), "wb") != 0 || !file)
		{
			m_track_saved = "Save failed";
			return;
		}
		std::fwrite(out.data(), 1, out.size(), file);
		std::fclose(file);
		m_track_saved = path;
	}

	static std::string CleanId(const std::string& text)
	{
		std::string out;
		for (size_t i = 0; i < text.size(); i++)
		{
			if (text[i] >= '0' && text[i] <= '9')
				out.push_back(text[i]);
		}
		return out;
	}

	void C_App::AddTracked()
	{
		m_track_error.clear();
		std::string id = Trimmed(m_id_edit);
		if (id.empty())
		{
			auto list = m_store.Tracker()->All();
			if (list.empty())
			{
				m_track_error = "Paste user id";
				return;
			}
			m_log_tab = list[0]->m_id;
			if (!m_store.Tracker()->Running())
			{
				if (!m_store.Logged())
				{
					m_track_error = "Login first";
					return;
				}
				m_store.Tracker()->Start();
			}
			return;
		}
		std::string error;
		if (!m_store.Tracker()->Add(id, error))
		{
			m_track_error = error;
			return;
		}
		memset(m_id_edit, 0, sizeof(m_id_edit));
		m_log_tab = CleanId(id);
		m_store.Save();
	}

	void C_App::RefreshSender()
	{
		m_spam_error.clear();
		std::string error;
		if (!m_store.Spammer()->RefreshGuilds(error))
		{
			m_spam_error = error;
			return;
		}
		m_store.Spammer()->ApplyFavorites(m_store.SavedFavorites());
		if (m_store.Spammer()->Entries().empty())
			m_spam_error = "No servers";
	}

	void C_App::RefreshSenderChannels(size_t index)
	{
		auto& entries = m_store.Spammer()->Entries();
		if (index >= entries.size())
			return;
		std::string guild_id = entries[index].m_guild.m_id;
		std::string guild_name = entries[index].m_guild.m_name;
		std::string error;
		if (!m_store.Spammer()->RefreshChannels(entries[index], error))
			m_spam_error = error;
		else
		{
			auto saved = m_store.SavedPicks();
			auto found = saved.find(guild_id);
			if (found != saved.end())
				m_store.Spammer()->ApplyPicks(guild_id, found->second);
			if (entries[index].m_channels.empty())
				m_spam_error = guild_name + ": no text channels";
		}
	}

	void C_App::RefreshAllSenderChannels(bool favorites_only)
	{
		if (m_sender_loading_all)
			return;
		C_Spammer* spammer = m_store.Spammer();
		if (favorites_only && spammer->Favorites().empty())
		{
			m_spam_error = "No favorite servers. Star a server to load it automatically.";
			return;
		}
		m_sender_loading_all = true;
		m_spam_error = favorites_only ? "Loading favorite channels..." : "Loading channels...";
		SpawnBackground([this, spammer, favorites_only]() {
			std::string error;
			std::atomic<int> done(0);
			spammer->RefreshAllChannels(error, &done, favorites_only);
			auto saved = m_store.SavedPicks();
			for (auto& pair : saved)
				spammer->ApplyPicks(pair.first, pair.second);
			size_t total = 0;
			for (size_t i = 0; i < spammer->Entries().size(); i++)
			{
				if (favorites_only && !spammer->Entries()[i].m_favorite)
					continue;
				total += spammer->Entries()[i].m_channels.size();
			}
			std::string label = favorites_only ? "Favorite channels: " : "Channels: ";
			m_spam_error = error.empty() ? (label + FormatU64(total)) : error;
			m_sender_loading_all = false;
			m_store_dirty = true;
		});
	}

	void C_App::SendSpam()
	{
		SendSpamWith(m_message_edit);
	}

	void C_App::SendSpamWith(const std::string& text)
	{
		if (m_spam_busy)
			return;
		m_spam_error.clear();
		m_spam_busy = true;
		m_spam_done = 0;
		m_spam_total = 0;
		m_spam_delay_now = m_spam_delay;
		std::string copy = text;
		std::vector<std::string> files = m_files;
		C_Spammer* spammer = m_store.Spammer();
		bool spam = m_spam_mode;
		int count = m_spam_count;
		int delay = m_spam_delay;
		bool numbers = m_spam_numbers;
		int workers = m_spam_threads;
		std::vector<std::string> account_ids = m_store.SenderAccounts();
		std::vector<C_Store::S_Account> accounts = m_store.Accounts();
		std::string active = m_store.MeId();
		std::thread([this, spammer, copy, files, spam, count, delay, numbers, workers, account_ids, accounts, active]() {
			std::vector<C_DiscordClient> clients;
			std::vector<std::string> labels;
			std::vector<std::string> used_ids;
			std::vector<C_DiscordClient*> pointers;
			if (account_ids.empty())
			{
				for (size_t i = 0; i < accounts.size(); i++)
				{
					if (accounts[i].m_id == active)
					{
						clients.push_back(C_DiscordClient());
						clients.back().SetToken(accounts[i].m_token);
						labels.push_back(accounts[i].m_name);
						used_ids.push_back(accounts[i].m_id);
						break;
					}
				}
				if (clients.empty())
				{
					clients.push_back(C_DiscordClient());
					clients.back().SetToken(m_store.Token());
					labels.push_back(m_store.MeName());
					used_ids.push_back(active);
				}
			}
			else
			{
				for (size_t i = 0; i < account_ids.size(); i++)
				{
					for (size_t k = 0; k < accounts.size(); k++)
					{
						if (accounts[k].m_id == account_ids[i])
						{
							clients.push_back(C_DiscordClient());
							clients.back().SetToken(accounts[k].m_token);
							labels.push_back(accounts[k].m_name);
							used_ids.push_back(accounts[k].m_id);
							break;
						}
					}
				}
			}
			if (clients.empty())
			{
				m_spam_error = "Pick accounts";
				m_spam_busy = false;
				return;
			}
			for (size_t i = 0; i < clients.size(); i++)
				pointers.push_back(&clients[i]);
			std::vector<S_SendTarget> targets = spammer->BuildMultiTargets(pointers, labels, used_ids);
			S_SendOptions options;
			options.m_repeat = spam ? count : 1;
			options.m_delay_ms = delay;
			options.m_numbers = numbers && spam;
			options.m_tts = m_send_tts;
			options.m_workers = workers;
			options.m_delay_view = &m_spam_delay_now;
			std::string error;
			spammer->SendTargets(targets, copy, files, options, error, &m_spam_done, &m_spam_total);
			m_spam_error = error;
			m_spam_busy = false;
		}).detach();
	}

	void C_App::SendPoll()
	{
		if (m_poll_busy || m_spam_busy)
			return;
		if (!m_store.Logged())
		{
			m_poll_error = "Login first";
			return;
		}
		m_poll_busy = true;
		m_poll_error.clear();
		std::string text = m_poll_text;
		std::string question = m_poll_q;
		std::vector<std::string> answers;
		for (int i = 0; i < m_poll_n && i < 10; i++)
		{
			if (!Trimmed(m_poll_a[i]).empty())
				answers.push_back(m_poll_a[i]);
		}
		int hours = m_poll_hours;
		bool multi = m_poll_multi;
		auto& entries = m_store.Spammer()->Entries();
		std::vector<S_Channel> targets;
		for (size_t i = 0; i < entries.size(); i++)
		{
			for (size_t k = 0; k < entries[i].m_channels.size() && k < entries[i].m_picked.size(); k++)
			{
				if (entries[i].m_picked[k])
					targets.push_back(entries[i].m_channels[k]);
			}
		}
		C_DiscordClient* client = m_store.Client();
		std::thread([this, client, targets, text, question, answers, hours, multi]() {
			int sent = 0;
			int failed = 0;
			for (size_t i = 0; i < targets.size(); i++)
			{
				std::string error;
				if (client->SendPoll(targets[i].m_id, text, question, answers, hours, multi, error))
					sent++;
				else
				{
					failed++;
					m_poll_error = targets[i].m_name + ": " + error;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(800));
			}
			if (failed == 0)
				m_poll_error = "Sent " + FormatI32(sent);
			m_poll_busy = false;
		}).detach();
	}

	void C_App::DeleteSenderMine()
	{
		if (m_sdel_busy || m_spam_busy)
			return;
		if (!m_store.Logged())
		{
			m_spam_error = "Login first";
			return;
		}
		m_sdel_busy = true;
		m_sdel_done = 0;
		m_sdel_total = 0;
		m_spam_error = "Deleting mine...";
		auto& entries = m_store.Spammer()->Entries();
		std::vector<S_Channel> targets;
		for (size_t i = 0; i < entries.size(); i++)
		{
			for (size_t k = 0; k < entries[i].m_channels.size() && k < entries[i].m_picked.size(); k++)
			{
				if (entries[i].m_picked[k])
					targets.push_back(entries[i].m_channels[k]);
			}
		}
		int count = m_sender_del_count;
		C_DiscordClient* client = m_store.Client();
		std::string me = m_store.MeId();
		std::thread([this, client, me, targets, count]() {
			int deleted = 0;
			int failed = 0;
			m_sdel_total = (int)targets.size();
			for (size_t i = 0; i < targets.size(); i++)
			{
				std::vector<S_Message> found;
				client->FetchMyMessages(targets[i].m_id, me, count, found);
				for (size_t k = 0; k < found.size(); k++)
				{
					if (!client->DeleteMessage(targets[i].m_id, found[k].m_id))
						failed++;
					else
						deleted++;
					std::this_thread::sleep_for(std::chrono::milliseconds(450));
				}
				m_sdel_done++;
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
			}
			if (failed > 0)
				m_spam_error = "Deleted " + FormatI32(deleted) + ", fails " + FormatI32(failed);
			else
				m_spam_error = "Deleted " + FormatI32(deleted);
			m_sdel_busy = false;
		}).detach();
	}

	void C_App::DeleteLastBatch()
	{
		if (m_undel_busy || m_spam_busy || m_sdel_busy)
			return;
		C_Spammer* spammer = m_store.Spammer();
		std::vector<S_SentItem> batch = spammer->LastBatch();
		if (batch.empty())
		{
			m_spam_error = "Nothing sent yet";
			return;
		}
		if (!m_store.Logged())
		{
			m_spam_error = "Login first";
			return;
		}
		m_undel_busy = true;
		m_undel_done = 0;
		m_undel_total = (int)batch.size();
		m_spam_error = "Deleting last batch...";
		std::vector<C_Store::S_Account> accounts = m_store.Accounts();
		std::thread([this, spammer, batch, accounts]() {
			std::vector<C_DiscordClient> clients;
			std::vector<std::string> ids;
			for (size_t i = 0; i < accounts.size(); i++)
			{
				clients.push_back(C_DiscordClient());
				clients.back().SetToken(accounts[i].m_token);
				ids.push_back(accounts[i].m_id);
			}
			C_DiscordClient* fallback = m_store.Client();
			int deleted = 0;
			int failed = 0;
			for (size_t i = 0; i < batch.size(); i++)
			{
				C_DiscordClient* client = fallback;
				for (size_t k = 0; k < ids.size(); k++)
				{
					if (ids[k] == batch[i].m_account)
					{
						client = &clients[k];
						break;
					}
				}
				if (!client->DeleteMessage(batch[i].m_channel, batch[i].m_id))
					failed++;
				else
					deleted++;
				m_undel_done++;
				std::this_thread::sleep_for(std::chrono::milliseconds(450));
			}
			if (failed > 0)
				m_spam_error = "Deleted " + FormatI32(deleted) + ", fails " + FormatI32(failed);
			else
				m_spam_error = "Deleted " + FormatI32(deleted);
			spammer->ClearLastBatch();
			m_undel_busy = false;
		}).detach();
	}

	void C_App::LoadDMs()
	{
		if (m_dm_busy)
			return;
		m_dm_busy = true;
		C_DiscordClient* client = m_store.Client();
		std::thread([this, client]() {
			std::vector<S_Channel> out;
			if (client->FetchDMs(out))
			{
				m_dm_channels = out;
				m_dm_loaded = true;
			}
			m_dm_busy = false;
		}).detach();
	}

	std::vector<S_Channel> C_App::CleanerChannels()
	{
		std::vector<S_Channel> out;
		auto& entries = m_store.Spammer()->Entries();
		if (m_clean_guild_index <= 0)
		{
			for (size_t i = 0; i < entries.size(); i++)
			{
				for (size_t k = 0; k < entries[i].m_channels.size(); k++)
					out.push_back(entries[i].m_channels[k]);
			}
			return out;
		}
		size_t index = (size_t)(m_clean_guild_index - 1);
		if (index < entries.size())
			return entries[index].m_channels;
		if (index == entries.size())
			return m_dm_channels;
		return out;
	}

	void C_App::RefreshCleaner()
	{
		if (m_clean_busy)
			return;
		m_clean_error.clear();
		if (!m_store.Logged())
		{
			m_clean_error = "Login first";
			return;
		}
		m_clean_busy = true;
		m_clean_done = 0;
		C_Spammer* spammer = m_store.Spammer();
		C_Cleaner* cleaner = m_store.Cleaner();
		C_DiscordClient* client = m_store.Client();
		S_CleanFilter filter = m_filter;
		int guild_index = m_clean_guild_index;
		int channel_index = m_clean_channel_index;
		std::string want_guild = "all";
		{
			auto& live = spammer->Entries();
			if (guild_index > 0)
			{
				if ((size_t)(guild_index - 1) < live.size())
					want_guild = live[guild_index - 1].m_guild.m_id;
				else
					want_guild = "dm";
			}
		}
		std::thread([this, spammer, cleaner, client, filter, guild_index, channel_index, want_guild]() {
			std::string error;
			if (want_guild == "dm")
			{
				std::vector<S_Channel> dm;
				if (!client->FetchDMs(dm))
				{
					m_clean_error = "No DMs";
					m_clean_busy = false;
					return;
				}
				m_dm_channels = dm;
				m_dm_loaded = true;
			}
			else if (spammer->Entries().empty())
			{
				if (!spammer->RefreshGuilds(error))
				{
					m_clean_error = error;
					m_clean_busy = false;
					return;
				}
				spammer->ApplyFavorites(m_store.SavedFavorites());
			}
			std::vector<std::string> guild_ids;
			if (guild_index <= 0)
			{
				for (size_t i = 0; i < spammer->Entries().size(); i++)
					guild_ids.push_back(spammer->Entries()[i].m_guild.m_id);
			}
			else
			{
				size_t index = (size_t)(guild_index - 1);
				if (index < spammer->Entries().size())
					guild_ids.push_back(spammer->Entries()[index].m_guild.m_id);
			}
			for (size_t i = 0; i < guild_ids.size(); i++)
			{
				S_GuildEntry* entry = spammer->FindEntry(guild_ids[i]);
				if (entry && !entry->m_loaded)
				{
					std::string channel_error;
					spammer->RefreshChannels(*entry, channel_error);
					std::this_thread::sleep_for(std::chrono::milliseconds(250));
				}
			}
			std::vector<S_Channel> channels;
			if (want_guild == "dm")
				channels = m_dm_channels;
			else if (want_guild == "all")
			{
				for (size_t i = 0; i < spammer->Entries().size(); i++)
				{
					for (size_t k = 0; k < spammer->Entries()[i].m_channels.size(); k++)
						channels.push_back(spammer->Entries()[i].m_channels[k]);
				}
			}
			else
			{
				S_GuildEntry* entry = spammer->FindEntry(want_guild);
				if (entry)
				{
					if (!entry->m_loaded)
					{
						std::string channel_error;
						spammer->RefreshChannels(*entry, channel_error);
					}
					channels = entry->m_channels;
				}
			}
			if (channels.empty())
			{
				m_clean_error = "No channels, load them in Sender";
				m_clean_busy = false;
				return;
			}
			S_CleanFilter use = filter;
			if (channel_index > 0 && (size_t)(channel_index - 1) < channels.size())
				use.m_channel = channels[channel_index - 1].m_id;
			else
				use.m_channel = "all";
			std::string refresh_error;
			cleaner->Refresh(channels, use, refresh_error, &m_clean_done);
			if (!refresh_error.empty())
				m_clean_error = refresh_error;
			else
				m_clean_error = "Found " + FormatU64(cleaner->Items().size());
			m_clean_busy = false;
		}).detach();
	}

	void C_App::DeleteCleaner()
	{
		if (m_clean_deleting)
			return;
		m_clean_error.clear();
		m_clean_deleting = true;
		C_Cleaner* cleaner = m_store.Cleaner();
		std::thread([this, cleaner]() {
			std::string error;
			std::atomic<int> done(0);
			std::atomic<int> total(0);
			bool ok = cleaner->DeletePicked(error, &done, &total);
			m_clean_error = error;
			if (ok)
				m_clean_error = "Deleted";
			m_clean_deleting = false;
		}).detach();
	}

	std::shared_ptr<C_DiscordClient> C_App::ActionClient(const std::string& account)
	{
		return std::make_shared<C_DiscordClient>(m_store.ClientFor(account));
	}

	void C_App::DrawAccountPicker(const char* id, std::string& selected)
	{
		auto accounts = m_store.Accounts();
		std::string preview = "Main account";
		for (size_t i = 0; i < accounts.size(); i++)
		{
			if (!selected.empty() && accounts[i].m_id == selected)
				preview = accounts[i].m_name;
		}
		ImGui::PushItemWidth(170);
		if (ImGui::BeginCombo(id, preview.c_str()))
		{
			if (ImGui::Selectable("Main account", selected.empty() || selected == m_store.MeId()))
				selected.clear();
			for (size_t i = 0; i < accounts.size(); i++)
			{
				bool sel = !selected.empty() && selected == accounts[i].m_id;
				if (ImGui::Selectable((accounts[i].m_name + "##acct" + accounts[i].m_id).c_str(), sel))
					selected = accounts[i].m_id;
			}
			ImGui::EndCombo();
		}
		ImGui::PopItemWidth();
	}

	void C_App::DrawLogin()
	{
		ImVec2 avail = ImGui::GetContentRegionAvail();
		float width = 360.0f;
		ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + (avail.x - width) * 0.5f, avail.y * 0.16f));
		ImGui::PushItemWidth(-1);
		ImGui::InputTextWithHint("##login_token", "Paste token here", m_token_edit, sizeof(m_token_edit), ImGuiInputTextFlags_Password);
		ImGui::PopItemWidth();
		ImGui::Dummy(ImVec2(0, 6));
		if (C_Theme::PrimaryButton("Connect##login", ImVec2(-1, 34)))
			Login();
		if (!m_login_error.empty())
		{
			if (g_font_small)
				ImGui::PushFont(g_font_small);
			ImGui::TextColored(ImVec4(1, 0.55f, 0.55f, 1), "%s", m_login_error.c_str());
			if (g_font_small)
				ImGui::PopFont();
		}
		auto accounts = m_store.Accounts();
		if (!accounts.empty())
		{
			ImGui::Dummy(ImVec2(0, 10));
			C_Theme::Divider();
			if (g_font_small)
				ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 0.45f));
			ImGui::TextUnformatted("saved accounts");
			ImGui::PopStyleColor();
			if (g_font_small)
				ImGui::PopFont();
			for (size_t i = 0; i < accounts.size(); i++)
			{
				if (ImGui::Selectable((accounts[i].m_name + "  " + accounts[i].m_id + "##saved" + FormatU64(i)).c_str()))
				{
					strncpy_s(m_token_edit, accounts[i].m_token.c_str(), sizeof(m_token_edit) - 1);
					Login();
				}
			}
		}
	}

	void C_App::DrawTracker()
	{
		C_Theme::PageTitle("Tracker", "watch profiles and catch every change");
		ImGui::BeginChild("track_add", ImVec2(0, 96), true);
		C_Theme::SectionHeader("Tracker");
		C_Theme::Help("Add user id, tool remembers profile and logs every change");
		ImGui::PushItemWidth(190);
		ImGui::InputTextWithHint("##uid", "User id, like 123456789", m_id_edit, sizeof(m_id_edit));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button("Watch", ImVec2(84, 0)))
			AddTracked();
		ImGui::SameLine();
		ImGui::PushItemWidth(130);
		if (C_Theme::SliderInt("Every, sec", &m_track_interval, 5, 120))
		{
			m_store.Tracker()->SetInterval(m_track_interval);
			m_store.Save();
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool running = m_store.Tracker()->Running();
		if (C_Theme::FadedButton("##trackrun", running ? "Stop" : "Start", running, 78))
		{
			if (running)
				m_store.Tracker()->Stop();
			else
				m_store.Tracker()->Start();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Check now"))
		{
			if (!m_track_busy)
			{
				m_track_busy = true;
				C_Tracker* tracker = m_store.Tracker();
				SpawnBackground([this, tracker]() {
					tracker->PollOnce();
					m_track_busy = false;
				});
			}
		}
		if (m_track_busy)
		{
			ImGui::SameLine();
			C_Theme::Spinner("##trackspin", 16, 2.5f);
		}
		if (running)
		{
			ImGui::SameLine();
			std::string live = m_store.Tracker()->GatewayState();
			if (live == "live")
			{
				float pulse = C_Theme::Pulse(NowMillis(), 0.6f);
				ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f + 0.4f * pulse, 0.9f, 0.45f, 1.0f));
				ImGui::Text("live");
				ImGui::PopStyleColor();
			}
			else
				ImGui::TextDisabled("feed: %s", live.c_str());
		}
		if (!m_track_error.empty())
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_track_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("track_hook", ImVec2(0, 86), true);
		ImGui::PushItemWidth(-110);
		if (ImGui::InputTextWithHint("##hook", "https://discord.com/api/webhooks/...", m_hook_edit, sizeof(m_hook_edit)))
		{
			m_store.Tracker()->Webhook()->SetUrl(m_hook_edit);
			m_store.Save();
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::TextDisabled(m_store.Tracker()->Webhook()->Enabled() ? "linked" : "off");
		C_Theme::Help("Discord webhook for changes, empty = only in app");
		ImGui::EndChild();

		auto list = m_store.Tracker()->All();
		if (list.empty())
		{
			C_Theme::Card("track_empty_card", 96, nullptr, nullptr);
			C_Theme::EmptyState("Nobody watched yet. Paste an id above.");
			C_Theme::CardEnd();
			return;
		}
		if (m_log_tab.empty() && !list.empty())
			m_log_tab = list[0]->m_id;
		ImGui::BeginChild("track_tabs", ImVec2(0, 46), true);
		for (size_t i = 0; i < list.size(); i++)
		{
			S_Tracked* item = list[i];
			std::string label = item->m_last.m_name.empty() ? item->m_id : item->m_last.m_name;
			label += " (" + FormatU64(item->m_logs.size()) + ")";
			bool active = m_log_tab == item->m_id;
			if (i)
				ImGui::SameLine();
			if (C_Theme::FadedButton(("##u" + item->m_id).c_str(), label.c_str(), active))
			{
				m_log_tab = item->m_id;
				m_track_saved.clear();
			}
		}
		ImGui::EndChild();

		S_Tracked* current = m_store.Tracker()->Find(m_log_tab);
		if (!current && !list.empty())
			current = list[0];
		if (!current)
			return;
		ImGui::BeginChild("track_view", ImVec2(0, 300), true);
		ImGui::Text("%s", current->m_last.m_name.empty() ? current->m_id.c_str() : (current->m_last.m_name + "  " + current->m_id).c_str());
		if (!current->m_last.m_global.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("aka %s", current->m_last.m_global.c_str());
		}
		ImGui::TextDisabled("Status: %s", current->m_last.m_status.empty() ? "-" : current->m_last.m_status.c_str());
		std::string game = current->m_last.GameText();
		ImGui::TextDisabled("Game: %s", game.empty() ? "-" : game.c_str());
		if (!current->m_last.m_bio.empty())
			ImGui::TextWrapped("Bio: %s", current->m_last.m_bio.c_str());
		if (ImGui::CollapsingHeader(("Avatars (" + FormatU64(current->m_avatars.size()) + ")##av" + current->m_id).c_str()))
		{
			if (current->m_avatars.empty())
				ImGui::TextDisabled("Empty yet.");
			for (int i = (int)current->m_avatars.size() - 1; i >= 0; i--)
			{
				ImGui::TextDisabled("[%s]", TimeString(current->m_avatars[i].m_stamp).c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(("Open##av" + current->m_id + FormatU64(i)).c_str()))
					ShellExecuteA(nullptr, "open", current->m_avatars[i].m_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
				ImGui::SameLine();
				if (ImGui::SmallButton(("Copy##av" + current->m_id + FormatU64(i)).c_str()))
					ImGui::SetClipboardText(current->m_avatars[i].m_url.c_str());
			}
		}
		if (ImGui::CollapsingHeader(("Banners (" + FormatU64(current->m_banners.size()) + ")##bn" + current->m_id).c_str()))
		{
			if (current->m_banners.empty())
				ImGui::TextDisabled("Empty yet.");
			for (int i = (int)current->m_banners.size() - 1; i >= 0; i--)
			{
				ImGui::TextDisabled("[%s]", TimeString(current->m_banners[i].m_stamp).c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(("Open##bn" + current->m_id + FormatU64(i)).c_str()))
					ShellExecuteA(nullptr, "open", current->m_banners[i].m_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
				ImGui::SameLine();
				if (ImGui::SmallButton(("Copy##bn" + current->m_id + FormatU64(i)).c_str()))
					ImGui::SetClipboardText(current->m_banners[i].m_url.c_str());
			}
		}
		ImGui::Separator();
		bool watch = current->m_watching;
		if (C_Theme::Check(("Watching##" + current->m_id).c_str(), &watch))
			m_store.Tracker()->SetWatching(current->m_id, watch);
		ImGui::SameLine();
		if (ImGui::SmallButton(("Remove##" + current->m_id).c_str()))
		{
			m_store.Tracker()->Remove(current->m_id);
			m_log_tab.clear();
			m_track_saved.clear();
			m_store.Save();
			ImGui::EndChild();
			return;
		}
		ImGui::SameLine();
		if (ImGui::SmallButton(("Export##" + current->m_id).c_str()))
			ExportTrackLog(current->m_id);
		ImGui::SameLine();
		ImGui::TextDisabled("checked %s", TimeString(current->m_checked).c_str());
		if (!m_track_saved.empty())
			ImGui::TextDisabled("%s", m_track_saved.c_str());
		ImGui::Separator();
		ImGui::BeginChild("logs", ImVec2(0, 0), false);
		for (int i = (int)current->m_logs.size() - 1; i >= 0; i--)
		{
			const S_TrackLog& log = current->m_logs[i];
			ImVec4 color = ImVec4(0.93f, 0.93f, 0.94f, 1.0f);
			if (log.m_kind == "rpc")
				color = ImVec4(0.45f, 0.85f, 0.55f, 1.0f);
			else if (log.m_kind == "name" || log.m_kind == "global")
				color = ImVec4(1.0f, 0.8f, 0.4f, 1.0f);
			else if (log.m_kind == "avatar" || log.m_kind == "banner")
				color = ImVec4(0.55f, 0.75f, 1.0f, 1.0f);
			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.55f, 1), "[%s]", TimeString(log.m_stamp).c_str());
			ImGui::SameLine();
			ImGui::TextColored(color, "%s", log.m_text.c_str());
		}
		if (current->m_logs.empty())
			ImGui::TextDisabled("No changes yet.");
		ImGui::EndChild();
		ImGui::EndChild();
	}

	void C_App::DrawSender()
	{
		C_Theme::PageTitle("Sender", "messages, polls, templates to picked channels");
		ImGui::BeginChild("send_box", ImVec2(0, 380), true);
		C_Theme::SectionHeader("Message");
		ImGui::InputTextMultiline("##msg", m_message_edit, sizeof(m_message_edit), ImVec2(-1, 60));
		ImGui::PushItemWidth(-110);
		bool submit_path = ImGui::InputTextWithHint("##file", "Path by hand, Enter to add", m_file_edit, sizeof(m_file_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button("Add file", ImVec2(100, 0)))
			PickFilesViaDialog();
		if (submit_path)
		{
			std::string path = Trimmed(m_file_edit);
			if (!path.empty() && m_files.size() < 10)
			{
				if ((path.size() >= 2 && path.front() == '"' && path.back() == '"') || (path.size() >= 2 && path.front() == '\'' && path.back() == '\''))
					path = path.substr(1, path.size() - 2);
				m_files.push_back(path);
				memset(m_file_edit, 0, sizeof(m_file_edit));
			}
		}
		for (size_t i = 0; i < m_files.size(); i++)
		{
			ImGui::TextDisabled("%llu. %s", (unsigned long long)(i + 1), m_files[i].c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton(("x##f" + FormatU64(i)).c_str()))
			{
				m_files.erase(m_files.begin() + i);
				break;
			}
		}
		if (m_files.empty())
			ImGui::TextDisabled("No files. Text, pics and videos supported, up to 10.");
		auto sender_accounts = m_store.Accounts();
		ImGui::TextDisabled("Send as:");
		ImGui::SameLine();
		auto picked_accounts = m_store.SenderAccounts();
		for (size_t i = 0; i < sender_accounts.size(); i++)
		{
			bool on = picked_accounts.empty() ? sender_accounts[i].m_id == m_store.MeId() : false;
			if (!picked_accounts.empty())
			{
				for (size_t k = 0; k < picked_accounts.size(); k++)
				{
					if (picked_accounts[k] == sender_accounts[i].m_id)
					{
						on = true;
						break;
					}
				}
			}
			if (i)
				ImGui::SameLine();
			if (C_Theme::Check((sender_accounts[i].m_name + "##sa" + sender_accounts[i].m_id).c_str(), &on))
			{
				std::vector<std::string> next = picked_accounts;
				if (on)
					next.push_back(sender_accounts[i].m_id);
				else
				{
					for (size_t k = 0; k < next.size(); k++)
					{
						if (next[k] == sender_accounts[i].m_id)
						{
							next.erase(next.begin() + k);
							break;
						}
					}
				}
				m_store.SetSenderAccounts(next);
				m_store_dirty = true;
			}
		}
		if (sender_accounts.empty())
			ImGui::TextDisabled("no accounts");
		ImGui::PushItemWidth(280);
		ImGui::InputTextWithHint("##sendtoken", "Add token for send", m_send_token, sizeof(m_send_token), ImGuiInputTextFlags_Password);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Add token"))
		{
			m_send_token_error.clear();
			std::string token = Trimmed(m_send_token);
			if (token.empty())
				m_send_token_error = "Empty token";
			else
			{
				C_DiscordClient check;
				check.SetToken(token);
				std::string name;
				std::string id;
				if (!check.CheckToken(name, id))
					m_send_token_error = "Bad token";
				else
				{
					m_store.AddOrUpdateAccount(id, name, token);
					std::vector<std::string> next = m_store.SenderAccounts();
					if (next.empty())
						next.push_back(m_store.MeId());
					bool known = false;
					for (size_t k = 0; k < next.size(); k++)
					{
						if (next[k] == id)
						{
							known = true;
							break;
						}
					}
					if (!known)
						next.push_back(id);
					m_store.SetSenderAccounts(next);
					m_store.Save();
					memset(m_send_token, 0, sizeof(m_send_token));
				}
			}
		}
		if (!m_send_token_error.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_send_token_error.c_str());
		}
		bool spam_on = m_spam_mode;
		if (C_Theme::Check("Spam", &spam_on))
		{
			m_spam_mode = spam_on;
			m_store.SetSpam(spam_on, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
			m_store_dirty = true;
		}
		if (m_spam_mode)
		{
			ImGui::SameLine();
			ImGui::PushItemWidth(90);
			if (C_Theme::SliderInt("Times", &m_spam_count, 2, 50))
			{
				m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
				m_store_dirty = true;
			}
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::PushItemWidth(130);
			if (C_Theme::SliderInt("Delay ms", &m_spam_delay, 50, 10000))
			{
				m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
				m_store_dirty = true;
			}
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::PushItemWidth(90);
			if (C_Theme::SliderInt("Threads", &m_spam_threads, 1, 4))
			{
				m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
				m_store_dirty = true;
			}
			ImGui::PopItemWidth();
			ImGui::SameLine();
			bool numbers = m_spam_numbers;
			if (C_Theme::Check("Numbers", &numbers))
			{
				m_spam_numbers = numbers;
				m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
				m_store_dirty = true;
			}
		}
		C_Theme::Check("TTS", &m_send_tts);
		ImGui::SameLine();
		C_Theme::Help("voice readout on receivers");
		ImGui::PushItemWidth(160);
		const char* send_fx_names[TextFx::FxCount] = { "Text fx: none", "Text fx: ghost", "Text fx: bold", "Text fx: italic", "Text fx: mono", "Text fx: small caps", "Text fx: strikethrough", "Text fx: underline", "Text fx: zalgo", "Text fx: bold italic", "Text fx: wide", "Text fx: bubble", "Text fx: flipped", "Text fx: spoiler" };
		ImGui::Combo("##sendfx", &m_send_fx, send_fx_names, TextFx::Count());
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(110);
		C_Theme::SliderInt("Zalgo##sendz", &m_send_zalgo, 1, 10);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Apply fx##send") && m_send_fx != 0)
		{
			std::string fx = TextFx::Apply(m_send_fx, m_message_edit, m_send_zalgo);
			strncpy_s(m_message_edit, fx.c_str(), sizeof(m_message_edit) - 1);
		}
		ImGui::SameLine();
		C_Theme::Help("transforms the message text in place");
		size_t picked = m_store.Spammer()->PickedCount();
		std::string send_label = "Send to " + FormatU64(picked);
		if (m_spam_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button(send_label.c_str(), ImVec2(180, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			C_Theme::Spinner("##sendspin", 18, 2.5f);
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d delay %dms", m_spam_done.load(), m_spam_total.load(), m_spam_delay_now.load());
			ImGui::SameLine();
			if (ImGui::SmallButton("Stop"))
				m_store.Spammer()->Cancel();
		}
		else
		{
			if (C_Theme::PrimaryButton(send_label.c_str(), ImVec2(180, 0)))
				SendSpam();
			ImGui::SameLine();
			if (ImGui::SmallButton("Clear picks"))
				m_store.Spammer()->ClearPicks();
		}
		if (m_sdel_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Deleting mine...", ImVec2(180, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d", m_sdel_done.load(), m_sdel_total.load());
		}
		else
		{
			ImGui::PushItemWidth(110);
			if (C_Theme::SliderInt("My last", &m_sender_del_count, 1, 50))
			{
				m_store.SetSenderDelCount(m_sender_del_count);
				m_store_dirty = true;
			}
			ImGui::PopItemWidth();
			ImGui::SameLine();
			if (ImGui::Button("Delete mine in picked", ImVec2(180, 0)))
				DeleteSenderMine();
		}
		if (m_undel_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Deleting last...", ImVec2(180, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d", m_undel_done.load(), m_undel_total.load());
		}
		else
		{
			size_t batch = m_store.Spammer()->LastBatchCount();
			if (ImGui::Button(("Delete last (" + FormatU64(batch) + ")").c_str(), ImVec2(180, 0)))
				DeleteLastBatch();
		}
		if (!m_spam_error.empty())
			ImGui::TextDisabled("%s", m_spam_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("poll_box", ImVec2(0, 300), true);
		C_Theme::SectionHeader("Poll");
		ImGui::PushItemWidth(-1);
		ImGui::InputTextWithHint("##polltext", "Optional text above poll", m_poll_text, sizeof(m_poll_text));
		ImGui::InputTextWithHint("##pollq", "Question", m_poll_q, sizeof(m_poll_q));
		ImGui::PopItemWidth();
		for (int i = 0; i < m_poll_n && i < 10; i++)
		{
			ImGui::PushItemWidth(220);
			ImGui::InputTextWithHint(("Answer " + FormatI32(i + 1) + "##pa").c_str(), ("Answer " + FormatI32(i + 1)).c_str(), m_poll_a[i], sizeof(m_poll_a[i]));
			ImGui::PopItemWidth();
			if (i % 2 == 0)
				ImGui::SameLine();
		}
		if (m_poll_n < 10)
		{
			if (ImGui::SmallButton("+##polladd"))
				m_poll_n++;
			ImGui::SameLine();
		}
		if (m_poll_n > 2)
		{
			if (ImGui::SmallButton("-##polldel"))
			{
				memset(m_poll_a[m_poll_n - 1], 0, sizeof(m_poll_a[m_poll_n - 1]));
				m_poll_n--;
			}
			ImGui::SameLine();
		}
		ImGui::TextDisabled("%d / 10", m_poll_n);
		ImGui::PushItemWidth(110);
		C_Theme::SliderInt("Hours", &m_poll_hours, 1, 768);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		C_Theme::Check("Multi", &m_poll_multi);
		ImGui::SameLine();
		if (m_poll_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Sending poll...", ImVec2(160, 0));
			ImGui::EndDisabled();
		}
		else
		{
			if (C_Theme::PrimaryButton("Send poll to picked", ImVec2(160, 0)))
				SendPoll();
		}
		if (!m_poll_error.empty())
			ImGui::TextDisabled("%s", m_poll_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("templates", ImVec2(0, 170), true);
		C_Theme::SectionHeader("Templates");
		ImGui::PushItemWidth(160);
		ImGui::InputTextWithHint("##tplname", "Name, empty for auto", m_tpl_name, sizeof(m_tpl_name));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Save current text"))
		{
			m_tpl_error.clear();
			if (Trimmed(m_message_edit).empty())
				m_tpl_error = "Empty text";
			else
			{
				std::string name = Trimmed(m_tpl_name);
				if (name.empty())
				{
					auto existing = m_store.Templates();
					for (int n = 1; n < 1000; n++)
					{
						std::string candidate = "Template " + FormatI32(n);
						bool taken = false;
						for (size_t k = 0; k < existing.size(); k++)
						{
							if (existing[k].m_name == candidate)
							{
								taken = true;
								break;
							}
						}
						if (!taken)
						{
							name = candidate;
							break;
						}
					}
				}
				if (m_store.AddTemplate(name, m_message_edit))
				{
					memset(m_tpl_name, 0, sizeof(m_tpl_name));
					m_store_dirty = true;
				}
				else
					m_tpl_error = "Bad name or duplicate";
			}
		}
		if (!m_tpl_error.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_tpl_error.c_str());
		}
		auto templates = m_store.Templates();
		if (templates.empty())
			ImGui::TextDisabled("Empty. Name it and save current text.");
		for (size_t i = 0; i < templates.size(); i++)
		{
			if (ImGui::SmallButton(("Send##tpl" + FormatU64(i)).c_str()))
				SendSpamWith(templates[i].m_text);
			ImGui::SameLine();
			ImGui::Text("%s", templates[i].m_name.c_str());
			ImGui::SameLine();
			std::string short_text = Utf8Cut(templates[i].m_text, 60);
			for (size_t c = 0; c < short_text.size(); c++)
			{
				if (short_text[c] == '\n')
					short_text[c] = ' ';
			}
			ImGui::TextDisabled("%s", short_text.c_str());
			ImGui::SameLine(ImGui::GetWindowWidth() - 40);
			if (ImGui::SmallButton(("x##tpl" + FormatU64(i)).c_str()))
			{
				m_store.RemoveTemplate(i);
				m_store_dirty = true;
				break;
			}
		}
		ImGui::EndChild();

		{
			C_Responder* responder = m_store.Responder();
			responder->SetSnapshot(FlatChannels());
			responder->SetMyId(m_store.MeId());
			responder->SetIdentity(m_store.MeName());
			{
				std::vector<S_ResponderAccount> push;
				auto picked = m_store.ResponderAccounts();
				auto accounts = m_store.Accounts();
				for (size_t i = 0; i < picked.size(); i++)
				{
					for (size_t k = 0; k < accounts.size(); k++)
					{
						if (accounts[k].m_id == picked[i])
						{
							S_ResponderAccount item;
							item.m_id = accounts[k].m_id;
							item.m_name = accounts[k].m_name;
							item.m_client.SetToken(accounts[k].m_token);
							push.push_back(item);
							break;
						}
					}
				}
				responder->SetAccounts(push);
			}
			bool open = ImGui::CollapsingHeader("LLM Auto responder", (m_rsp_open ? ImGuiTreeNodeFlags_DefaultOpen : 0) | ImGuiTreeNodeFlags_AllowOverlap);
			if (open != m_rsp_open)
			{
				m_rsp_open = open;
				m_store.SetResponderOpen(open);
				m_store_dirty = true;
			}
			if (open)
			{
				ImGui::BeginChild("rsp_top", ImVec2(0, 62), true);
				C_Theme::Help("Answers when someone replies to our messages or mentions us, powered by LLM");
				bool running = responder->Running();
				if (C_Theme::FadedButton("##rsprun", running ? "Stop" : "Start", running, 90))
				{
					if (running)
						responder->Stop();
					else if (m_store.Logged())
						responder->Start();
					else
						m_rsp_test = "Login first";
				}
				ImGui::SameLine();
				if (ImGui::SmallButton("Check now"))
				{
					if (!m_rsp_busy)
					{
						m_rsp_busy = true;
						C_Responder* tool = m_store.Responder();
						SpawnBackground([this, tool]() {
							tool->PollOnce();
							m_rsp_busy = false;
						});
					}
				}
				if (m_rsp_busy)
				{
					ImGui::SameLine();
					C_Theme::Spinner("##rspspin", 16, 2.5f);
				}
				ImGui::SameLine();
				ImGui::PushItemWidth(110);
				if (C_Theme::SliderInt("Every, sec", &m_rsp_interval, 2, 120))
				{
					responder->SetInterval(m_rsp_interval);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::PushItemWidth(110);
				if (C_Theme::SliderInt("Cooldown s", &m_rsp_cooldown, 0, 120))
				{
					responder->SetCooldown(m_rsp_cooldown);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::PushItemWidth(110);
				if (C_Theme::SliderInt("Delay max s", &m_rsp_delay, 0, 15))
				{
					responder->SetDelay(m_rsp_delay);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				bool rsp_smart = responder->ReadDelay();
				if (C_Theme::Check("Smart##rspsmart", &rsp_smart))
				{
					responder->SetReadDelay(rsp_smart);
					m_store_dirty = true;
				}
				ImGui::EndChild();

				ImGui::BeginChild("rsp_llm", ImVec2(0, 310), true);
				auto providers = responder->Llm().Providers();
				std::vector<std::string> provider_labels;
				std::vector<const char*> provider_items;
				for (size_t i = 0; i < providers.size(); i++)
					provider_labels.push_back(providers[i].m_name + " (" + FormatU64(providers[i].m_models.size()) + ")##rspprov" + FormatU64(i));
				for (size_t i = 0; i < provider_labels.size(); i++)
					provider_items.push_back(provider_labels[i].c_str());
				if (m_rsp_provider < 0 || (size_t)m_rsp_provider >= providers.size())
					m_rsp_provider = 0;
				auto use_provider = [this, responder](int index) {
					if (index < 0)
						return;
					responder->Llm().SetActiveProvider((size_t)index);
					SyncRspProvider();
					m_rsp_test.clear();
					m_rsp_found.clear();
					m_rsp_fetch_error.clear();
					m_store_dirty = true;
				};
				ImGui::Text("Provider");
				ImGui::SameLine();
				ImGui::PushItemWidth(250);
				if (ImGui::Combo("##rspprovider", &m_rsp_provider, provider_items.data(), (int)provider_items.size()))
					use_provider(m_rsp_provider);
				ImGui::PopItemWidth();
				ImGui::SameLine();
				if (ImGui::SmallButton("+ New##rspprovadd"))
					use_provider(responder->Llm().AddProvider(""));
				ImGui::SameLine();
				if (ImGui::SmallButton("Copy##rspprovcopy"))
					use_provider(responder->Llm().DuplicateProvider((size_t)m_rsp_provider));
				ImGui::SameLine();
				bool can_del_provider = providers.size() > 1;
				if (!can_del_provider)
					ImGui::BeginDisabled();
				if (ImGui::SmallButton("Delete##rspprovdel"))
				{
					responder->Llm().RemoveProvider((size_t)m_rsp_provider);
					use_provider(responder->Llm().ActiveProvider());
				}
				if (!can_del_provider)
					ImGui::EndDisabled();
				ImGui::PushItemWidth(180);
				if (ImGui::InputTextWithHint("##rspname", "Provider name", m_rsp_provider_name, sizeof(m_rsp_provider_name)))
				{
					responder->Llm().RenameProvider((size_t)m_rsp_provider, m_rsp_provider_name);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::TextDisabled("Base URL");
				ImGui::SameLine();
				ImGui::PushItemWidth(-110);
				if (ImGui::InputTextWithHint("##rspbase", "https://inference.dahl.global/v1", m_rsp_base, sizeof(m_rsp_base)))
				{
					responder->Llm().SetBase(m_rsp_base);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::PushItemWidth(320);
				const char* rsp_formats[] = { "Chat completions (/chat/completions)", "Anthropic messages (/v1/messages)" };
				if (ImGui::Combo("API format", &m_rsp_format, rsp_formats, 2))
				{
					responder->Llm().SetFormat(m_rsp_format);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::PushItemWidth(-110);
				bool rsp_key_changed = ImGui::InputTextWithHint("##rspkey", "API key", m_rsp_key, sizeof(m_rsp_key), m_rsp_show_key ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_Password);
				ImGui::PopItemWidth();
				ImGui::SameLine();
				if (ImGui::SmallButton(m_rsp_show_key ? "Hide" : "Show"))
					m_rsp_show_key = !m_rsp_show_key;
				if (rsp_key_changed)
				{
					responder->Llm().SetKey(m_rsp_key);
					m_store_dirty = true;
				}
				if (m_rsp_test_busy)
				{
					ImGui::BeginDisabled();
					ImGui::SmallButton("Test");
					ImGui::EndDisabled();
					ImGui::SameLine();
					C_Theme::Spinner("##rsptestspin", 14, 2.0f);
				}
				else if (ImGui::SmallButton("Test"))
				{
					m_rsp_test_busy = true;
					m_rsp_test.clear();
					C_Llm* llm = &responder->Llm();
					std::thread([this, llm]() {
						std::string status;
						llm->Test(status);
						m_rsp_test = status;
						m_rsp_test_busy = false;
					}).detach();
				}
				if (!m_rsp_test.empty())
				{
					ImGui::SameLine();
					bool good = m_rsp_test.rfind("OK ", 0) == 0;
					ImGui::TextColored(good ? ImVec4(0.45f, 0.85f, 0.55f, 1.0f) : ImVec4(1, 0.45f, 0.45f, 1), "%s", m_rsp_test.c_str());
				}
				ImGui::Separator();
				ImGui::Text("Models");
				ImGui::SameLine();
				C_Theme::Help("Replies rotate through enabled models of the selected provider");
				ImGui::BeginChild("rsp_models", ImVec2(0, 74), true);
				auto models = responder->Llm().Models();
				for (size_t i = 0; i < models.size(); i++)
				{
					if (ImGui::SmallButton(("x##rspmdel" + FormatU64(i)).c_str()))
					{
						responder->Llm().RemoveModel(i);
						m_store_dirty = true;
						break;
					}
					ImGui::SameLine();
					ImGui::TextDisabled("%s", models[i].m_name.c_str());
					ImGui::SameLine(ImGui::GetWindowWidth() - 40);
					bool model_on = models[i].m_on;
					if (C_Theme::Check(("##rspon" + FormatU64(i)).c_str(), &model_on))
					{
						responder->Llm().SetModelOn(i, model_on);
						m_store_dirty = true;
					}
				}
				if (models.empty())
					ImGui::TextDisabled("No models yet. Add one below or fetch the list.");
				ImGui::EndChild();
				ImGui::PushItemWidth(-240);
				bool rsp_model_submit = ImGui::InputTextWithHint("##rspmodel", "Model name or id, Enter to add", m_rsp_model, sizeof(m_rsp_model), ImGuiInputTextFlags_EnterReturnsTrue);
				ImGui::PopItemWidth();
				ImGui::SameLine();
				bool rsp_model_add = ImGui::SmallButton("Add model");
				if ((rsp_model_submit || rsp_model_add) && !Trimmed(m_rsp_model).empty())
				{
					if (responder->Llm().AddModel(m_rsp_model) >= 0)
					{
						memset(m_rsp_model, 0, sizeof(m_rsp_model));
						m_store_dirty = true;
					}
				}
				ImGui::SameLine();
				if (m_rsp_fetch_busy)
				{
					ImGui::BeginDisabled();
					ImGui::SmallButton("Fetch list");
					ImGui::EndDisabled();
					ImGui::SameLine();
					C_Theme::Spinner("##rspfetchspin", 14, 2.0f);
				}
				else if (ImGui::SmallButton("Fetch list"))
				{
					m_rsp_fetch_busy = true;
					m_rsp_fetch_error.clear();
					m_rsp_found.clear();
					C_Llm* llm = &responder->Llm();
					std::thread([this, llm]() {
						std::vector<std::string> found;
						std::string error;
						if (llm->FetchModels(found, error))
							m_rsp_found = found;
						else
							m_rsp_fetch_error = error;
						m_rsp_fetch_busy = false;
					}).detach();
				}
				if (!m_rsp_fetch_error.empty())
					ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_rsp_fetch_error.c_str());
				if (!m_rsp_found.empty())
				{
					ImGui::BeginChild("rsp_found", ImVec2(0, 70), true);
					ImGui::TextDisabled("Found %llu, click to add:", (unsigned long long)m_rsp_found.size());
					for (size_t i = 0; i < m_rsp_found.size(); i++)
					{
						if (ImGui::SmallButton(("+ " + m_rsp_found[i] + "##rspf" + FormatU64(i)).c_str()))
						{
							if (responder->Llm().AddModel(m_rsp_found[i]) >= 0)
								m_store_dirty = true;
							break;
						}
					}
					ImGui::EndChild();
				}
				ImGui::EndChild();

				ImGui::BeginChild("rsp_cfg", ImVec2(0, 430), true);
				ImGui::Text("Persona prompt");
				ImGui::SameLine();
				C_Theme::Help("empty = built-in casual user persona");
				ImGui::PushItemWidth(-1);
				if (ImGui::InputTextMultiline("##rspprompt", m_rsp_prompt, sizeof(m_rsp_prompt), ImVec2(-1, 46)))
				{
					responder->SetPrompt(m_rsp_prompt);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::Separator();
				bool rsp_reply = responder->ReplyMine();
				if (C_Theme::Check("Reply to mine", &rsp_reply))
				{
					responder->SetReplyMine(rsp_reply);
					m_rsp_reply_mine = rsp_reply;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_mention = responder->MentionMe();
				if (C_Theme::Check("Mention me", &rsp_mention))
				{
					responder->SetMentionMe(rsp_mention);
					m_rsp_mention_me = rsp_mention;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_typing = responder->TypingOn();
				if (C_Theme::Check("Typing dots", &rsp_typing))
				{
					responder->SetTypingOn(rsp_typing);
					m_rsp_typing = rsp_typing;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				ImGui::TextDisabled("Ctx msgs:");
				ImGui::SameLine();
				ImGui::PushItemWidth(100);
				if (C_Theme::SliderInt("##rspctx", &m_rsp_context, 4, 40))
				{
					responder->SetContext(m_rsp_context);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				bool rsp_summ = responder->SummaryOn();
				if (C_Theme::Check("Summarize##rspsum", &rsp_summ))
				{
					responder->SetSummaryOn(rsp_summ);
					m_store_dirty = true;
				}
				bool rsp_fillskip = responder->FillSkip();
				if (C_Theme::Check("Skip fillers##rspfs", &rsp_fillskip))
				{
					responder->SetFillSkip(rsp_fillskip);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				ImGui::TextDisabled("Min len:");
				ImGui::SameLine();
				ImGui::PushItemWidth(90);
				if (C_Theme::SliderInt("##rspminlen", &m_rsp_min_len, 0, 50))
				{
					responder->SetMinLen(m_rsp_min_len);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				C_Theme::Help("ok/lol/ahah with no question = no answer");
				bool rsp_english = responder->English();
				if (C_Theme::Check("English##rspe", &rsp_english))
				{
					responder->SetEnglish(rsp_english);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_aitext = responder->AiText();
				if (C_Theme::Check("AI style text##rspai", &rsp_aitext))
				{
					responder->SetAiText(rsp_aitext);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				const char* rsp_tones[] = { "Tone: normal", "Tone: aggressive", "Tone: xivivide" };
				int rsp_tone = responder->Tone();
				ImGui::PushItemWidth(130);
				if (ImGui::Combo("##rsptone", &rsp_tone, rsp_tones, 3))
				{
					responder->SetTone(rsp_tone);
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				bool rsp_emojis = responder->Emojis();
				if (C_Theme::Check("Emojis##rspem", &rsp_emojis))
				{
					responder->SetEmojis(rsp_emojis);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_lowercase = responder->Lowercase();
				if (C_Theme::Check("Lowercase##rsplc", &rsp_lowercase))
				{
					responder->SetLowercase(rsp_lowercase);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_varied = responder->Varied();
				if (C_Theme::Check("No repeat##rspnr", &rsp_varied))
				{
					responder->SetVaried(rsp_varied);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				bool rsp_mirror = responder->Mirror();
				if (C_Theme::Check("Mirror style##rspms", &rsp_mirror))
				{
					responder->SetMirror(rsp_mirror);
					m_store_dirty = true;
				}
				bool rsp_loose_tmp = responder->Loose();
				if (C_Theme::Check("Context scan##rspls", &rsp_loose_tmp))
				{
					responder->SetLoose(rsp_loose_tmp);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				C_Theme::Help("also answer plain messages aimed at us in dialogue, no tag and no reply needed, model decides by context");
				ImGui::SameLine();
				bool rsp_mem = responder->MemOn();
				if (C_Theme::Check("Memory##rspmem", &rsp_mem))
				{
					responder->SetMemOn(rsp_mem);
					m_store_dirty = true;
				}
				ImGui::SameLine();
				C_Theme::Help("remembers facts about people between days, cards grow as you talk and ride into every prompt");
				const char* rsp_filter_names[] = { "Filter: off", "Filter: blacklist", "Filter: whitelist" };
				int rsp_fm = responder->FilterMode();
				ImGui::PushItemWidth(140);
				if (ImGui::Combo("##rspfm", &rsp_fm, rsp_filter_names, 3))
				{
					responder->SetFilterMode(rsp_fm);
					m_rsp_filter_mode = rsp_fm;
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::PushItemWidth(-60);
				bool rsp_fids = ImGui::InputTextWithHint("##rspfids", "user ids for the filter, comma separated", m_rsp_filter_ids, sizeof(m_rsp_filter_ids));
				ImGui::PopItemWidth();
				ImGui::SameLine();
				C_Theme::Help("blacklist = never answer them, whitelist = only them");
				if (rsp_fids)
					responder->SetFilterIds(SplitIds(m_rsp_filter_ids));
				bool rsp_dm = responder->DmOn();
				if (C_Theme::Check("DM mode##rspdm", &rsp_dm))
				{
					responder->SetDmOn(rsp_dm);
					m_rsp_dm_on = rsp_dm;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				C_Theme::Help("answers personal messages in private chats, every message counts as addressed");
				bool rsp_judge = responder->JudgeOn();
				if (C_Theme::Check("Judge##rspjudge", &rsp_judge))
				{
					responder->SetJudgeOn(rsp_judge);
					m_rsp_judge_on = rsp_judge;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				ImGui::PushItemWidth(220);
				bool rsp_jmodel = ImGui::InputTextWithHint("##rspjmodel", "judge model (empty = rotation)", m_rsp_judge_model, sizeof(m_rsp_judge_model));
				ImGui::PopItemWidth();
				ImGui::SameLine();
				C_Theme::Help("second call reviews replies: robotic, revealing or duplicate -> rewrite");
				if (rsp_jmodel)
					responder->SetJudgeModel(m_rsp_judge_model);
				bool rsp_vision = responder->VisionOn();
				if (C_Theme::Check("Vision##rspvis", &rsp_vision))
				{
					responder->SetVisionOn(rsp_vision);
					m_rsp_vision_on = rsp_vision;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				const char* rsp_fx_names[TextFx::FxCount] = { "Text fx: none", "Text fx: ghost", "Text fx: bold", "Text fx: italic", "Text fx: mono", "Text fx: small caps", "Text fx: strikethrough", "Text fx: underline", "Text fx: zalgo", "Text fx: bold italic", "Text fx: wide", "Text fx: bubble", "Text fx: flipped", "Text fx: spoiler" };
				int rsp_fxv = responder->Fx();
				ImGui::PushItemWidth(160);
				if (ImGui::Combo("##rspfx", &rsp_fxv, rsp_fx_names, TextFx::Count()))
				{
					responder->SetFx(rsp_fxv);
					m_rsp_fx = rsp_fxv;
					m_store_dirty = true;
				}
				ImGui::PopItemWidth();
				ImGui::SameLine();
				bool rsp_voice = responder->VoiceReply();
				if (C_Theme::Check("Voice reply##rspvr", &rsp_voice))
				{
					responder->SetVoiceReply(rsp_voice);
					m_rsp_voice_reply = rsp_voice;
					m_store_dirty = true;
				}
				ImGui::SameLine();
				C_Theme::Help("vision reads attached images, text fx transforms replies (ghost sends invisible), voice reply speaks TTS after text");
				ImGui::PushItemWidth(220);
				bool rsp_kw_submit = ImGui::InputTextWithHint("##rspkw", "Keyword filter, Enter to add (empty = answer all)", m_rsp_keyword, sizeof(m_rsp_keyword), ImGuiInputTextFlags_EnterReturnsTrue);
				ImGui::PopItemWidth();
				if (rsp_kw_submit && !Trimmed(m_rsp_keyword).empty())
				{
					std::vector<std::string> kws = responder->Keywords();
					kws.push_back(Trimmed(m_rsp_keyword));
					responder->SetKeywords(kws);
					memset(m_rsp_keyword, 0, sizeof(m_rsp_keyword));
					m_store_dirty = true;
				}
				auto rsp_keywords = responder->Keywords();
				for (size_t i = 0; i < rsp_keywords.size(); i++)
				{
					if (i)
						ImGui::SameLine();
					if (ImGui::SmallButton((rsp_keywords[i] + "##rspkw" + FormatU64(i)).c_str()))
					{
						std::vector<std::string> kws = responder->Keywords();
						kws.erase(kws.begin() + i);
						responder->SetKeywords(kws);
						m_store_dirty = true;
						break;
					}
				}
				if (!rsp_keywords.empty())
					ImGui::TextDisabled("Only messages with these keywords get answers. Click keyword to remove.");
				ImGui::Separator();
				ImGui::TextDisabled("Reply as:");
				ImGui::SameLine();
				auto rsp_picked = m_store.ResponderAccounts();
				auto rsp_accounts = m_store.Accounts();
				for (size_t i = 0; i < rsp_accounts.size(); i++)
				{
					bool on = false;
					for (size_t k = 0; k < rsp_picked.size(); k++)
					{
						if (rsp_picked[k] == rsp_accounts[i].m_id)
						{
							on = true;
							break;
						}
					}
					if (i)
						ImGui::SameLine();
					if (C_Theme::Check((rsp_accounts[i].m_name + "##rra" + rsp_accounts[i].m_id).c_str(), &on))
					{
						std::vector<std::string> next = rsp_picked;
						if (on)
							next.push_back(rsp_accounts[i].m_id);
						else
						{
							for (size_t k = 0; k < next.size(); k++)
							{
								if (next[k] == rsp_accounts[i].m_id)
								{
									next.erase(next.begin() + k);
									break;
								}
							}
						}
						m_store.SetResponderAccounts(next);
						m_store_dirty = true;
					}
				}
				if (rsp_accounts.empty())
					ImGui::TextDisabled("no accounts");
				else if (rsp_picked.empty())
					ImGui::TextDisabled("Replies go from main account when nobody picked.");
				ImGui::EndChild();

				ImGui::BeginChild("rsp_watch", ImVec2(0, 96), true);
				ImGui::TextDisabled("Watch in channels (Sender channels must be loaded):");
				auto rsp_channels = FlatChannels();
				int rsp_shown = 0;
				for (size_t i = 0; i < rsp_channels.size() && rsp_shown < 60; i++)
				{
					bool watched = responder->IsWatched(rsp_channels[i].m_id);
					std::string label = "#" + rsp_channels[i].m_name + "##rw" + rsp_channels[i].m_id;
					if (C_Theme::Check(label.c_str(), &watched))
					{
						responder->SetWatch(rsp_channels[i].m_id, watched);
						m_store_dirty = true;
					}
					if ((rsp_shown + 1) % 3 != 0)
						ImGui::SameLine();
					rsp_shown++;
				}
				if (rsp_channels.empty())
					ImGui::TextDisabled("Empty. Load channels in Sender first.");
				else
					ImGui::TextDisabled("Watched: %llu.", (unsigned long long)responder->WatchCount());
				ImGui::EndChild();

				ImGui::BeginChild("rsp_log", ImVec2(0, 150), true);
				ImGui::TextDisabled("Log:");
				ImGui::SameLine();
				if (ImGui::SmallButton("Clear##rsplog"))
					responder->ClearLogs();
				ImGui::BeginChild("rsp_log_view", ImVec2(0, 0), false);
				auto rsp_logs = responder->Logs();
				for (int i = (int)rsp_logs.size() - 1; i >= 0; i--)
				{
					const S_ResponderLog& log = rsp_logs[i];
					ImVec4 color = ImVec4(0.93f, 0.93f, 0.94f, 1.0f);
					if (log.m_kind == "reply")
						color = ImVec4(0.45f, 0.85f, 0.55f, 1.0f);
					else if (log.m_kind == "error")
						color = ImVec4(1.0f, 0.45f, 0.45f, 1.0f);
					else if (log.m_kind == "skip")
						color = ImVec4(0.62f, 0.62f, 0.68f, 1.0f);
					ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.55f, 1), "[%s]", TimeString(log.m_stamp).c_str());
					ImGui::SameLine();
					ImGui::TextColored(color, "%s", ShortEmojiMarks(Utf8Cut(log.m_text, 160)).c_str());
				}
				if (rsp_logs.empty())
					ImGui::TextDisabled("Nothing yet. Start, pick channels and wait for replies.");
				ImGui::EndChild();
				ImGui::EndChild();
			}
		}

		ImGui::BeginChild("send_list", ImVec2(0, 300), true);
		C_Theme::SectionHeader("Servers and channels");
		ImGui::SameLine();
		if (ImGui::SmallButton("Reload servers"))
			RefreshSender();
		ImGui::SameLine();
		if (m_sender_loading_all)
		{
			ImGui::BeginDisabled();
			ImGui::SmallButton("Loading...");
			ImGui::EndDisabled();
		}
		else
		{
			if (ImGui::SmallButton("Load all channels"))
				RefreshAllSenderChannels();
		}
		auto& entries = m_store.Spammer()->Entries();
		if (entries.empty())
		{
			ImGui::TextDisabled("Login and press Reload servers.");
			ImGui::EndChild();
			return;
		}
		for (size_t i = 0; i < entries.size(); i++)
		{
			S_GuildEntry& entry = entries[i];
			std::string star = entry.m_favorite ? "[*] " : "[ ] ";
			std::string title = star + entry.m_guild.m_name;
			bool open = ImGui::CollapsingHeader((title + "##g" + entry.m_guild.m_id).c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
			ImGui::SameLine(ImGui::GetWindowWidth() - 90);
			bool fav = entry.m_favorite;
			if (ImGui::SmallButton(((fav ? "Unfav##" : "Fav##") + entry.m_guild.m_id).c_str()))
			{
				m_store.Spammer()->SetFavorite(entry.m_guild.m_id, !fav);
				m_store.Save();
				break;
			}
			if (!open)
				continue;
			ImGui::Indent(8);
			if (!entry.m_error.empty())
				ImGui::TextDisabled("%s", entry.m_error.c_str());
			if (!entry.m_last_send.empty())
				ImGui::TextDisabled("last: %s", entry.m_last_send.c_str());
			if (!entry.m_loaded)
			{
				if (ImGui::SmallButton(("Load channels##" + entry.m_guild.m_id).c_str()))
					RefreshSenderChannels(i);
			}
			else
			{
				for (size_t k = 0; k < entry.m_channels.size(); k++)
				{
					bool picked = k < entry.m_picked.size() ? entry.m_picked[k] : false;
					std::string label = "#" + entry.m_channels[k].m_name + " (" + C_DiscordClient::KindLabel(entry.m_channels[k].m_kind) + ")##" + entry.m_channels[k].m_id;
					if (C_Theme::Check(label.c_str(), &picked))
					{
						entry.m_picked[k] = picked;
						m_store_dirty = true;
					}
				}
				if (entry.m_channels.empty())
					ImGui::TextDisabled("No text channels, threads included.");
			}
			ImGui::Unindent(8);
		}
		ImGui::EndChild();
	}

	static void PushCleanState(C_Store& store, const std::string& guild, const std::string& channel, int hours, int limit, const std::string& text, bool only)
	{
		store.SetCleanerState(guild, channel, hours, limit, text, only);
	}

	void C_App::DrawCleaner()
	{
		C_Theme::PageTitle("Cleaner", "find and wipe your messages by filters");
		auto& entries = m_store.Spammer()->Entries();
		if (m_clean_resolve && (!entries.empty() || m_clean_guild_id == "dm"))
		{
			m_clean_guild_index = 0;
			for (size_t i = 0; i < entries.size(); i++)
			{
				if (entries[i].m_guild.m_id == m_clean_guild_id)
				{
					m_clean_guild_index = (int)i + 1;
					break;
				}
			}
			if (m_clean_guild_index == 0 && m_clean_guild_id == "dm" && !entries.empty())
				m_clean_guild_index = (int)entries.size() + 1;
			std::vector<S_Channel> resolved = CleanerChannels();
			m_clean_channel_index = 0;
			for (size_t i = 0; i < resolved.size(); i++)
			{
				if (resolved[i].m_id == m_clean_channel_id)
				{
					m_clean_channel_index = (int)i + 1;
					break;
				}
			}
			m_clean_resolve = false;
		}
		std::vector<S_Channel> channels = CleanerChannels();
		const char* hours_labels[] = { "Any time", "Last hour", "Last 6 hours", "Last day", "Last week", "Last month" };
		int hours_values[] = { 0, 1, 6, 24, 168, 720 };
		ImGui::BeginChild("clean_filter", ImVec2(0, 180), true);
		C_Theme::SectionHeader("Cleaner");
		C_Theme::Help("Own server and channel picks, independent from Sender");
		std::vector<const char*> guild_names;
		guild_names.push_back("All servers");
		std::vector<std::string> guild_keep;
		for (size_t i = 0; i < entries.size(); i++)
			guild_keep.push_back(entries[i].m_guild.m_name);
		for (size_t i = 0; i < guild_keep.size(); i++)
			guild_names.push_back(guild_keep[i].c_str());
		guild_names.push_back("DMs");
		if (m_clean_guild_index >= (int)guild_names.size())
			m_clean_guild_index = 0;
		ImGui::PushItemWidth(200);
		if (ImGui::Combo("Server", &m_clean_guild_index, guild_names.data(), (int)guild_names.size()))
		{
			m_clean_channel_index = 0;
			std::string guild = "all";
			if (m_clean_guild_index > 0)
			{
				if ((size_t)(m_clean_guild_index - 1) < entries.size())
					guild = entries[m_clean_guild_index - 1].m_guild.m_id;
				else
					guild = "dm";
			}
			m_clean_guild_id = guild;
			m_clean_channel_id = "all";
			PushCleanState(m_store, guild, "all", hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if ((size_t)m_clean_guild_index == entries.size() + 1)
		{
			if (m_dm_busy)
			{
				ImGui::BeginDisabled();
				ImGui::SmallButton("Loading...");
				ImGui::EndDisabled();
			}
			else
			{
				if (ImGui::SmallButton(m_dm_loaded ? ("DMs (" + FormatU64(m_dm_channels.size()) + ")##dmload").c_str() : "Load DMs"))
					LoadDMs();
			}
			ImGui::SameLine();
		}
		std::vector<const char*> names;
		names.push_back("All channels");
		std::vector<std::string> keep;
		for (size_t i = 0; i < channels.size(); i++)
		{
			keep.push_back("#" + channels[i].m_name + " (" + channels[i].m_id.substr(0, 6) + ")");
			names.push_back(keep.back().c_str());
		}
		if (m_clean_channel_index >= (int)names.size())
			m_clean_channel_index = 0;
		ImGui::PushItemWidth(220);
		if (ImGui::Combo("Channel", &m_clean_channel_index, names.data(), (int)names.size()))
		{
			std::string channel = m_clean_channel_index <= 0 ? "all" : channels[m_clean_channel_index - 1].m_id;
			m_clean_channel_id = channel;
			PushCleanState(m_store, m_clean_guild_id, channel, hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(150);
		if (ImGui::Combo("Age", &m_clean_hours_index, hours_labels, 6))
		{
			PushCleanState(m_store, m_clean_guild_id, m_clean_channel_id, hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(120);
		if (C_Theme::SliderInt("Limit", &m_filter.m_limit, 10, 500))
		{
			PushCleanState(m_store, m_clean_guild_id, m_clean_channel_id, hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(200);
		if (ImGui::InputTextWithHint("##ctext", "Text contains, optional", m_clean_text, sizeof(m_clean_text)))
		{
			PushCleanState(m_store, m_clean_guild_id, m_clean_channel_id, hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool only = m_filter.m_only_text;
		if (C_Theme::Check("Only with text", &only))
		{
			m_filter.m_only_text = only;
			PushCleanState(m_store, m_clean_guild_id, m_clean_channel_id, hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), only);
			m_store_dirty = true;
		}
		if (m_clean_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Scanning...", ImVec2(140, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			C_Theme::Spinner("##cleanspin", 16, 2.5f);
		}
		else
		{
			if (ImGui::Button("Scan mine", ImVec2(140, 0)))
			{
				m_filter.m_text = Trimmed(m_clean_text);
				m_filter.m_hours = hours_values[m_clean_hours_index < 0 || m_clean_hours_index >= 6 ? 0 : m_clean_hours_index];
				RefreshCleaner();
			}
		}
		ImGui::SameLine();
		if (m_clean_deleting)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Deleting...", ImVec2(140, 0));
			ImGui::EndDisabled();
		}
		else
		{
			size_t picked = m_store.Cleaner()->PickedCount();
			if (ImGui::Button(("Delete picked (" + FormatU64(picked) + ")").c_str(), ImVec2(180, 0)))
				DeleteCleaner();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("All"))
			m_store.Cleaner()->PickAll(true);
		ImGui::SameLine();
		if (ImGui::SmallButton("None"))
			m_store.Cleaner()->PickAll(false);
		if (!m_clean_error.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", m_clean_error.c_str());
		}
		ImGui::EndChild();

		ImGui::BeginChild("clean_list", ImVec2(0, 300), true);
		auto& items = m_store.Cleaner()->Items();
		if (items.empty())
		{
			ImGui::TextDisabled("Empty. Pick a server or DMs above, then Scan mine. Channels load automatically.");
			if (m_clean_busy)
			{
				ImGui::SameLine();
				C_Theme::Spinner("##cleanload", 14, 2.0f);
				ImGui::SameLine();
				ImGui::TextDisabled("scanning %d", m_clean_done.load());
			}
			ImGui::EndChild();
			return;
		}
		for (size_t i = 0; i < items.size(); i++)
		{
			S_OwnMessage& item = items[i];
			ImGui::PushID((int)i);
			C_Theme::Check("##pick", &item.m_picked);
			ImGui::SameLine();
			ImGui::TextDisabled("[%s] #%s", TimeString(item.m_message.m_stamp).c_str(), item.m_message.m_channel_name.c_str());
			ImGui::SameLine();
			std::string preview = item.m_message.m_text.empty() ? "(no text, file or embed)" : item.m_message.m_text;
			preview = Utf8Cut(ShortEmojiMarks(preview), 140);
			ImGui::TextWrapped("%s", preview.c_str());
			ImGui::PopID();
		}
		ImGui::EndChild();
	}

	void C_App::DrawAutomatic()
	{
		C_Theme::PageTitle("Automatic", "LLM responder and auto reactions");
		m_store.Auto()->SetSnapshot(FlatChannels());
		ImGui::BeginChild("auto_add", ImVec2(0, 96), true);
		C_Theme::SectionHeader("Automatic");
		C_Theme::Help("Replies and reactions on his new messages until you switch off");
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##autoid", "User id, like 123456789", m_auto_id_edit, sizeof(m_auto_id_edit));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button("Add", ImVec2(90, 0)))
		{
			m_auto_error.clear();
			std::string error;
			if (!m_store.Auto()->AddTarget(Trimmed(m_auto_id_edit), error))
				m_auto_error = error;
			else
			{
				memset(m_auto_id_edit, 0, sizeof(m_auto_id_edit));
				m_store.Save();
			}
		}
		ImGui::SameLine();
		ImGui::PushItemWidth(130);
		if (C_Theme::SliderInt("Every, sec", &m_auto_interval, 2, 120))
		{
			m_store.Auto()->SetInterval(m_auto_interval);
			m_store.Save();
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool running = m_store.Auto()->Running();
		if (C_Theme::FadedButton("##autorun", running ? "Stop" : "Start", running, 90))
		{
			if (running)
				m_store.Auto()->Stop();
			else
				m_store.Auto()->Start();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Check now"))
		{
			if (!m_auto_busy)
			{
				m_auto_busy = true;
				C_Auto* auto_tool = m_store.Auto();
				SpawnBackground([this, auto_tool]() {
					auto_tool->PollOnce();
					m_auto_busy = false;
				});
			}
		}
		if (m_auto_busy)
		{
			ImGui::SameLine();
			C_Theme::Spinner("##autospin", 16, 2.5f);
		}
		if (!m_auto_error.empty())
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_auto_error.c_str());
		ImGui::EndChild();

		auto list = m_store.Auto()->All();
		if (list.empty())
		{
			ImGui::BeginChild("auto_empty", ImVec2(0, 120), true);
			ImGui::TextDisabled("Nobody here yet. Paste an id above.");
			ImGui::EndChild();
			return;
		}
		if (m_auto_tab.empty() && !list.empty())
			m_auto_tab = list[0]->m_id;
		ImGui::BeginChild("auto_tabs", ImVec2(0, 56), true, ImGuiWindowFlags_HorizontalScrollbar);
		for (size_t i = 0; i < list.size(); i++)
		{
			S_AutoTarget* item = list[i];
			std::string label = item->m_name.empty() ? item->m_id : item->m_name;
			if (!item->m_on)
				label = "[off] " + label;
			bool active = m_auto_tab == item->m_id;
			if (i)
				ImGui::SameLine();
			if (C_Theme::FadedButton(("##a" + item->m_id).c_str(), label.c_str(), active))
				m_auto_tab = item->m_id;
		}
		ImGui::EndChild();

		S_AutoTarget* current = m_store.Auto()->Find(m_auto_tab);
		if (!current && !list.empty())
			current = list[0];
		if (!current)
			return;
		std::string self_id = current->m_id;
		ImGui::BeginChild("auto_view", ImVec2(0, 720), true);
		ImGui::Text("%s", current->m_name.empty() ? current->m_id.c_str() : (current->m_name + "  " + current->m_id).c_str());
		ImGui::SameLine();
		bool on = current->m_on;
		if (C_Theme::Check(("Enabled##" + self_id).c_str(), &on))
		{
			m_store.Auto()->SetTargetOn(self_id, on);
			m_store.Save();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton(("Remove##" + self_id).c_str()))
		{
			m_store.Auto()->RemoveTarget(self_id);
			m_auto_tab.clear();
			m_store.Save();
			ImGui::EndChild();
			return;
		}
		ImGui::Separator();
		{
			std::vector<S_AutoAccount> push;
			auto picked = m_store.AutoAccounts();
			auto accounts = m_store.Accounts();
			for (size_t i = 0; i < picked.size(); i++)
			{
				for (size_t k = 0; k < accounts.size(); k++)
				{
					if (accounts[k].m_id == picked[i])
					{
						S_AutoAccount item;
						item.m_id = accounts[k].m_id;
						item.m_name = accounts[k].m_name;
						item.m_token = accounts[k].m_token;
						push.push_back(item);
						break;
					}
				}
			}
			m_store.Auto()->SetAccounts(push);
		}
		bool reply_on = current->m_reply_on;
		if (C_Theme::Check(("Auto reply##" + self_id).c_str(), &reply_on))
		{
			m_store.Auto()->SetReplyOn(self_id, reply_on);
			m_store.Save();
		}
		auto reply_accounts = m_store.Accounts();
		if (!reply_accounts.empty())
		{
			ImGui::TextDisabled("Reply as:");
			ImGui::SameLine();
			auto picked_reply = m_store.AutoAccounts();
			for (size_t i = 0; i < reply_accounts.size(); i++)
			{
				bool on = false;
				for (size_t k = 0; k < picked_reply.size(); k++)
				{
					if (picked_reply[k] == reply_accounts[i].m_id)
					{
						on = true;
						break;
					}
				}
				if (i)
					ImGui::SameLine();
				if (C_Theme::Check((reply_accounts[i].m_name + "##ra" + reply_accounts[i].m_id).c_str(), &on))
				{
					std::vector<std::string> next = picked_reply;
					if (on)
						next.push_back(reply_accounts[i].m_id);
					else
					{
						for (size_t k = 0; k < next.size(); k++)
						{
							if (next[k] == reply_accounts[i].m_id)
							{
								next.erase(next.begin() + k);
								break;
							}
						}
					}
					m_store.SetAutoAccounts(next);
					m_store_dirty = true;
				}
			}
		}
		ImGui::PushItemWidth(280);
		ImGui::InputTextWithHint("##autotoken", "Add token for replies", m_auto_token, sizeof(m_auto_token), ImGuiInputTextFlags_Password);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Add token"))
		{
			m_auto_token_error.clear();
			std::string token = Trimmed(m_auto_token);
			if (token.empty())
				m_auto_token_error = "Empty token";
			else
			{
				C_DiscordClient check;
				check.SetToken(token);
				std::string name;
				std::string id;
				if (!check.CheckToken(name, id))
					m_auto_token_error = "Bad token";
				else
				{
					m_store.AddOrUpdateAccount(id, name, token);
					std::vector<std::string> next = m_store.AutoAccounts();
					bool known = false;
					for (size_t k = 0; k < next.size(); k++)
					{
						if (next[k] == id)
						{
							known = true;
							break;
						}
					}
					if (!known)
						next.push_back(id);
					m_store.SetAutoAccounts(next);
					m_store.Save();
					memset(m_auto_token, 0, sizeof(m_auto_token));
				}
			}
		}
		if (!m_auto_token_error.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_auto_token_error.c_str());
		}
		{
			std::string from;
			auto picked_reply = m_store.AutoAccounts();
			auto all_reply = m_store.Accounts();
			for (size_t i = 0; i < picked_reply.size(); i++)
			{
				for (size_t k = 0; k < all_reply.size(); k++)
				{
					if (all_reply[k].m_id == picked_reply[i])
					{
						if (!from.empty())
							from += ", ";
						from += all_reply[k].m_name;
						break;
					}
				}
			}
			if (from.empty())
				from = m_store.MeName() + " (main)";
			ImGui::TextDisabled("Reply from: %s", from.c_str());
		}
		ImGui::PushItemWidth(-90);
		bool submit_reply = ImGui::InputTextWithHint(("##reply" + self_id).c_str(), "Reply text, Enter to add", m_auto_reply_edit, sizeof(m_auto_reply_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool add_reply = ImGui::SmallButton(("Add##r" + self_id).c_str());
		if ((submit_reply || add_reply) && !Trimmed(m_auto_reply_edit).empty())
		{
			if (m_store.Auto()->AddReply(self_id, m_auto_reply_edit))
			{
				memset(m_auto_reply_edit, 0, sizeof(m_auto_reply_edit));
				m_store.Save();
			}
		}
		for (size_t i = 0; i < current->m_replies.size(); i++)
		{
			ImGui::TextDisabled("%llu.", (unsigned long long)(i + 1));
			ImGui::SameLine();
			ImGui::TextWrapped("%s", current->m_replies[i].c_str());
			ImGui::SameLine(ImGui::GetWindowWidth() - 90);
			if (ImGui::SmallButton(("Copy##r" + self_id + FormatU64(i)).c_str()))
				ImGui::SetClipboardText(current->m_replies[i].c_str());
			ImGui::SameLine(ImGui::GetWindowWidth() - 40);
			if (ImGui::SmallButton(("x##r" + self_id + FormatU64(i)).c_str()))
			{
				m_store.Auto()->RemoveReply(self_id, i);
				m_store.Save();
				break;
			}
		}
		if (current->m_replies.empty())
			ImGui::TextDisabled("No replies yet, they go random.");
		ImGui::PushItemWidth(220);
		bool submit_keyword = ImGui::InputTextWithHint(("##kw" + self_id).c_str(), "Keyword, Enter to add", m_auto_keyword_edit, sizeof(m_auto_keyword_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		if (submit_keyword && !Trimmed(m_auto_keyword_edit).empty())
		{
			if (m_store.Auto()->AddKeyword(self_id, m_auto_keyword_edit))
			{
				memset(m_auto_keyword_edit, 0, sizeof(m_auto_keyword_edit));
				m_store.Save();
			}
		}
		for (size_t i = 0; i < current->m_keywords.size(); i++)
		{
			if (i)
				ImGui::SameLine();
			if (ImGui::SmallButton((current->m_keywords[i] + "##kw" + self_id + FormatU64(i)).c_str()))
			{
				m_store.Auto()->RemoveKeyword(self_id, i);
				m_store.Save();
				break;
			}
		}
		if (current->m_keywords.empty())
			ImGui::TextDisabled("No keywords means reply to everything. Click keyword to remove.");
		else
			ImGui::TextDisabled("Replies only when his message has one of these. Click to remove.");
		const char* del_what[] = { "Keep", "My reply", "On keyword" };
		int seconds = current->m_delete_after;
		int what_index = seconds > 0 ? (current->m_delete_scope == 1 ? 2 : 1) : 0;
		ImGui::PushItemWidth(130);
		if (ImGui::Combo(("Delete##" + self_id).c_str(), &what_index, del_what, 3))
		{
			if (what_index == 0)
				seconds = 0;
			else
			{
				if (seconds <= 0)
					seconds = 60;
			}
			m_store.Auto()->SetDeleteAfter(self_id, seconds);
			m_store.Auto()->SetDeleteScope(self_id, what_index == 2 ? 1 : 0);
			m_store.Save();
		}
		ImGui::PopItemWidth();
		if (what_index != 0)
		{
			ImGui::SameLine();
			const char* del_labels[] = { "5 sec", "15 sec", "30 sec", "1 min", "5 min", "15 min", "1 hour" };
			int del_values[] = { 5, 15, 30, 60, 300, 900, 3600 };
			int del_index = 2;
			for (int i = 0; i < 7; i++)
			{
				if (del_values[i] == seconds)
				{
					del_index = i;
					break;
				}
			}
			ImGui::PushItemWidth(110);
			if (ImGui::Combo(("After##" + self_id).c_str(), &del_index, del_labels, 7))
			{
				m_store.Auto()->SetDeleteAfter(self_id, del_values[del_index]);
				m_store.Save();
			}
			ImGui::PopItemWidth();
		}
		if (what_index == 2 && current->m_keywords.empty())
			ImGui::TextDisabled("No keywords yet, add them above or nothing will delete.");
		ImGui::Separator();
		bool react_on = current->m_react_on;
		if (C_Theme::Check(("Auto react##" + self_id).c_str(), &react_on))
		{
			m_store.Auto()->SetReactOn(self_id, react_on);
			m_store.Save();
		}
		ImGui::PushItemWidth(220);
		bool submit_emoji = ImGui::InputTextWithHint(("##emoji" + self_id).c_str(), "Paste emoji or name:id", m_auto_emoji_edit, sizeof(m_auto_emoji_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool click_emoji = ImGui::SmallButton(("Add##e" + self_id).c_str());
		if ((submit_emoji || click_emoji) && !Trimmed(m_auto_emoji_edit).empty())
		{
			if (m_store.Auto()->AddEmoji(self_id, m_auto_emoji_edit))
			{
				memset(m_auto_emoji_edit, 0, sizeof(m_auto_emoji_edit));
				m_store.Save();
			}
		}
		for (size_t i = 0; i < current->m_emojis.size(); i++)
		{
			if (i)
				ImGui::SameLine();
			std::string label = current->m_emojis[i].Display() + "##x" + self_id + FormatU64(i);
			if (ImGui::SmallButton(label.c_str()))
			{
				m_store.Auto()->RemoveEmoji(self_id, i);
				m_store.Save();
				break;
			}
		}
		if (current->m_emojis.empty())
			ImGui::TextDisabled("No emoji yet. Load guild emoji below or paste one.");
		ImGui::TextDisabled("Click emoji to remove it.");
		ImGui::Separator();
		ImGui::TextDisabled("Guild emoji, click to add:");
		auto& entries = m_store.Spammer()->Entries();
		std::vector<const char*> guild_names;
		guild_names.push_back("Pick server");
		std::vector<std::string> guild_keep;
		for (size_t i = 0; i < entries.size(); i++)
			guild_keep.push_back(entries[i].m_guild.m_name);
		for (size_t i = 0; i < guild_keep.size(); i++)
			guild_names.push_back(guild_keep[i].c_str());
		if (m_auto_emoji_guild >= (int)guild_names.size())
			m_auto_emoji_guild = 0;
		ImGui::PushItemWidth(200);
		ImGui::Combo(("##emguild" + self_id).c_str(), &m_auto_emoji_guild, guild_names.data(), (int)guild_names.size());
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (m_auto_emoji_busy)
		{
			ImGui::BeginDisabled();
			ImGui::SmallButton("Loading...");
			ImGui::EndDisabled();
		}
		else
		{
			if (ImGui::SmallButton(("Load##em" + self_id).c_str()))
			{
				if (m_auto_emoji_guild > 0 && (size_t)(m_auto_emoji_guild - 1) < entries.size())
				{
					m_auto_emoji_busy = true;
					std::string guild_id = entries[m_auto_emoji_guild - 1].m_guild.m_id;
					C_DiscordClient* client = m_store.Client();
					std::thread([this, client, guild_id]() {
						std::vector<S_GuildEmoji> out;
						client->FetchGuildEmojis(guild_id, out);
						m_auto_emojis = out;
						m_auto_emoji_busy = false;
					}).detach();
				}
			}
		}
		ImGui::SameLine();
		ImGui::PushItemWidth(160);
		ImGui::InputTextWithHint(("##emfilter" + self_id).c_str(), "Filter by name", m_auto_emoji_filter, sizeof(m_auto_emoji_filter));
		ImGui::PopItemWidth();
		if (!m_auto_emojis.empty())
		{
			ImGui::BeginChild(("emgrid" + self_id).c_str(), ImVec2(0, 90), true);
			std::string filter = Trimmed(m_auto_emoji_filter);
			for (char& c : filter)
				c = (char)tolower(c);
			int shown = 0;
			for (size_t i = 0; i < m_auto_emojis.size() && shown < 120; i++)
			{
				std::string name = m_auto_emojis[i].m_name;
				std::string low = name;
				for (char& c : low)
					c = (char)tolower(c);
				if (!filter.empty() && low.find(filter) == std::string::npos)
					continue;
				if (shown % 4 != 0)
					ImGui::SameLine();
				if (ImGui::SmallButton((":" + name + ":##em" + m_auto_emojis[i].m_id).c_str()))
				{
					if (m_store.Auto()->AddEmoji(self_id, name + ":" + m_auto_emojis[i].m_id))
						m_store.Save();
				}
				shown++;
			}
			ImGui::EndChild();
		}
		ImGui::Separator();
		ImGui::TextDisabled("Watch in channels (Sender channels must be loaded):");
		auto all_channels = FlatChannels();
		int watch_shown = 0;
		for (size_t i = 0; i < all_channels.size() && watch_shown < 60; i++)
		{
			bool watched = m_store.Auto()->IsWatched(all_channels[i].m_id);
			std::string label = "#" + all_channels[i].m_name + "##w" + all_channels[i].m_id;
			if (C_Theme::Check(label.c_str(), &watched))
			{
				m_store.Auto()->SetWatch(all_channels[i].m_id, watched);
				m_store.Save();
			}
			if ((watch_shown + 1) % 3 != 0)
				ImGui::SameLine();
			watch_shown++;
		}
		if (all_channels.empty())
			ImGui::TextDisabled("Empty. Load channels in Sender first.");
		else
			ImGui::TextDisabled("Watched: %llu.", (unsigned long long)m_store.Auto()->WatchCount());
		ImGui::Separator();
		ImGui::TextDisabled("Log:");
		ImGui::BeginChild(("autolog" + self_id).c_str(), ImVec2(0, 0), false);
		for (int i = (int)current->m_logs.size() - 1; i >= 0; i--)
		{
			const S_AutoLog& log = current->m_logs[i];
			ImVec4 color = ImVec4(0.93f, 0.93f, 0.94f, 1.0f);
			if (log.m_kind == "reply")
				color = ImVec4(0.45f, 0.85f, 0.55f, 1.0f);
			else if (log.m_kind == "react")
				color = ImVec4(0.55f, 0.75f, 1.0f, 1.0f);
			else if (log.m_kind == "error")
				color = ImVec4(1.0f, 0.45f, 0.45f, 1.0f);
			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.55f, 1), "[%s]", TimeString(log.m_stamp).c_str());
			ImGui::SameLine();
			ImGui::TextColored(color, "%s", ShortEmojiMarks(Utf8Cut(log.m_text, 160)).c_str());
		}
		if (current->m_logs.empty())
			ImGui::TextDisabled("Nothing yet. Start and wait for his messages.");
		ImGui::EndChild();
		ImGui::EndChild();
	}

	void C_App::DrawTyping()
	{
		C_Theme::PageTitle("Typing", "keep the typing dots alive");
		m_store.Typing()->SetSnapshot(FlatChannels());
		if (m_store.Typing()->PickedCount() > 0)
			m_typing_hint.clear();
		ImGui::BeginChild("type_box", ImVec2(0, 100), true);
		C_Theme::SectionHeader("Typing");
		ImGui::TextDisabled("Holds typing dots forever, refresh every few sec");
		ImGui::PushItemWidth(130);
		if (C_Theme::SliderInt("Every, sec", &m_typing_interval, 3, 15))
		{
			m_store.Typing()->SetInterval(m_typing_interval);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool running = m_store.Typing()->Running();
		if (C_Theme::FadedButton("##typerun", running ? "Stop" : "Start", running, 90))
		{
			if (running)
				m_store.Typing()->Stop();
			else if (m_store.Typing()->PickedCount() == 0)
				m_typing_hint = "Pick channels first";
			else
			{
				m_typing_hint.clear();
				m_store.Typing()->Start();
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("All"))
		{
			auto all = FlatChannels();
			for (size_t i = 0; i < all.size(); i++)
				m_store.Typing()->SetPick(all[i].m_id, true);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("None"))
		{
			m_store.Typing()->ClearPicks();
			m_store_dirty = true;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("Picked: %llu", (unsigned long long)m_store.Typing()->PickedCount());
		if (!m_typing_hint.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_typing_hint.c_str());
		}
		ImGui::EndChild();

		auto states = m_store.Typing()->States();
		ImGui::BeginChild("type_list", ImVec2(0, 0), true);
		auto all = FlatChannels();
		if (all.empty())
		{
			ImGui::TextDisabled("Empty. Load channels in Sender first.");
			ImGui::EndChild();
			return;
		}
		for (size_t i = 0; i < all.size(); i++)
		{
			bool picked = m_store.Typing()->IsPicked(all[i].m_id);
			std::string label = "#" + all[i].m_name + "##t" + all[i].m_id;
			if (C_Theme::Check(label.c_str(), &picked))
			{
				m_store.Typing()->SetPick(all[i].m_id, picked);
				m_store_dirty = true;
			}
			ImGui::SameLine();
			std::string info = "-";
			for (size_t k = 0; k < states.size(); k++)
			{
				if (states[k].m_id == all[i].m_id)
				{
					if (!states[k].m_error.empty())
						info = states[k].m_error;
					else if (states[k].m_last > 0)
					{
						u64 passed = NowSeconds() > states[k].m_last ? NowSeconds() - states[k].m_last : 0;
						int left = m_typing_interval - (int)passed;
						if (left < 0)
							left = 0;
						info = "ok, next " + FormatI32(left) + "s";
					}
					break;
				}
			}
			ImGui::TextDisabled("%s", info.c_str());
		}
		ImGui::EndChild();
	}

	static bool HookUrlOk(C_Store& store, const char* url, std::string& error)
	{
		if (!C_Webhooks::ValidUrl(url))
		{
			error = "Bad webhook url";
			return false;
		}
		store.SetLastHook(url);
		store.Save();
		return true;
	}

	void C_App::DrawWebhooks()
	{
		C_Theme::PageTitle("WebHooks", "webhook spam, embeds and management");
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::BeginChild("wh_url", ImVec2(0, 96), true);
		ImGui::PushItemWidth(-90);
		ImGui::InputTextWithHint("##whurl", "https://discord.com/api/webhooks/...", m_wh_url, sizeof(m_wh_url));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button("Info", ImVec2(80, 0)))
		{
			m_wh_error.clear();
			m_wh_info_ok = false;
			if (HookUrlOk(m_store, m_wh_url, m_wh_error))
			{
				S_HookInfo info;
				std::string error;
				if (hooks->FetchInfo(m_wh_url, info, error))
				{
					m_wh_info = info;
					m_wh_info_ok = true;
				}
				else
					m_wh_error = error;
			}
		}
		auto saved = m_store.Hooks();
		std::vector<const char*> hook_names;
		std::vector<std::string> hook_keep;
		for (size_t i = 0; i < saved.size(); i++)
			hook_keep.push_back(saved[i].m_name);
		for (size_t i = 0; i < hook_keep.size(); i++)
			hook_names.push_back(hook_keep[i].c_str());
		if (m_wh_hook_index >= (int)hook_names.size())
			m_wh_hook_index = 0;
		ImGui::PushItemWidth(200);
		if (!hook_names.empty() && ImGui::Combo("Saved", &m_wh_hook_index, hook_names.data(), (int)hook_names.size()))
		{
			if ((size_t)m_wh_hook_index < saved.size())
			{
				strncpy_s(m_wh_url, saved[m_wh_hook_index].m_url.c_str(), sizeof(m_wh_url) - 1);
				m_store.SetLastHook(m_wh_url);
				m_store.Save();
			}
		}
		ImGui::PopItemWidth();
		if (!hook_names.empty())
		{
			ImGui::SameLine();
			if (ImGui::SmallButton("Delete saved"))
			{
				if ((size_t)m_wh_hook_index < saved.size())
				{
					m_store.RemoveHook(m_wh_hook_index);
					m_wh_hook_index = 0;
					m_store.Save();
				}
			}
		}
		ImGui::SameLine();
		ImGui::PushItemWidth(160);
		ImGui::InputTextWithHint("##whhookname", "Name for save", m_wh_hook_name, sizeof(m_wh_hook_name));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Save current"))
		{
			if (m_store.AddHook(m_wh_hook_name, m_wh_url))
			{
				memset(m_wh_hook_name, 0, sizeof(m_wh_hook_name));
				m_wh_hook_index = (int)m_store.Hooks().size() - 1;
				m_store.Save();
			}
		}
		if (hook_names.empty())
			ImGui::TextDisabled("No saved hooks yet, name it and save current url.");
		if (!m_wh_error.empty())
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_wh_error.c_str());
		ImGui::EndChild();

		if (m_wh_info_ok)
		{
			ImGui::BeginChild("wh_info", ImVec2(0, 150), true);
			ImGui::Text("%s", m_wh_info.m_name.c_str());
			ImGui::SameLine();
			ImGui::TextDisabled("%s  %s", m_wh_info.m_type.c_str(), m_wh_info.m_id.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Copy all"))
			{
				std::string all = "Name: " + m_wh_info.m_name + "\nType: " + m_wh_info.m_type + "\nId: " + m_wh_info.m_id + "\nCreated: " + m_wh_info.m_created + "\nServer: " + m_wh_info.m_guild + "\nChannel: " + m_wh_info.m_channel + "\nAvatar: " + m_wh_info.m_avatar + "\nApp: " + m_wh_info.m_app + "\nSource: " + m_wh_info.m_source + "\nUrl: " + Trimmed(m_wh_url);
				ImGui::SetClipboardText(all.c_str());
			}
			ImGui::TextDisabled("Created %s", m_wh_info.m_created.c_str());
			ImGui::TextDisabled("Server %s  Channel %s", m_wh_info.m_guild.c_str(), m_wh_info.m_channel.c_str());
			ImGui::TextDisabled("Avatar %s", m_wh_info.m_avatar.c_str());
			if (m_wh_info.m_app != "None")
			{
				ImGui::SameLine();
				ImGui::TextDisabled("  App %s", m_wh_info.m_app.c_str());
			}
			if (m_wh_info.m_source != "None")
				ImGui::TextDisabled("Source %s", m_wh_info.m_source.c_str());
			ImGui::EndChild();
		}

		if (ImGui::CollapsingHeader("Spam", ImGuiTreeNodeFlags_DefaultOpen))
		{
			const char* modes[] = { "Normal", "TTS", "Silent", "Fake user", "Thread", "Embed" };
			const char* mode_help[] = {
				"Plain text, nothing special.",
				"Voice message, discord reads it out loud.",
				"No ping and no notification for anyone.",
				"Custom name and avatar on the message.",
				"Sends into a thread or forum post by its id.",
				"Colored card with title and text, color random each time."
			};
			ImGui::PushItemWidth(150);
			ImGui::Combo("Mode", &m_wh_mode, modes, 6);
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::TextDisabled("%s", mode_help[m_wh_mode < 0 || m_wh_mode > 5 ? 0 : m_wh_mode]);
			ImGui::PushItemWidth(110);
			C_Theme::SliderInt("Count", &m_wh_count, 1, 500);
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::PushItemWidth(150);
			C_Theme::SliderInt("Cooldown ms", &m_wh_cool, 0, 5000);
			ImGui::PopItemWidth();
			ImGui::InputTextMultiline("##whtext", m_wh_text, sizeof(m_wh_text), ImVec2(-1, 50));
			if (m_wh_mode == 3)
			{
				ImGui::PushItemWidth(200);
				ImGui::InputTextWithHint("##whfake", "Fake username", m_wh_username, sizeof(m_wh_username));
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::PushItemWidth(-1);
				ImGui::InputTextWithHint("##whfavatar", "Fake avatar url, optional", m_wh_avatar, sizeof(m_wh_avatar));
				ImGui::PopItemWidth();
			}
			if (m_wh_mode == 4)
			{
				ImGui::PushItemWidth(250);
				ImGui::InputTextWithHint("##whthread", "Thread or forum post id", m_wh_thread, sizeof(m_wh_thread));
				ImGui::PopItemWidth();
			}
			if (m_wh_spam_busy)
			{
				ImGui::BeginDisabled();
				ImGui::Button("Spamming...", ImVec2(180, 0));
				ImGui::EndDisabled();
				ImGui::SameLine();
				C_Theme::Spinner("##whspin", 18, 2.5f);
				ImGui::SameLine();
				ImGui::TextDisabled("%d / %d limits %d", m_wh_done.load(), m_wh_total.load(), m_wh_rl.load());
				ImGui::SameLine();
				if (ImGui::SmallButton("Stop"))
					m_wh_cancel.store(true);
			}
			else
			{
				if (ImGui::Button("Start spam", ImVec2(180, 0)))
				{
					m_wh_spam_error.clear();
					if (!HookUrlOk(m_store, m_wh_url, m_wh_spam_error))
					{
					}
					else
					{
						m_wh_spam_busy = true;
						m_wh_done = 0;
						m_wh_total = 0;
						m_wh_rl = 0;
						m_wh_cancel.store(false);
						S_HookSpam opts;
						opts.m_mode = m_wh_mode;
						opts.m_text = m_wh_text;
						opts.m_count = m_wh_count;
						opts.m_cooldown_ms = m_wh_cool;
						opts.m_username = m_wh_username;
						opts.m_avatar_url = m_wh_avatar;
						opts.m_thread = m_wh_thread;
						std::string url = m_wh_url;
						std::thread([this, hooks, url, opts]() {
							std::string error;
							hooks->Spam(url, opts, error, &m_wh_done, &m_wh_total, &m_wh_rl, &m_wh_cancel);
							m_wh_spam_error = error;
							m_wh_spam_busy = false;
						}).detach();
					}
				}
			}
			if (!m_wh_spam_error.empty())
				ImGui::TextDisabled("%s", m_wh_spam_error.c_str());
		}

		if (ImGui::CollapsingHeader("File"))
		{
			ImGui::PushItemWidth(-170);
			ImGui::InputTextWithHint("##whfile", "C:\\image.png", m_wh_file, sizeof(m_wh_file));
			ImGui::PopItemWidth();
			ImGui::SameLine();
			if (ImGui::SmallButton("Browse##whfile"))
			{
				std::string path;
				if (PickSingleFile(path))
					strncpy_s(m_wh_file, path.c_str(), sizeof(m_wh_file) - 1);
			}
			ImGui::PushItemWidth(-90);
			ImGui::InputTextWithHint("##whfiletext", "Text with file, optional", m_wh_file_text, sizeof(m_wh_file_text));
			ImGui::PopItemWidth();
			if (m_wh_file_busy)
			{
				ImGui::BeginDisabled();
				ImGui::Button("Sending...", ImVec2(180, 0));
				ImGui::EndDisabled();
				ImGui::SameLine();
				C_Theme::Spinner("##whfspin", 16, 2.5f);
			}
			else
			{
				if (ImGui::Button("Send file", ImVec2(180, 0)))
				{
					m_wh_file_error.clear();
					if (!HookUrlOk(m_store, m_wh_url, m_wh_file_error))
					{
					}
					else
					{
						m_wh_file_busy = true;
						std::string url = m_wh_url;
						std::string path = Trimmed(m_wh_file);
						std::string content = m_wh_file_text;
						std::thread([this, hooks, url, path, content]() {
							std::string error;
							if (!hooks->SendHookFile(url, path, content, error))
								m_wh_file_error = error;
							else
								m_wh_file_error = "Sent";
							m_wh_file_busy = false;
						}).detach();
					}
				}
			}
			if (!m_wh_file_error.empty())
			{
				ImGui::SameLine();
				ImGui::TextDisabled("%s", m_wh_file_error.c_str());
			}
		}

		if (ImGui::CollapsingHeader("Messages"))
		{
			ImGui::PushItemWidth(220);
			ImGui::InputTextWithHint("##whmsgid", "Message id", m_wh_msg, sizeof(m_wh_msg));
			ImGui::PopItemWidth();
			ImGui::SameLine();
			if (ImGui::SmallButton("View"))
			{
				m_wh_msg_error.clear();
				m_wh_view_ok = false;
				if (HookUrlOk(m_store, m_wh_url, m_wh_msg_error))
				{
					S_HookMessage view;
					std::string error;
					if (hooks->FetchMessage(m_wh_url, m_wh_msg, view, error))
					{
						m_wh_view = view;
						m_wh_view_ok = true;
					}
					else
						m_wh_msg_error = error;
				}
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Delete"))
			{
				m_wh_msg_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_msg_error))
				{
					std::string error;
					if (!hooks->DeleteHookMessage(m_wh_url, m_wh_msg, error))
						m_wh_msg_error = error;
					else
					{
						m_wh_msg_error = "Deleted";
						m_wh_view_ok = false;
					}
				}
			}
			if (m_wh_view_ok)
			{
				ImGui::TextDisabled("Author %s", m_wh_view.m_author.c_str());
				ImGui::TextWrapped("%s", m_wh_view.m_content.c_str());
				ImGui::TextDisabled("Sent %s", m_wh_view.m_sent.c_str());
				if (!m_wh_view.m_edited.empty())
					ImGui::TextDisabled("Edited %s", m_wh_view.m_edited.c_str());
			}
			ImGui::PushItemWidth(-90);
			ImGui::InputTextWithHint("##whedit", "New text", m_wh_edit, sizeof(m_wh_edit));
			ImGui::PopItemWidth();
			ImGui::SameLine();
			if (ImGui::Button("Edit", ImVec2(80, 0)))
			{
				m_wh_msg_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_msg_error))
				{
					std::string error;
					if (!hooks->EditHookMessage(m_wh_url, m_wh_msg, m_wh_edit, error))
						m_wh_msg_error = error;
					else
						m_wh_msg_error = "Edited";
				}
			}
			if (!m_wh_msg_error.empty())
				ImGui::TextDisabled("%s", m_wh_msg_error.c_str());
		}

		if (ImGui::CollapsingHeader("Embed"))
		{
			ImGui::PushItemWidth(250);
			ImGui::InputTextWithHint("##embtitle", "Title", m_wh_emb_title, sizeof(m_wh_emb_title));
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::PushItemWidth(120);
			ImGui::InputTextWithHint("##embcolor", "Color FF0000", m_wh_emb_color, sizeof(m_wh_emb_color));
			ImGui::PopItemWidth();
			ImGui::InputTextMultiline("##embdesc", m_wh_emb_desc, sizeof(m_wh_emb_desc), ImVec2(-1, 50));
			ImGui::PushItemWidth(-1);
			ImGui::InputTextWithHint("##embfooter", "Footer, optional", m_wh_emb_footer, sizeof(m_wh_emb_footer));
			ImGui::PopItemWidth();
			ImGui::PushItemWidth(-1);
			ImGui::InputTextWithHint("##embthumb", "Thumbnail url, optional", m_wh_emb_thumb, sizeof(m_wh_emb_thumb));
			ImGui::PopItemWidth();
			for (int i = 0; i < 3; i++)
			{
				ImGui::PushItemWidth(200);
				ImGui::InputTextWithHint(("##embfn" + FormatI32(i)).c_str(), "Field name, empty stops", m_wh_emb_fn[i], sizeof(m_wh_emb_fn[i]));
				ImGui::PopItemWidth();
				ImGui::SameLine();
				ImGui::PushItemWidth(-1);
				ImGui::InputTextWithHint(("##embfv" + FormatI32(i)).c_str(), "Field value", m_wh_emb_fv[i], sizeof(m_wh_emb_fv[i]));
				ImGui::PopItemWidth();
			}
			if (ImGui::Button("Send embed", ImVec2(180, 0)))
			{
				m_wh_emb_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_emb_error))
				{
					S_HookEmbed embed;
					embed.m_title = m_wh_emb_title;
					embed.m_desc = m_wh_emb_desc;
					std::string hex = Trimmed(m_wh_emb_color);
					if (!hex.empty())
					{
						try
						{
							embed.m_color = (int)std::stoul(hex, nullptr, 16);
						}
						catch (...)
						{
							embed.m_color = -1;
						}
					}
					embed.m_footer = m_wh_emb_footer;
					embed.m_thumb = m_wh_emb_thumb;
					for (int i = 0; i < 3; i++)
					{
						if (Trimmed(m_wh_emb_fn[i]).empty())
							break;
						S_HookField field;
						field.m_name = m_wh_emb_fn[i];
						field.m_value = m_wh_emb_fv[i];
						embed.m_fields.push_back(field);
					}
					std::string error;
					if (!hooks->SendEmbed(m_wh_url, embed, error))
						m_wh_emb_error = error;
					else
						m_wh_emb_error = "Sent";
				}
			}
			if (!m_wh_emb_error.empty())
			{
				ImGui::SameLine();
				ImGui::TextDisabled("%s", m_wh_emb_error.c_str());
			}
		}

		if (ImGui::CollapsingHeader("Raw JSON"))
		{
			ImGui::InputTextMultiline("##whjson", m_wh_json, sizeof(m_wh_json), ImVec2(-1, 80));
			if (ImGui::Button("Send JSON", ImVec2(180, 0)))
			{
				m_wh_json_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_json_error))
				{
					std::string error;
					if (!hooks->SendJson(m_wh_url, m_wh_json, error))
						m_wh_json_error = error;
					else
						m_wh_json_error = "Sent";
				}
			}
			if (!m_wh_json_error.empty())
			{
				ImGui::SameLine();
				ImGui::TextDisabled("%s", m_wh_json_error.c_str());
			}
		}

		if (ImGui::CollapsingHeader("Manage"))
		{
			ImGui::PushItemWidth(220);
			ImGui::InputTextWithHint("##whmodname", "New name, optional", m_wh_mod_name, sizeof(m_wh_mod_name));
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::PushItemWidth(-1);
			ImGui::InputTextWithHint("##whmodavatar", "New avatar image url, optional", m_wh_mod_avatar, sizeof(m_wh_mod_avatar));
			ImGui::PopItemWidth();
			if (ImGui::Button("Apply", ImVec2(120, 0)))
			{
				m_wh_mod_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_mod_error))
				{
					std::string error;
					if (!hooks->ModifyHook(m_wh_url, m_wh_mod_name, m_wh_mod_avatar, error))
						m_wh_mod_error = error;
					else
					{
						m_wh_mod_error = "Done";
						memset(m_wh_mod_name, 0, sizeof(m_wh_mod_name));
						memset(m_wh_mod_avatar, 0, sizeof(m_wh_mod_avatar));
					}
				}
			}
			ImGui::SameLine();
			if (ImGui::Button("Delete webhook", ImVec2(140, 0)))
			{
				m_wh_del_error.clear();
				if (HookUrlOk(m_store, m_wh_url, m_wh_del_error))
				{
					std::string error;
					if (!hooks->DeleteHook(m_wh_url, error))
						m_wh_del_error = error;
					else
						m_wh_del_error = "Deleted";
				}
			}
			if (!m_wh_mod_error.empty())
				ImGui::TextDisabled("%s", m_wh_mod_error.c_str());
			if (!m_wh_del_error.empty())
				ImGui::TextDisabled("%s", m_wh_del_error.c_str());
		}
	}


	static std::vector<std::string> SplitRotLines(const std::string& text)
	{
		std::vector<std::string> out;
		size_t at = 0;
		while (at < text.size())
		{
			size_t end = text.find('\n', at);
			std::string part = Trimmed(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
			if (!part.empty())
				out.push_back(part);
			if (end == std::string::npos)
				break;
			at = end + 1;
		}
		return out;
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

	static std::string Base64EncodeBytes(const std::string& data)
	{
		static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string out;
		size_t i = 0;
		while (i < data.size())
		{
			unsigned char a = (unsigned char)data[i++];
			bool has_b = i < data.size();
			unsigned char b = has_b ? (unsigned char)data[i++] : 0;
			bool has_c = i < data.size();
			unsigned char c = has_c ? (unsigned char)data[i++] : 0;
			out.push_back(digits[(a >> 2) & 0x3F]);
			out.push_back(digits[((a & 0x03) << 4) | ((b >> 4) & 0x0F)]);
			out.push_back(has_b ? digits[((b & 0x0F) << 2) | ((c >> 6) & 0x03)] : '=');
			out.push_back(has_c ? digits[c & 0x3F] : '=');
		}
		return out;
	}

	static std::string FileToDataUri(const std::string& path)
	{
		std::string clean = Trimmed(path);
		if (clean.empty())
			return "";
		std::ifstream file(clean, std::ios::binary);
		if (!file.good())
			return "";
		std::ostringstream blob;
		blob << file.rdbuf();
		std::string data = blob.str();
		if (data.empty() || data.size() > 512 * 1024)
			return "";
		std::string mime = "image/png";
		std::string lower = clean;
		for (size_t i = 0; i < lower.size(); i++)
		{
			if (lower[i] >= 'A' && lower[i] <= 'Z')
				lower[i] = (char)(lower[i] + 32);
		}
		if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".jpg") == 0)
			mime = "image/jpeg";
		else if (lower.size() >= 5 && lower.compare(lower.size() - 5, 5, ".jpeg") == 0)
			mime = "image/jpeg";
		else if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".gif") == 0)
			mime = "image/gif";
		else if (lower.size() >= 5 && lower.compare(lower.size() - 5, 5, ".webp") == 0)
			mime = "image/webp";
		return "data:" + mime + ";base64," + Base64EncodeBytes(data);
	}

	void C_App::DrawChecker()
	{
		C_Theme::PageTitle("Checker", "token checker");
		ImGui::BeginChild("check_box", ImVec2(0, 120), true);
		ImGui::Text("Token checker");
		ImGui::PushItemWidth(-130);
		ImGui::InputTextWithHint("##checkadd", "Extra token, Enter to check", m_check_add, sizeof(m_check_add), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button("Check one", ImVec2(120, 0)) && !m_check_busy)
		{
			std::string token = Trimmed(m_check_add);
			if (token.empty())
				m_check_error = "Empty token";
			else
			{
				m_check_busy = true;
				m_check_error.clear();
				m_check_done = 0;
				std::thread([this, token]() {
					S_TokenRow row;
					m_checker.Check(token, row);
					m_check_error = row.m_info.m_name.empty() ? row.m_info.m_status + " " + row.m_info.m_error : row.m_info.m_name + " is " + row.m_info.m_status;
					m_check_busy = false;
				}).detach();
			}
		}
		if (m_check_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Checking...", ImVec2(160, 0));
			ImGui::EndDisabled();
		}
		else
		{
			if (ImGui::Button("Check all saved accounts", ImVec2(200, 0)))
			{
				auto accounts = m_store.Accounts();
				if (accounts.empty())
					m_check_error = "No saved accounts";
				else
				{
					m_check_busy = true;
					m_check_error.clear();
					m_check_done = 0;
					std::thread([this, accounts]() {
						std::vector<std::string> tokens;
						for (size_t i = 0; i < accounts.size(); i++)
							tokens.push_back(accounts[i].m_token);
						m_checker.CheckAll(tokens, &m_check_done);
						m_check_busy = false;
					}).detach();
				}
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Clear"))
			m_checker.Clear();
		if (m_check_busy)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%d ...", m_check_done.load());
		}
		if (!m_check_error.empty())
			ImGui::TextDisabled("%s", m_check_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("check_rows", ImVec2(0, 0), true);
		auto rows = m_checker.Rows();
		if (rows.empty())
			ImGui::TextDisabled("No results yet.");
		else
		{
			ImGui::TextDisabled("Alive %llu / dead %llu", (unsigned long long)m_checker.Alive(), (unsigned long long)m_checker.Dead());
			ImGui::Separator();
			for (size_t i = 0; i < rows.size(); i++)
			{
				const S_TokenRow& row = rows[i];
				bool alive = row.m_info.m_status == "alive";
				ImVec4 color = alive ? ImVec4(0.45f, 1.0f, 0.55f, 1.0f) : ImVec4(1.0f, 0.45f, 0.45f, 1.0f);
				std::string head = row.m_short + "  " + row.m_info.m_status;
				if (!row.m_info.m_name.empty())
					head += "  " + row.m_info.m_name;
				if (!row.m_info.m_id.empty())
					head += " (" + row.m_info.m_id + ")";
				ImGui::TextColored(color, "%s", head.c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(("Copy##c" + FormatU64(i)).c_str()))
				{
					std::string all = head + "\nmail: " + row.m_info.m_email + (row.m_info.m_verified ? " [verified]" : " [unverified]") + "\nphone: " + row.m_info.m_phone + (row.m_info.m_mfa ? " [2fa]" : " [no 2fa]") + "\nnitro: " + FormatI32(row.m_info.m_nitro) + "\nlocale: " + row.m_info.m_locale;
					if (!row.m_info.m_error.empty())
						all += "\nerror: " + row.m_info.m_error;
					ImGui::SetClipboardText(all.c_str());
				}
				if (alive)
				{
					std::string detail = "mail: " + (row.m_info.m_email.empty() ? "-" : row.m_info.m_email);
					detail += row.m_info.m_verified ? " [verified]" : " [unverified]";
					detail += "  phone: " + (row.m_info.m_phone.empty() ? "-" : row.m_info.m_phone);
					detail += row.m_info.m_mfa ? "  2fa: yes" : "  2fa: no";
					detail += "  nitro: " + FormatI32(row.m_info.m_nitro);
					if (!row.m_info.m_locale.empty())
						detail += "  " + row.m_info.m_locale;
					ImGui::TextDisabled("%s", detail.c_str());
				}
				else if (!row.m_info.m_error.empty())
					ImGui::TextDisabled("%s", row.m_info.m_error.c_str());
			}
		}
		ImGui::EndChild();
	}

	void C_App::DrawRaid()
	{
		C_Theme::PageTitle("Raid", "threads, ring, group DM hell, nicks");
		ImGui::BeginGroup();
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.48f, 0.50f, 0.58f, 1));
		ImGui::TextUnformatted("Run as");
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SameLine();
		DrawAccountPicker("##raidrun", m_raid_account);
		ImGui::EndGroup();
		ImGui::Dummy(ImVec2(0, 2));
		ImGui::BeginChild("raid_threads", ImVec2(0, 210), true);
		ImGui::Text("Thread spam");
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##raidch", "Channel id", m_raid_channel, sizeof(m_raid_channel));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##raidname", "Thread name", m_raid_name, sizeof(m_raid_name));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(90);
		C_Theme::SliderInt("Count", &m_raid_count, 1, 20);
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(-1);
		ImGui::InputTextWithHint("##raidtext", "Text inside each thread", m_raid_text, sizeof(m_raid_text));
		ImGui::PopItemWidth();
		const char* archives[] = { "1h", "24h", "3d", "7d" };
		int archive_values[] = { 60, 1440, 4320, 10080 };
		static int archive_index = 1;
		ImGui::PushItemWidth(90);
		ImGui::Combo("Archive", &archive_index, archives, 4);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		C_Theme::Check("Private", &m_raid_private);
		ImGui::SameLine();
		if (m_raid_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Spamming...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d", m_raid_done.load(), m_raid_count);
		}
		else
		{
			if (ImGui::Button("Start thread spam", ImVec2(160, 0)))
			{
				std::string channel = Trimmed(m_raid_channel);
				std::string name = Trimmed(m_raid_name);
				std::string text = m_raid_text;
				int count = m_raid_count;
				int archive = archive_values[archive_index < 0 || archive_index > 3 ? 1 : archive_index];
				int type = m_raid_private ? 12 : 11;
				if (channel.empty() || name.empty())
					m_raid_error = "Need channel and name";
				else
				{
					m_raid_busy = true;
					m_raid_done = 0;
					m_raid_error.clear();
					std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
					std::thread([this, client, channel, name, text, count, archive, type]() {
						int made = 0;
						for (int i = 0; i < count; i++)
						{
							std::string error;
							std::string thread;
							std::string item = name;
							if (count > 1)
								item += " " + FormatI32(i + 1);
							if (client->CreateThread(channel, item, archive, type, error, &thread) && !thread.empty())
							{
								made++;
								if (!Trimmed(text).empty())
								{
									std::string send_error;
									client->SendText(thread, text, send_error);
								}
							}
							else
								m_raid_error = error;
							m_raid_done++;
							std::this_thread::sleep_for(std::chrono::milliseconds(900));
						}
						if (m_raid_error.empty())
							m_raid_error = "Made " + FormatI32(made);
						m_raid_busy = false;
					}).detach();
				}
			}
		}
		if (!m_raid_error.empty())
			ImGui::TextDisabled("%s", m_raid_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("raid_ring", ImVec2(0, 150), true);
		C_Theme::SectionHeader("Ring spam");
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##ringch", "DM or group id", m_ring_channel, sizeof(m_ring_channel));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##ringusers", "User ids, empty for all", m_ring_users, sizeof(m_ring_users));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(80);
		C_Theme::SliderInt("Times", &m_ring_count, 1, 30);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(110);
		C_Theme::SliderInt("Delay ms", &m_ring_delay, 1000, 20000);
		ImGui::PopItemWidth();
		if (m_ring_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Ringing...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d", m_ring_done.load(), m_ring_count);
			ImGui::SameLine();
			if (ImGui::SmallButton("Stop##ring"))
				m_ring_done = m_ring_count;
		}
			else
			{
				if (C_Theme::PrimaryButton("Start ring spam", ImVec2(160, 0)))
				{
					std::string channel = Trimmed(m_ring_channel);
					std::vector<std::string> users = SplitIds(m_ring_users);
					int count = m_ring_count;
					int delay = m_ring_delay;
					if (channel.empty())
						m_ring_error = "Need channel id";
					else
					{
						m_ring_busy = true;
						m_ring_done = 0;
						m_ring_error.clear();
						std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
						C_Tracker* tracker = m_store.Tracker();
						std::thread([this, client, tracker, channel, users, count, delay]() {
							int ok = 0;
							C_Gateway* gw = tracker->Gateway();
							if (!gw->Running())
								gw->Start();
							if (!gw->WaitLive(10000))
							{
								m_ring_error = "Gateway not live, ring needs it for the call";
								m_ring_done = count;
								m_ring_busy = false;
								return;
							}
							gw->SendVoice("", channel, false, false, false, false);
							std::string vg, vc;
							for (int i = 0; i < 50 && vc.empty(); i++)
							{
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
								gw->SelfVoice(vg, vc);
							}
							if (vc != channel)
							{
								gw->SendVoice("", "", false, false, false, false);
								m_ring_error = vc.empty() ? "Call join timed out" : "Call join failed";
								m_ring_done = count;
								m_ring_busy = false;
								return;
							}
							for (int i = 0; i < count && m_ring_done < count; i++)
							{
								std::string error;
								if (client->RingCall(channel, users, error))
									ok++;
								else
									m_ring_error = error;
								m_ring_done++;
								for (int left = 0; left < delay / 100 && m_ring_done < count; left++)
									std::this_thread::sleep_for(std::chrono::milliseconds(100));
							}
							gw->SendVoice("", "", false, false, false, false);
							if (m_ring_error.empty())
								m_ring_error = "Rang " + FormatI32(ok);
							m_ring_busy = false;
						}).detach();
					}
				}
			}
		if (!m_ring_error.empty())
			ImGui::TextDisabled("%s", m_ring_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("raid_gdm", ImVec2(0, 250), true);
		C_Theme::SectionHeader("Group DM hell");
		ImGui::PushItemWidth(-1);
		ImGui::InputTextWithHint("##gdmusers", "User ids comma separated", m_gdm_users, sizeof(m_gdm_users));
		ImGui::InputTextWithHint("##gdmtext", "Text to send into each group", m_gdm_text, sizeof(m_gdm_text));
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(90);
		C_Theme::SliderInt("Groups", &m_gdm_count, 1, 20);
		ImGui::PopItemWidth();
		ImGui::SameLine();
			if (m_gdm_busy)
			{
				ImGui::BeginDisabled();
				ImGui::Button("Cooking...", ImVec2(160, 0));
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::TextDisabled("%d / %d", m_gdm_done.load(), m_gdm_total.load());
				ImGui::SameLine();
				if (ImGui::SmallButton("Stop##gdm"))
					m_gdm_total = m_gdm_done.load();
			}
		else
		{
			if (C_Theme::PrimaryButton("Create group spam", ImVec2(160, 0)))
			{
				std::vector<std::string> users = SplitIds(m_gdm_users);
				std::string me = m_store.MeId();
				for (size_t i = users.size(); i > 0; i--)
				{
					if (users[i - 1] == me)
						users.erase(users.begin() + (i - 1));
				}
				std::string text = m_gdm_text;
				int count = m_gdm_count;
				if (users.empty())
					m_gdm_error = "Need user ids";
				else if (users.size() > 9)
					m_gdm_error = "Max 9 users per group (10 with you)";
				else
				{
					m_gdm_busy = true;
					m_gdm_done = 0;
					m_gdm_total = count;
					m_gdm_error.clear();
					std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
					std::thread([this, client, users, text, count]() {
						std::vector<std::string> made;
						int dup = 0;
						auto seen_made = [&made](const std::string& id) {
							for (size_t k = 0; k < made.size(); k++)
							{
								if (made[k] == id)
									return true;
							}
							return false;
						};
						for (int i = 0; i < count && m_gdm_done.load() < m_gdm_total.load(); i++)
						{
							std::vector<std::string> set = users;
							if (set.size() >= 2 && count > 1)
							{
								if (set.size() >= 4)
								{
									std::vector<std::string> mask;
									for (size_t k = 0; k < set.size(); k++)
									{
										if (mask.empty() || (rand() % 100) < 85)
											mask.push_back(set[k]);
									}
									set = mask;
								}
								else
									set.erase(set.begin() + (i % set.size()));
							}
							std::string error;
							std::string id;
							if (client->CreateGroupDM(set, error, &id) && !id.empty())
							{
								if (!seen_made(id))
								{
									made.push_back(id);
									if (!Trimmed(text).empty())
									{
										std::string send_error;
										client->SendText(id, text, send_error);
									}
								}
								else
									dup++;
							}
							else
								m_gdm_error = error;
							m_gdm_done++;
							std::this_thread::sleep_for(std::chrono::milliseconds(1200));
						}
						{
							m_gdm_made.insert(m_gdm_made.end(), made.begin(), made.end());
							if (m_gdm_made.size() > 40)
								m_gdm_made.erase(m_gdm_made.begin(), m_gdm_made.begin() + (m_gdm_made.size() - 40));
						}
						if (m_gdm_error.empty())
							m_gdm_error = "Made " + FormatI32((int)made.size()) + (dup ? " (" + FormatI32(dup) + " dup)" : "");
						m_gdm_busy = false;
					}).detach();
				}
			}
		}
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##gdmname", "New name for made groups", m_gdm_name, sizeof(m_gdm_name));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Rename all") && !m_gdm_made.empty())
		{
			std::string name = Trimmed(m_gdm_name);
			if (!name.empty())
			{
				m_gdm_error.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
				std::vector<std::string> made = m_gdm_made;
				std::thread([this, client, made, name]() {
					int ok = 0;
					for (size_t i = 0; i < made.size(); i++)
					{
						std::string error;
						if (client->PatchChannel(made[i], name, "", error))
							ok++;
						std::this_thread::sleep_for(std::chrono::milliseconds(700));
					}
					m_gdm_error = "Renamed " + FormatI32(ok);
				}).detach();
			}
		}
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##gdmicon", "Icon image path", m_gdm_icon, sizeof(m_gdm_icon));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Browse##icon"))
		{
			std::string path;
			if (PickSingleFile(path))
				strncpy_s(m_gdm_icon, path.c_str(), sizeof(m_gdm_icon) - 1);
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Icon all") && !m_gdm_made.empty())
		{
			std::string uri = FileToDataUri(m_gdm_icon);
			if (uri.empty())
				m_gdm_error = "Bad image";
			else
			{
				m_gdm_error.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
				std::vector<std::string> made = m_gdm_made;
				std::thread([this, client, made, uri]() {
					int ok = 0;
					for (size_t i = 0; i < made.size(); i++)
					{
						std::string error;
						if (client->PatchChannel(made[i], "", uri, error))
							ok++;
						std::this_thread::sleep_for(std::chrono::milliseconds(700));
					}
					m_gdm_error = "Icons " + FormatI32(ok);
				}).detach();
			}
		}
		if (!m_gdm_made.empty())
		{
			ImGui::TextDisabled("groups: %llu", (unsigned long long)m_gdm_made.size());
			ImGui::SameLine();
			if (ImGui::SmallButton("Copy ids"))
			{
				std::string all;
				for (size_t i = 0; i < m_gdm_made.size(); i++)
				{
					if (i)
						all += "\n";
					all += m_gdm_made[i];
				}
				ImGui::SetClipboardText(all.c_str());
			}
		}
		if (!m_gdm_error.empty())
			ImGui::TextDisabled("%s", m_gdm_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("raid_nicks", ImVec2(0, 0), true);
		ImGui::Text("Nick rotator (global name)");
		ImGui::PushItemWidth(220);
		bool submit_guild = ImGui::InputTextWithHint("##nickguild", "Guild id, Enter to add", m_nick_guild_edit, sizeof(m_nick_guild_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Add server") || submit_guild)
		{
			std::string id = Trimmed(m_nick_guild_edit);
			if (!id.empty())
			{
				auto guilds = m_store.NickGuilds();
				bool known = false;
				for (size_t i = 0; i < guilds.size(); i++)
				{
					if (guilds[i] == id)
						known = true;
				}
				if (!known && guilds.size() < 20)
				{
					guilds.push_back(id);
					m_store.SetNickGuilds(guilds);
					m_nicks.SetGuilds(guilds);
					m_store_dirty = true;
				}
				memset(m_nick_guild_edit, 0, sizeof(m_nick_guild_edit));
			}
		}
		{
			auto guilds = m_nicks.Guilds();
			ImGui::TextDisabled("%s", guilds.empty() ? "global mode" : ("server mode x" + FormatU64(guilds.size()) + ", no captcha").c_str());
			for (size_t i = 0; i < guilds.size(); i++)
			{
				ImGui::TextDisabled("%llu. %s", (unsigned long long)(i + 1), guilds[i].c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(("x##g" + FormatU64(i)).c_str()))
				{
					auto next = m_store.NickGuilds();
					if (i < next.size())
						next.erase(next.begin() + i);
					m_store.SetNickGuilds(next);
					m_nicks.SetGuilds(next);
					m_store_dirty = true;
					break;
				}
			}
		}
		ImGui::PushItemWidth(220);
		bool submit_nick = ImGui::InputTextWithHint("##nickedit", "Nick, Enter to add", m_nick_edit, sizeof(m_nick_edit), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if ((ImGui::SmallButton("Add") || submit_nick))
		{
			if (m_nicks.Add(m_nick_edit))
			{
				m_store.SetNickNames(m_nicks.Names());
				m_store_dirty = true;
				memset(m_nick_edit, 0, sizeof(m_nick_edit));
			}
		}
		auto names = m_nicks.Names();
		for (size_t i = 0; i < names.size(); i++)
		{
			ImGui::TextDisabled("%llu. %s", (unsigned long long)(i + 1), names[i].c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton(("x##n" + FormatU64(i)).c_str()))
			{
				m_nicks.Remove(i);
				m_store.SetNickNames(m_nicks.Names());
				m_store_dirty = true;
				break;
			}
		}
		ImGui::TextDisabled("Under ~30 min risks captcha, tool cools 60m on captcha.");
		ImGui::PushItemWidth(120);
		if (C_Theme::SliderInt("Seconds", &m_nick_seconds, 10, 3600))
		{
			m_nicks.SetSeconds(m_nick_seconds);
			m_store.SetNickSeconds(m_nick_seconds);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (m_nicks.Running())
		{
			if (ImGui::Button("Stop rotator", ImVec2(140, 0)))
				m_nicks.Stop();
		}
		else
		{
			if (ImGui::Button("Start rotator", ImVec2(140, 0)))
			{
				if (!m_nicks.Start())
					m_gdm_error = "Need names and login";
			}
		}
		ImGui::SameLine();
		ImGui::TextDisabled("%s", m_nicks.Status().c_str());
		ImGui::PushItemWidth(220);
		if (ImGui::InputTextWithHint("##capkey", "CapMonster key", m_captcha_key, sizeof(m_captcha_key), ImGuiInputTextFlags_Password))
		{
			m_nicks.SetCaptchaKey(m_captcha_key);
			m_store.SetCaptchaKey(m_captcha_key);
			m_store_dirty = true;
		}
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (m_captcha_busy)
		{
			ImGui::BeginDisabled();
			ImGui::SmallButton("...");
			ImGui::EndDisabled();
		}
		else
		{
			if (ImGui::SmallButton("Balance"))
			{
				m_captcha_busy = true;
				m_captcha_balance.clear();
				std::string key = m_captcha_key;
				std::thread([key, this]() {
					C_Captcha cap;
					cap.SetKey(key);
					double balance = 0;
					std::string error;
					if (cap.Balance(error, balance))
					{
						char buf[64] = {};
						sprintf_s(buf, "$%.3f", balance);
						m_captcha_balance = buf;
					}
					else
						m_captcha_balance = error;
					m_captcha_busy = false;
				}).detach();
			}
		}
		ImGui::SameLine();
		ImGui::TextDisabled("balance %s, solved %d", m_captcha_balance.empty() ? "-" : m_captcha_balance.c_str(), m_nicks.CaptchaSolves());
		ImGui::EndChild();
	}

	void C_App::DrawSnipe()
	{
		C_Theme::PageTitle("Snipe", "live gateway feed: deleted, edits, ghost pings, watchdog");
		ImGui::BeginGroup();
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.48f, 0.50f, 0.58f, 1));
		ImGui::TextUnformatted("Resend as");
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SameLine();
		DrawAccountPicker("##sniperun", m_snipe_account);
		ImGui::EndGroup();
		ImGui::Dummy(ImVec2(0, 2));
		ImGui::BeginChild("snipe_top", ImVec2(0, 118), true);
		C_Theme::SectionHeader("Snipe / live feed");
		C_Theme::Help("Gateway live feed: deleted, edited, ghost pings, mentions, watchdog. Needs gateway (start Tracker once).");
		bool on = m_snipe_on;
		if (C_Theme::Check("Enabled##snipeon", &on))
		{
			m_snipe_on = on;
			m_store.Snipe()->SetOn(on);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_on = on;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		ImGui::PushItemWidth(-120);
		bool hook_change = ImGui::InputTextWithHint("##snipehook", "Webhook url for alerts (empty = off)", m_snipe_hook, sizeof(m_snipe_hook));
		ImGui::PopItemWidth();
		if (hook_change)
		{
			m_store.Snipe()->SetHook(m_snipe_hook);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_hook = m_snipe_hook;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		bool del = m_snipe_deleted;
		if (C_Theme::Check("Deleted##snpd", &del))
		{
			m_snipe_deleted = del;
			m_store.Snipe()->SetLogDeleted(del);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_deleted = del;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		bool ed = m_snipe_edited;
		if (C_Theme::Check("Edited##snpe", &ed))
		{
			m_snipe_edited = ed;
			m_store.Snipe()->SetLogEdited(ed);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_edited = ed;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		bool gh = m_snipe_ghost;
		if (C_Theme::Check("Ghost pings##snpg", &gh))
		{
			m_snipe_ghost = gh;
			m_store.Snipe()->SetLogGhost(gh);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_ghost = gh;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		bool mn = m_snipe_mentions;
		if (C_Theme::Check("Mentions of me##snpm", &mn))
		{
			m_snipe_mentions = mn;
			m_store.Snipe()->SetLogMentions(mn);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_mentions = mn;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		bool wd = m_snipe_watchdog;
		if (C_Theme::Check("Watchdog (roles/nick/timeout/ban/kick)##snpw", &wd))
		{
			m_snipe_watchdog = wd;
			m_store.Snipe()->SetLogWatchdog(wd);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_watchdog = wd;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		bool jn = m_snipe_joins;
		if (C_Theme::Check("Log joins##snpj", &jn))
		{
			m_snipe_joins = jn;
			m_store.Snipe()->SetLogJoins(jn);
			C_Store::S_SnipeCfg cfg = m_store.SnipeCfg();
			cfg.m_joins = jn;
			m_store.SetSnipeCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::EndChild();

		ImGui::BeginChild("snipe_list_head", ImVec2(0, 40), true);
		ImGui::Text("Events (%llu), cache %llu", (unsigned long long)m_store.Snipe()->Events().size(), (unsigned long long)m_store.Snipe()->CachedCount());
		ImGui::SameLine();
		const char* snipe_filters[] = { "All", "Deleted", "Edited", "Ghost", "Mention", "Watchdog", "Join" };
		ImGui::PushItemWidth(120);
		ImGui::Combo("##snipefilter", &m_snipe_filter, snipe_filters, 7);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Clear##snipeclear"))
			m_store.Snipe()->ClearEvents();
		ImGui::SameLine();
		C_Theme::Help("watch list = tracker users + me");
		ImGui::EndChild();

		ImGui::BeginChild("snipe_events", ImVec2(0, 0), true);
		auto events = m_store.Snipe()->Events();
		for (int i = (int)events.size() - 1; i >= 0; i--)
		{
			const S_SnipeEvent& ev = events[i];
			if (m_snipe_filter == 1 && ev.m_kind != "deleted")
				continue;
			if (m_snipe_filter == 2 && ev.m_kind != "edited")
				continue;
			if (m_snipe_filter == 3 && ev.m_kind != "ghost")
				continue;
			if (m_snipe_filter == 4 && ev.m_kind != "mention")
				continue;
			if (m_snipe_filter == 5 && ev.m_kind != "watchdog")
				continue;
			if (m_snipe_filter == 6 && ev.m_kind != "join")
				continue;
			ImVec4 color = ImVec4(0.93f, 0.93f, 0.94f, 1.0f);
			if (ev.m_kind == "ghost")
				color = ImVec4(1.0f, 0.6f, 0.4f, 1.0f);
			else if (ev.m_kind == "mention")
				color = ImVec4(0.55f, 0.75f, 1.0f, 1.0f);
			else if (ev.m_kind == "edited")
				color = ImVec4(1.0f, 0.85f, 0.5f, 1.0f);
			else if (ev.m_kind == "watchdog")
				color = ImVec4(0.85f, 0.55f, 1.0f, 1.0f);
			else if (ev.m_kind == "join")
				color = ImVec4(0.6f, 0.9f, 0.6f, 1.0f);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.55f, 1));
			ImGui::Text("[%s]", TimeString(ev.m_stamp).c_str());
			ImGui::PopStyleColor();
			ImGui::SameLine();
			ImGui::TextColored(color, "[%s]", ev.m_kind.c_str());
			ImGui::TextWrapped("%s", Utf8Cut(ev.m_text, 500).c_str());
			if (ev.m_kind == "deleted" || ev.m_kind == "edited")
			{
				ImGui::SameLine();
				if (ImGui::SmallButton(("Copy##sn" + FormatI64(ev.m_stamp)).c_str()))
					ImGui::SetClipboardText(ev.m_text.c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(("Resend##sn" + FormatI64(ev.m_stamp)).c_str()) && !m_snipe_busy && m_store.Logged())
				{
					S_SnipeMsg cached;
					m_snipe_busy = true;
					std::string chan = ev.m_channel;
					std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
					std::thread([this, client, chan, ev]() {
						client->SendText(chan, ev.m_text, m_dump_status);
						m_snipe_busy = false;
					}).detach();
				}
			}
			ImGui::Separator();
		}
		if (events.empty())
			ImGui::TextDisabled("Nothing yet. Events appear when gateway is live.");
		ImGui::EndChild();
	}

	void C_App::DrawVoice()
	{
		C_Theme::PageTitle("Voice", "presence, soundboard, TTS");
		ImGui::BeginGroup();
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.48f, 0.50f, 0.58f, 1));
		ImGui::TextUnformatted("Run as");
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SameLine();
		DrawAccountPicker("##voicerun", m_voice_account);
		ImGui::EndGroup();
		ImGui::Dummy(ImVec2(0, 2));
		C_Gateway* gw = m_store.Tracker()->Gateway();
		ImGui::BeginChild("voice_state", ImVec2(0, 190), true);
		C_Theme::SectionHeader("Voice");
		C_Theme::Help("Voice manager joins the channel via gateway and keeps it alive. Start Tracker once for gateway.");
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##vpc", "Voice channel id", m_voip_channel, sizeof(m_voip_channel));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::Button(m_voip_on ? "Stop voice" : "Start voice", ImVec2(120, 0)))
		{
			C_Tracker* tracker = m_store.Tracker();
			C_Gateway* gwv = tracker->Gateway();
			m_voip_on = !m_voip_on;
			if (m_voip_on)
			{
				m_voip_state = "starting...";
				std::thread([this, tracker]() {
					C_Gateway* gws = tracker->Gateway();
					while (m_voip_on)
					{
						if (!gws->Running())
							gws->Start();
						if (!gws->WaitLive(8000))
						{
							m_voip_state = "gateway not live (start tracker)";
							for (int left = 0; left < 50 && m_voip_on; left++)
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
							continue;
						}
						std::string channel = Trimmed(m_voip_channel);
						if (channel.empty())
						{
							m_voip_state = "set voice channel id";
							for (int left = 0; left < 50 && m_voip_on; left++)
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
							continue;
						}
						std::string vg, vc;
						gws->SelfVoice(vg, vc);
						if (vc != channel)
						{
							m_voip_state = "joining...";
							gws->SendVoice("", channel, m_voip_mute, m_voip_deaf, m_voip_video, false);
							for (int left = 0; left < 60 && m_voip_on; left++)
							{
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
								gws->SelfVoice(vg, vc);
								if (vc == channel)
									break;
							}
							m_voip_state = (vc == channel) ? "in voice (sitter)" : "join failed";
						}
						else
							m_voip_state = "in voice (sitter)";
						for (int left = 0; left < 100 && m_voip_on; left++)
							std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
				}).detach();
			}
			else
			{
				gwv->SendVoice("", "", m_voip_mute, m_voip_deaf, m_voip_video, false);
				m_voip_state = "stopped";
			}
		}
		ImGui::SameLine();
		ImGui::TextDisabled("%s", m_voip_state.c_str());
		std::string vg, vc;
		gw->SelfVoice(vg, vc);
		ImGui::TextDisabled("state: %s", vc.empty() ? "not in voice" : ("in " + vc).c_str());
		bool deaf = m_voip_deaf;
		if (C_Theme::Check("Fake deafen##vpd", &deaf))
		{
			m_voip_deaf = deaf;
			if (m_voip_on && vc.empty() == false)
				gw->SendVoice("", vc.empty() ? m_voip_channel : vc, m_voip_mute, deaf, m_voip_video, false);
		}
		ImGui::SameLine();
		bool mute = m_voip_mute;
		if (C_Theme::Check("Fake mute##vpm", &mute))
		{
			m_voip_mute = mute;
			if (m_voip_on && vc.empty() == false)
				gw->SendVoice("", vc.empty() ? m_voip_channel : vc, mute, m_voip_deaf, m_voip_video, false);
		}
		ImGui::SameLine();
		bool video = m_voip_video;
		if (C_Theme::Check("Fake video##vpv", &video))
		{
			m_voip_video = video;
			if (m_voip_on && vc.empty() == false)
				gw->SendVoice("", vc.empty() ? m_voip_channel : vc, m_voip_mute, m_voip_deaf, video, false);
		}
		C_Theme::Help("sitter mode: manager re-joins the channel if it drops");
		ImGui::EndChild();

		ImGui::BeginChild("voice_sb", ImVec2(0, 240), true);
		C_Theme::SectionHeader("Soundboard spam");
		auto& entries = m_store.Spammer()->Entries();
		std::vector<const char*> guild_names;
		guild_names.push_back("Pick server");
		std::vector<std::string> guild_keep;
		for (size_t i = 0; i < entries.size(); i++)
			guild_keep.push_back(entries[i].m_guild.m_name);
		for (size_t i = 0; i < guild_keep.size(); i++)
			guild_names.push_back(guild_keep[i].c_str());
		if (m_voip_guild_index >= (int)guild_names.size())
			m_voip_guild_index = 0;
		ImGui::PushItemWidth(180);
		ImGui::Combo("##sbguild", &m_voip_guild_index, guild_names.data(), (int)guild_names.size());
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (m_sb_load_busy)
		{
			ImGui::BeginDisabled();
			ImGui::SmallButton("Loading...");
			ImGui::EndDisabled();
		}
		else if (ImGui::SmallButton("Load sounds##sb"))
		{
			if (m_voip_guild_index > 0 && (size_t)(m_voip_guild_index - 1) < entries.size())
			{
				m_sb_load_busy = true;
				std::string gid = entries[m_voip_guild_index - 1].m_guild.m_id;
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
				std::thread([this, client, gid]() {
					std::vector<S_Sound> out;
					client->FetchSounds(gid, out);
					m_sb_sounds = out;
					m_sb_load_busy = false;
				}).detach();
			}
		}
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##sbc", "Voice channel id", m_sb_channel, sizeof(m_sb_channel));
		ImGui::PopItemWidth();
		C_Theme::SliderInt("Times##sbt", &m_sb_times, 1, 100);
		C_Theme::SliderInt("Delay ms##sbd", &m_sb_delay, 500, 10000);
		ImGui::BeginChild("sb_sounds", ImVec2(0, 80), true);
		for (size_t i = 0; i < m_sb_sounds.size(); i++)
		{
			std::string label = std::string(m_sb_sound_index == (int)i ? "[x] " : "[ ] ") + m_sb_sounds[i].m_name + "##sbs" + m_sb_sounds[i].m_id;
			if (ImGui::SmallButton(label.c_str()))
				m_sb_sound_index = (int)i;
		}
		if (m_sb_sounds.empty())
			ImGui::TextDisabled("No sounds loaded.");
		ImGui::EndChild();
		if (m_sb_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Playing...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%d / %d", m_sb_done.load(), m_sb_total.load());
			ImGui::SameLine();
			if (ImGui::SmallButton("Stop##sb"))
				m_sb_total = m_sb_done.load();
		}
		else if (C_Theme::PrimaryButton("Start sound spam", ImVec2(160, 0)))
		{
			std::string chan = Trimmed(m_sb_channel);
			std::string source_guild;
			std::string sound_id;
			if (m_voip_guild_index > 0 && (size_t)(m_voip_guild_index - 1) < entries.size())
				source_guild = entries[m_voip_guild_index - 1].m_guild.m_id;
			if (m_sb_sound_index >= 0 && (size_t)m_sb_sound_index < m_sb_sounds.size())
				sound_id = m_sb_sounds[m_sb_sound_index].m_id;
			int times = m_sb_times;
			int delay = m_sb_delay;
			if (chan.empty())
				m_sb_error = "Need voice channel id";
			else if (sound_id.empty())
				m_sb_error = "Load sounds and pick one first";
			else
			{
				m_sb_busy = true;
				m_sb_done = 0;
				m_sb_total = times;
				m_sb_error.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
				std::thread([this, client, chan, sound_id, source_guild, times, delay]() {
					int ok = 0;
					for (int i = 0; i < times && m_sb_done.load() < m_sb_total.load(); i++)
					{
						std::string error;
						if (client->PlaySoundboard(chan, sound_id, source_guild, error))
							ok++;
						else
							m_sb_error = error;
						m_sb_done++;
						for (int left = 0; left < delay / 100 && m_sb_done.load() < m_sb_total.load(); left++)
							std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
					if (m_sb_error.empty())
						m_sb_error = "Played " + FormatI32(ok);
					m_sb_busy = false;
				}).detach();
			}
		}
		if (!m_sb_error.empty())
			ImGui::TextDisabled("%s", m_sb_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("voice_tts", ImVec2(0, 240), true);
		C_Theme::SectionHeader("TTS");
		ImGui::PushItemWidth(-1);
		ImGui::InputTextMultiline("##ttstext", m_tts_text, sizeof(m_tts_text), ImVec2(-1, 44));
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(200);
		if (ImGui::Combo("##ttsvoice", &m_tts_voice, [](void* data, int idx) -> const char* {
			auto* v = (std::vector<std::string>*)data;
			return idx >= 0 && (size_t)idx < v->size() ? (*v)[idx].c_str() : "";
		}, (void*)&m_tts_voices, (int)m_tts_voices.size()))
			;
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(110);
		C_Theme::SliderInt("Rate##ttsr", &m_tts_rate, -10, 10);
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(180);
		ImGui::InputTextWithHint("##ttsguild", "Own guild id for soundboard", m_tts_guild, sizeof(m_tts_guild));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(140);
		ImGui::InputTextWithHint("##ttsname", "Sound name", m_tts_name, sizeof(m_tts_name));
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(180);
		ImGui::InputTextWithHint("##ttschan", "Voice channel to play in", m_tts_channel, sizeof(m_tts_channel));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		C_Theme::Check("Play after upload##ttsp", &m_tts_play);
		C_Theme::Help("max 5.2 sec, 512 KiB, wav accepted by upload, ogg is native");
		if (m_tts_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Working...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			C_Theme::Spinner("##ttsspin", 16, 2.5f);
		}
		else if (C_Theme::PrimaryButton("TTS -> soundboard", ImVec2(160, 0)))
		{
			std::string text = Trimmed(m_tts_text);
			std::string guild = Trimmed(m_tts_guild);
			std::string name = Trimmed(m_tts_name);
			std::string chan = Trimmed(m_tts_channel);
			int voice = m_tts_voice;
			int rate = m_tts_rate;
			bool play = m_tts_play;
			if (text.empty())
				m_tts_error = "Empty text";
			else if (guild.empty())
				m_tts_error = "Need own guild id (for upload)";
			else
			{
				m_tts_busy = true;
				m_tts_error.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
				std::thread([this, client, text, guild, name, chan, voice, rate, play]() {
					char temp[MAX_PATH] = {};
					GetTempPathA(MAX_PATH, temp);
					std::string wav = std::string(temp) + "AvirA_sb.wav";
					std::string err;
					Sapi::WavInfo info;
					if (!Sapi::ToWav(text, wav, voice, rate, err) || !Sapi::ReadWav(wav, info, err))
					{
						m_tts_error = "TTS: " + err;
						std::remove(wav.c_str());
						m_tts_busy = false;
						return;
					}
					double dur = Sapi::Duration(info);
					if (dur > 5.2)
						m_tts_error = "Warning: " + FormatI64((i64)(dur * 10)) + "0ms too long for soundboard";
					std::string bytes;
					{
						FILE* f = nullptr;
						if (fopen_s(&f, wav.c_str(), "rb") == 0 && f)
						{
							std::fseek(f, 0, SEEK_END);
							long sz = std::ftell(f);
							std::fseek(f, 0, SEEK_SET);
							bytes.resize((size_t)sz);
							size_t got = std::fread(&bytes[0], 1, bytes.size(), f);
							bytes.resize(got);
							std::fclose(f);
						}
					}
					std::string sid;
					std::string up_err;
					if (client->UploadSoundboard(guild, name.empty() ? "tts" + FormatU64(NowSeconds() % 1000) : name, "data:audio/wav;base64," + Base64Encode(bytes), sid, up_err))
					{
						m_tts_error = "Uploaded " + sid;
						if (play && !chan.empty())
						{
							std::string perr;
							client->PlaySoundboard(chan, sid, guild, perr);
						}
					}
					else
						m_tts_error = "Upload: " + up_err;
					std::remove(wav.c_str());
					m_tts_busy = false;
				}).detach();
			}
		}
		ImGui::SameLine();
		if (C_Theme::PrimaryButton("Voice message -> channel", ImVec2(190, 0)))
		{
			std::string text = Trimmed(m_tts_text);
			std::string chan = Trimmed(m_tts_channel);
			int voice = m_tts_voice;
			int rate = m_tts_rate;
			if (text.empty() || chan.empty())
				m_tts_error = "Need text and channel id";
			else
			{
				m_tts_busy = true;
				m_tts_error.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
				std::thread([this, client, text, chan, voice, rate]() {
					char temp[MAX_PATH] = {};
					GetTempPathA(MAX_PATH, temp);
					std::string wav = std::string(temp) + "AvirA_vm.wav";
					std::string err;
					if (!Sapi::ToWav(text, wav, voice, rate, err))
					{
						m_tts_error = "TTS: " + err;
						m_tts_busy = false;
						return;
					}
					std::string verr, vid;
					if (client->SendVoiceMessage(chan, wav, verr, &vid))
						m_tts_error = "Voice message sent";
					else
						m_tts_error = "Send: " + verr;
					std::remove(wav.c_str());
					m_tts_busy = false;
				}).detach();
			}
		}
		if (!m_tts_error.empty())
			ImGui::TextDisabled("%s", m_tts_error.c_str());
		ImGui::EndChild();

		ImGui::BeginChild("voice_roulette", ImVec2(0, 130), true);
		C_Theme::SectionHeader("Voice roulette");
		C_Theme::Help("Rings the channel until someone joins (any user voice state in the same channel).");
		ImGui::PushItemWidth(220);
		ImGui::InputTextWithHint("##vrc", "Channel id", m_vr_channel, sizeof(m_vr_channel));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##vru", "User ids, empty for all", m_vr_users, sizeof(m_vr_users));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (m_vr_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Ringing...", ImVec2(140, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::SmallButton("Stop##vr"))
				m_vr_stop = true;
			ImGui::TextDisabled("%s", m_vr_status.c_str());
		}
		else if (C_Theme::PrimaryButton("Ring until answered", ImVec2(140, 0)))
		{
			std::string chan = Trimmed(m_vr_channel);
			std::vector<std::string> users = SplitIds(m_vr_users);
			if (chan.empty())
				m_vr_status = "Need channel id";
			else
			{
				m_vr_busy = true;
				m_vr_stop = false;
				m_vr_status = "starting...";
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
				C_Tracker* tracker = m_store.Tracker();
				std::thread([this, client, tracker, chan, users]() {
					C_Gateway* gw = tracker->Gateway();
					if (!gw->Running())
						gw->Start();
					if (!gw->WaitLive(10000))
					{
						m_vr_status = "Gateway not live";
						m_vr_busy = false;
						return;
					}
					gw->SendVoice("", chan, false, false, false, false);
					std::string vg, vc;
					for (int i = 0; i < 50 && vc.empty(); i++)
					{
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
						gw->SelfVoice(vg, vc);
					}
					if (vc != chan)
					{
						gw->SendVoice("", "", false, false, false, false);
						m_vr_status = "Call join failed";
						m_vr_busy = false;
						return;
					}
					int rings = 0;
					while (!m_vr_stop.load())
					{
						std::string user, other_chan;
						gw->OtherVoice(user, other_chan);
						if (other_chan == chan)
						{
							m_vr_status = "Answered by " + user;
							break;
						}
						std::string err;
						client->RingCall(chan, users, err);
						rings++;
						m_vr_status = "Rings: " + FormatI32(rings);
						for (int left = 0; left < 30 && !m_vr_stop.load(); left++)
							std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
					gw->SendVoice("", "", false, false, false, false);
					if (!m_vr_stop.load() && m_vr_status.find("Answered") == std::string::npos)
						m_vr_status = "Stopped after " + FormatI32(rings) + " rings";
					m_vr_busy = false;
				}).detach();
			}
		}
		ImGui::EndChild();
	}

	void C_App::DrawServer()
	{
		C_Theme::PageTitle("Server", "server dump and guild clone");
		ImGui::BeginGroup();
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.48f, 0.50f, 0.58f, 1));
		ImGui::TextUnformatted("Run as");
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SameLine();
		DrawAccountPicker("##serverrun", m_server_account);
		ImGui::EndGroup();
		ImGui::Dummy(ImVec2(0, 2));
		ImGui::BeginChild("server_dump", ImVec2(0, 190), true);
		C_Theme::SectionHeader("Server dump");
		C_Theme::Help("Full dump to txt: roles, channels, emojis, stickers, soundboard, members, channel messages with attachments.");
		auto& entries = m_store.Spammer()->Entries();
		std::vector<const char*> guild_names;
		guild_names.push_back("Pick server");
		std::vector<std::string> guild_keep;
		for (size_t i = 0; i < entries.size(); i++)
			guild_keep.push_back(entries[i].m_guild.m_name);
		for (size_t i = 0; i < guild_keep.size(); i++)
			guild_names.push_back(guild_keep[i].c_str());
		if (m_dump_guild_index >= (int)guild_names.size())
			m_dump_guild_index = 0;
		ImGui::PushItemWidth(200);
		ImGui::Combo("##dumpguild", &m_dump_guild_index, guild_names.data(), (int)guild_names.size());
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(150);
		C_Theme::SliderInt("Pages/channel", &m_dump_pages, 1, 500);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(150);
		C_Theme::SliderInt("Msgs/page", &m_dump_msgs, 10, 100);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		bool dump_all = m_dump_all;
		if (C_Theme::Check("All history##dumpall", &dump_all))
		{
			m_dump_all = dump_all;
			m_store.SetDumpAll(dump_all);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		C_Theme::Help("All history = dump the ENTIRE channel history page by page until the start of the channel, ignoring the pages slider. Deep dumps take a while and produce huge files.");
		if (m_dump_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Dumping...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%s", m_dump_status.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Stop##dump"))
				m_dump_cancel = true;
		}
		else if (C_Theme::PrimaryButton("Dump server", ImVec2(160, 0)))
		{
			if (m_dump_guild_index <= 0 || (size_t)(m_dump_guild_index - 1) >= entries.size())
				m_dump_status = "Pick server first (load servers in Sender)";
			else
			{
				std::string guild = entries[m_dump_guild_index - 1].m_guild.m_id;
				int pages = m_dump_pages;
				int per_page = m_dump_msgs;
				bool all = m_dump_all;
				m_dump_cancel = false;
				m_dump_busy = true;
				m_dump_path.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_server_account);
				std::thread([this, client, guild, pages, per_page, all]() {
					char docs[MAX_PATH] = {};
					std::string dir = ".";
					if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, docs)))
						dir = docs;
					std::string path = dir + "\\AvirA_dump_" + guild + ".txt";
					std::string out = "\xEF\xBB\xBF";
					out += "AvirA server dump " + guild + "\nExported " + TimeString(NowSeconds()) + "\n\n";
					auto set_status = [this](const std::string& s) { m_dump_status = s; };
					set_status("roles...");
					std::vector<S_Role> roles;
					client->FetchRoles(guild, roles);
					out += "--- ROLES (" + FormatU64(roles.size()) + ") ---\n";
					for (size_t i = 0; i < roles.size(); i++)
						out += roles[i].m_id + " " + roles[i].m_name + " color:" + FormatI32(roles[i].m_color) + (roles[i].m_managed ? " managed" : "") + "\n";
					set_status("channels...");
					std::vector<S_Channel> channels;
					client->FetchChannels(guild, channels);
					out += "\n--- CHANNELS (" + FormatU64(channels.size()) + ") ---\n";
					for (size_t i = 0; i < channels.size(); i++)
						out += channels[i].m_id + " [" + C_DiscordClient::KindLabel(channels[i].m_kind) + "] " + channels[i].m_name + "\n";
					set_status("emojis...");
					std::vector<S_GuildEmoji> emojis;
					client->FetchGuildEmojis(guild, emojis);
					out += "\n--- EMOJIS (" + FormatU64(emojis.size()) + ") ---\n";
					for (size_t i = 0; i < emojis.size(); i++)
						out += emojis[i].m_name + ":" + emojis[i].m_id + (emojis[i].m_animated ? " animated" : "") + "\n";
					set_status("stickers...");
					std::vector<S_Sticker> stickers;
					client->FetchStickers(guild, stickers);
					out += "\n--- STICKERS (" + FormatU64(stickers.size()) + ") ---\n";
					for (size_t i = 0; i < stickers.size(); i++)
						out += stickers[i].m_id + " " + stickers[i].m_name + "\n";
					set_status("soundboard...");
					std::vector<S_Sound> sounds;
					client->FetchSounds(guild, sounds);
					out += "\n--- SOUNDBOARD (" + FormatU64(sounds.size()) + ") ---\n";
					for (size_t i = 0; i < sounds.size(); i++)
						out += sounds[i].m_id + " " + sounds[i].m_name + "\n";
					set_status("members...");
					out += "\n--- MEMBERS ---\n";
					std::string after;
					for (int page = 0; page < (all ? 500 : 50); page++)
					{
						std::vector<S_GuildMember> members;
						if (!client->FetchMembersPage(guild, after, members) || members.empty())
							break;
						for (size_t i = 0; i < members.size(); i++)
							out += members[i].m_id + " " + (members[i].m_nick.empty() ? "-" : members[i].m_nick) + (members[i].m_bot ? " [bot]" : "") + " roles: " + (members[i].m_roles.empty() ? "-" : members[i].m_roles.size() > 0 ? FormatU64(members[i].m_roles.size()) : "-") + "\n";
						after = members[members.size() - 1].m_id;
						if (members.size() < 100)
							break;
						std::this_thread::sleep_for(std::chrono::milliseconds(300));
					}
					for (size_t c = 0; c < channels.size(); c++)
					{
						if (channels[c].m_kind != 0 && channels[c].m_kind != 5)
							continue;
						set_status("messages " + channels[c].m_name + " (" + FormatI32((int)(c + 1)) + "/" + FormatI32((int)channels.size()) + ")");
						out += "\n--- MESSAGES #" + channels[c].m_name + " (" + channels[c].m_id + ") ---\n";
						std::string before;
						u64 fetched_total = 0;
						int max_pages = all ? 1000000 : pages;
						for (int page = 0; page < max_pages; page++)
						{
							if (m_dump_cancel.load())
								break;
							std::vector<C_Json> msgs;
							if (!client->FetchMessages(channels[c].m_id, per_page, before, msgs) || msgs.empty())
								break;
							for (int i = (int)msgs.size() - 1; i >= 0; i--)
							{
								const C_Json& msg = msgs[i];
								const C_Json* author = msg.Find("author");
								std::string name = author ? AuthorName(*author) : "user";
								u64 stamp = C_DiscordClient::SnowflakeTime(msg.GetText("id"));
								out += "[" + TimeString(stamp) + "] " + name + ": " + ShortEmojiMarks(msg.GetText("content")) + "\n";
								const C_Json* atts = msg.Find("attachments");
								if (atts && atts->m_type == E_JsonType::List)
								{
									for (size_t k = 0; k < atts->Size(); k++)
										out += "    [file] " + atts->At(k).GetText("url") + "\n";
								}
								const C_Json* embeds = msg.Find("embeds");
								if (embeds && embeds->m_type == E_JsonType::List && embeds->Size() > 0)
									out += "    [embeds: " + FormatU64(embeds->Size()) + "]\n";
								const C_Json* ref = msg.Find("message_reference");
								if (ref)
									out += "    [forward/reply to " + ref->GetText("message_id") + "]\n";
							}
							before = msgs[0].GetText("id");
							fetched_total += msgs.size();
							set_status("messages " + channels[c].m_name + " page " + FormatI32(page + 1) + " (" + FormatU64(fetched_total) + " so far)");
							if (msgs.size() < (size_t)per_page)
								break;
							for (int left = 0; left < 3 && !m_dump_cancel.load(); left++)
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
						}
					}
					FILE* file = nullptr;
					if (fopen_s(&file, path.c_str(), "wb") == 0 && file)
					{
						std::fwrite(out.data(), 1, out.size(), file);
						std::fclose(file);
						m_dump_path = path;
						m_dump_status = "Saved " + FormatU64(roles.size()) + " roles, " + FormatU64(channels.size()) + " channels";
					}
					else
						m_dump_status = "Save failed";
					m_dump_busy = false;
				}).detach();
			}
		}
		if (!m_dump_path.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", m_dump_path.c_str());
		}
		ImGui::EndChild();

		ImGui::BeginChild("server_clone", ImVec2(0, 170), true);
		C_Theme::SectionHeader("Guild clone");
		C_Theme::Help("Copy roles, category/channel layout and emojis from source server into target guild (your own server, needs perms).");
		ImGui::PushItemWidth(200);
		ImGui::Combo("##clonesrc", &m_clone_source_index, guild_names.data(), (int)guild_names.size());
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(200);
		ImGui::InputTextWithHint("##clonetarget", "Target guild id (own server)", m_clone_target, sizeof(m_clone_target));
		ImGui::PopItemWidth();
		C_Theme::Check("Roles##cloner", &m_clone_roles);
		ImGui::SameLine();
		C_Theme::Check("Channels##clonec", &m_clone_channels);
		ImGui::SameLine();
		C_Theme::Check("Emojis##clonee", &m_clone_emojis);
		if (m_clone_busy)
		{
			ImGui::BeginDisabled();
			ImGui::Button("Cloning...", ImVec2(160, 0));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextDisabled("%s", m_clone_status.c_str());
		}
		else if (C_Theme::PrimaryButton("Clone into target", ImVec2(160, 0)))
		{
			if (m_clone_source_index <= 0 || (size_t)(m_clone_source_index - 1) >= entries.size() || Trimmed(m_clone_target).empty())
				m_clone_status = "Pick source server and enter target guild id";
			else
			{
				std::string source = entries[m_clone_source_index - 1].m_guild.m_id;
				std::string target = Trimmed(m_clone_target);
				bool do_roles = m_clone_roles;
				bool do_channels = m_clone_channels;
				bool do_emojis = m_clone_emojis;
				m_clone_busy = true;
				m_clone_status.clear();
				std::shared_ptr<C_DiscordClient> client = ActionClient(m_server_account);
				std::thread([this, client, source, target, do_roles, do_channels, do_emojis]() {
					int made_roles = 0;
					int made_channels = 0;
					int made_emojis = 0;
					std::unordered_map<std::string, std::string> parent_map;
					if (do_roles)
					{
						std::vector<S_Role> roles;
						client->FetchRoles(source, roles);
						for (size_t i = 0; i < roles.size(); i++)
						{
							if (roles[i].m_managed || roles[i].m_name == "@everyone")
								continue;
							std::string id, err;
							if (client->CreateRole(target, roles[i].m_name, roles[i].m_color, id, err))
								made_roles++;
							std::this_thread::sleep_for(std::chrono::milliseconds(250));
						}
						m_clone_status = "Roles " + FormatI32(made_roles);
					}
					if (do_channels)
					{
						std::vector<S_Channel> channels;
						client->FetchChannels(source, channels);
						for (size_t i = 0; i < channels.size(); i++)
						{
							if (channels[i].m_kind == 4)
							{
								std::string id, err;
								if (client->CreateGuildChannel(target, channels[i].m_name, 4, "", id, err))
									parent_map[channels[i].m_id] = id;
								std::this_thread::sleep_for(std::chrono::milliseconds(250));
							}
						}
						for (size_t i = 0; i < channels.size(); i++)
						{
							if (channels[i].m_kind == 0 || channels[i].m_kind == 2)
							{
								std::string parent;
								auto found = parent_map.find(channels[i].m_guild);
								(void)found;
								std::string id, err;
								if (client->CreateGuildChannel(target, channels[i].m_name, channels[i].m_kind, "", id, err))
									made_channels++;
								std::this_thread::sleep_for(std::chrono::milliseconds(250));
							}
						}
						m_clone_status = "Roles " + FormatI32(made_roles) + ", channels " + FormatI32(made_channels);
					}
					if (do_emojis)
					{
						std::vector<S_GuildEmoji> emojis;
						client->FetchGuildEmojis(source, emojis);
						for (size_t i = 0; i < emojis.size() && i < 20; i++)
						{
							std::string url = "https://cdn.discordapp.com/emojis/" + emojis[i].m_id + (emojis[i].m_animated ? ".gif" : ".png") + "?size=128";
							std::string bytes, mime;
							if (client->Http()->GetFull(url, bytes, mime) && !bytes.empty())
							{
								std::string id, err;
								if (client->CreateEmoji(target, emojis[i].m_name, "data:" + (mime.empty() ? "image/png" : mime) + ";base64," + Base64Encode(bytes), id, err))
									made_emojis++;
							}
							std::this_thread::sleep_for(std::chrono::milliseconds(400));
						}
						m_clone_status = "Roles " + FormatI32(made_roles) + ", channels " + FormatI32(made_channels) + ", emojis " + FormatI32(made_emojis);
					}
					if (!do_roles && !do_channels && !do_emojis)
						m_clone_status = "Nothing selected";
					m_clone_busy = false;
				}).detach();
			}
		}
		if (!m_clone_status.empty())
			ImGui::TextDisabled("%s", m_clone_status.c_str());
		ImGui::EndChild();
	}

	void C_App::StartStatusRotator()
	{
		std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
		C_DiscordClient* client = m_store.Client();
		std::thread([this, alive, client]() {
			while (m_rot_status_on && *alive)
			{
				std::vector<std::string> items = SplitRotLines(m_rot_status);
				if (!items.empty())
				{
					m_rot_status_index = (m_rot_status_index + 1) % (int)items.size();
					C_Json st = C_Json::MakeDict();
					st.Set("text", items[m_rot_status_index]);
					C_Json body = C_Json::MakeDict();
					body.Set("custom_status", st);
					std::string err;
					client->PatchSettings(body.Dump(), err);
				}
				for (int left = 0; left < m_rot_status_int && m_rot_status_on && *alive; left++)
					std::this_thread::sleep_for(std::chrono::milliseconds(1000));
			}
		}).detach();
	}

	void C_App::StartActivityRotator()
	{
		std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
		C_Tracker* tracker = m_store.Tracker();
		std::thread([this, alive, tracker]() {
			C_Gateway* gw = tracker->Gateway();
			if (!gw->Running())
				gw->Start();
			gw->WaitLive(10000);
			while (m_rot_act_on && *alive)
			{
				std::vector<std::string> items = SplitRotLines(m_rot_act);
				if (!items.empty())
				{
					m_rot_act_index = (m_rot_act_index + 1) % (int)items.size();
					gw->SendPresence(m_rot_act_type, items[m_rot_act_index]);
				}
				for (int left = 0; left < m_rot_act_int && m_rot_act_on && *alive; left++)
					std::this_thread::sleep_for(std::chrono::milliseconds(1000));
			}
			gw->SendPresence(0, "");
		}).detach();
	}

	void C_App::DrawSettings()
	{
		C_Theme::PageTitle("Settings", "account, theme, rotator, backups");
		ImGui::BeginChild("settings", ImVec2(0, 640), true);
		C_Theme::SectionHeader("About");
		ImGui::TextDisabled("AvirA Discord Tool. Tokens live in your cfg next to the app, nothing sent anywhere except discord.");
		ImGui::TextDisabled("Tracker polls profiles, Sender posts, Cleaner deletes, Automatic replies, Typing holds dots, Hooks spam webhooks.");
		if (ImGui::ColorEdit3("Accent", m_accent))
		{
			C_Theme::m_accent_r = m_accent[0];
			C_Theme::m_accent_g = m_accent[1];
			C_Theme::m_accent_b = m_accent[2];
			C_Theme::Apply();
			m_store.SetAccent(m_accent[0], m_accent[1], m_accent[2]);
			m_store_dirty = true;
		}
		ImGui::Separator();
		ImGui::Text("Accounts (%llu)", (unsigned long long)m_store.Accounts().size());
		ImGui::PushItemWidth(300);
		ImGui::InputTextWithHint("##settingstoken", "Add token", m_settings_token, sizeof(m_settings_token), ImGuiInputTextFlags_Password);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Add token"))
		{
			m_settings_token_error.clear();
			std::string token = Trimmed(m_settings_token);
			if (token.empty())
				m_settings_token_error = "Empty token";
			else
			{
				C_DiscordClient check;
				check.SetToken(token);
				std::string name;
				std::string id;
				if (!check.CheckToken(name, id))
					m_settings_token_error = "Bad token";
				else
				{
					m_store.AddOrUpdateAccount(id, name, token);
					m_store.Save();
					memset(m_settings_token, 0, sizeof(m_settings_token));
				}
			}
		}
		if (!m_settings_token_error.empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", m_settings_token_error.c_str());
		}
		auto accounts = m_store.Accounts();
		for (size_t i = 0; i < accounts.size(); i++)
		{
			ImGui::TextDisabled("%s", accounts[i].m_name.c_str());
			ImGui::SameLine();
			ImGui::TextDisabled("%s", accounts[i].m_id.c_str());
			ImGui::SameLine(ImGui::GetWindowWidth() - 90);
			if (ImGui::SmallButton(("Forget##" + accounts[i].m_id).c_str()))
			{
				bool active = accounts[i].m_id == m_store.MeId();
				m_store.RemoveAccount(accounts[i].m_id);
				m_store.Save();
				if (active)
					Logout();
				break;
			}
		}
		if (accounts.empty())
			ImGui::TextDisabled("No saved accounts yet, login first.");
		ImGui::Separator();
		C_Theme::SectionHeader("LLM usage");
		{
			C_Llm::S_Usage u = m_store.Responder()->Llm().Usage();
			ImGui::TextDisabled("session: %llu requests, %llu ok, %llu failed, %llu chars out | today: %llu ok, %llu failed", (unsigned long long)u.m_req, (unsigned long long)u.m_ok, (unsigned long long)u.m_err, (unsigned long long)u.m_chars, (unsigned long long)u.m_day_ok, (unsigned long long)u.m_day_err);
			ImGui::SameLine();
			if (ImGui::SmallButton("Reset##usage"))
				m_store.Responder()->Llm().UsageReset();
		}
		ImGui::Separator();
		C_Theme::SectionHeader("Profile rotator");
		C_Theme::Help("Custom status and activity rotation via user endpoints and gateway. One entry per line.");
		ImGui::PushItemWidth(-1);
		ImGui::InputTextMultiline("##rotstatus", m_rot_status, sizeof(m_rot_status), ImVec2(-1, 40));
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(120);
		C_Theme::SliderInt("Status sec##rot", &m_rot_status_int, 5, 3600);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (C_Theme::Check("Rotate status##rot", &m_rot_status_on))
		{
			if (m_rot_status_on)
				StartStatusRotator();
			C_Store::S_RotCfg cfg = m_store.RotCfg();
			cfg.m_status = m_rot_status;
			cfg.m_status_int = m_rot_status_int;
			cfg.m_status_on = m_rot_status_on;
			m_store.SetRotCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::SameLine();
		C_Theme::Help("one custom status per line");
		ImGui::PushItemWidth(-1);
		ImGui::InputTextMultiline("##rotact", m_rot_act, sizeof(m_rot_act), ImVec2(-1, 36));
		ImGui::PopItemWidth();
		ImGui::PushItemWidth(120);
		C_Theme::SliderInt("Activity sec##rota", &m_rot_act_int, 5, 3600);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		const char* rot_types[] = { "Playing", "Listening", "Watching", "Streaming" };
		ImGui::PushItemWidth(110);
		ImGui::Combo("##rotacttype", &m_rot_act_type, rot_types, 4);
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (C_Theme::Check("Rotate activity##rota", &m_rot_act_on))
		{
			if (m_rot_act_on)
				StartActivityRotator();
			C_Store::S_RotCfg cfg = m_store.RotCfg();
			cfg.m_act = m_rot_act;
			cfg.m_act_type = m_rot_act_type;
			cfg.m_act_int = m_rot_act_int;
			cfg.m_act_on = m_rot_act_on;
			m_store.SetRotCfg(cfg);
			m_store_dirty = true;
		}
		ImGui::PushItemWidth(240);
		ImGui::InputTextWithHint("##rotbio", "Bio", m_rot_bio, sizeof(m_rot_bio));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		ImGui::PushItemWidth(140);
		ImGui::InputTextWithHint("##rotpron", "Pronouns", m_rot_pron, sizeof(m_rot_pron));
		ImGui::PopItemWidth();
		ImGui::SameLine();
		if (ImGui::SmallButton("Apply bio##rotb") && m_store.Logged())
		{
			m_rot_error.clear();
			C_DiscordClient* client = m_store.Client();
			std::string bio = m_rot_bio;
			std::string pron = m_rot_pron;
			std::thread([this, client, bio, pron]() {
				std::string err;
				if (client->PatchProfile(bio, pron, err))
					m_rot_error = "Profile updated";
				else
					m_rot_error = err;
			}).detach();
		}
		if (!m_rot_error.empty())
			ImGui::TextDisabled("%s", m_rot_error.c_str());
		ImGui::Separator();
		C_Theme::SectionHeader("Config backup");
		C_Theme::Help("Export the whole config to a file or import it back (import needs an app restart).");
		ImGui::SameLine();
		if (ImGui::SmallButton("Export config##cfg") && !m_cfg_busy)
		{
			char dest[MAX_PATH] = {};
			OPENFILENAMEA d = {};
			d.lStructSize = sizeof(d);
			d.lpstrFile = dest;
			d.nMaxFile = MAX_PATH;
			d.lpstrFilter = "Cfg\\0*.cfg\\0All\\0*.*\\0";
			d.nFilterIndex = 1;
			d.Flags = OFN_OVERWRITEPROMPT;
			if (GetSaveFileNameA(&d))
			{
				m_cfg_busy = true;
				std::string from = m_store.ConfigPath();
				std::string to = dest;
				std::thread([this, from, to]() {
					CopyFileA(from.c_str(), to.c_str(), FALSE);
					m_cfg_status = "Exported to " + to;
					m_cfg_busy = false;
				}).detach();
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Import config##cfg") && !m_cfg_busy)
		{
			char src[MAX_PATH] = {};
			OPENFILENAMEA d = {};
			d.lStructSize = sizeof(d);
			d.lpstrFile = src;
			d.nMaxFile = MAX_PATH;
			d.lpstrFilter = "Cfg\\0*.cfg\\0All\\0*.*\\0";
			d.nFilterIndex = 1;
			d.Flags = OFN_FILEMUSTEXIST;
			if (GetOpenFileNameA(&d))
			{
				m_cfg_busy = true;
				std::string from = src;
				std::string to = m_store.ConfigPath();
				std::thread([this, from, to]() {
					CopyFileA(from.c_str(), to.c_str(), FALSE);
					m_cfg_status = "Imported " + from + " - restart the app to apply";
					m_cfg_busy = false;
				}).detach();
			}
		}
		ImGui::SameLine();
		ImGui::TextDisabled("%s", m_cfg_status.c_str());
		ImGui::Separator();
		ImGui::TextDisabled("Config: %s", m_store.ConfigPath().c_str());
		if (ImGui::SmallButton("Forget all accounts and logout"))
		{
			m_store.ClearAccounts();
			m_store.Save();
			Logout();
		}
		ImGui::EndChild();
	}

	void C_App::DrawHeaderBar()
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		float h = 46.0f;
		list->AddRectFilled(wp, ImVec2(wp.x + m_win_size.x, wp.y + h), IM_COL32(13, 12, 19, 255), 10.0f, ImDrawFlags_RoundCornersTop);
		if (g_font_title)
			ImGui::PushFont(g_font_title);
		list->AddText(ImVec2(wp.x + 16.0f, wp.y + (h - ImGui::GetFontSize()) * 0.5f), C_Theme::AccentU32(1.0f), "AvirA");
		if (g_font_title)
			ImGui::PopFont();
		ImGui::SetCursorScreenPos(ImVec2(wp.x, wp.y));
		ImGui::InvisibleButton("##hdrdrag", ImVec2(88.0f, h));
		if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
		{
			ImVec2 d = ImGui::GetIO().MouseDelta;
			m_win_pos = ImVec2(m_win_pos.x + d.x, m_win_pos.y + d.y);
			HWND hwnd = FindWindowA("AvirA Discord Tool", nullptr);
			if (hwnd)
				SetWindowPos(hwnd, nullptr, (int)m_win_pos.x, (int)m_win_pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
		}
		if (m_store.Logged())
		{
			static const char* names[] = { "Tracker", "Snipe", "Sender", "Cleaner", "Automatic", "Typing", "WebHooks", "Checker", "Raid", "Voice", "Server", "Settings" };
			float x = 96.0f;
			for (int i = 0; i < 12; i++)
			{
				ImVec2 ts = ImGui::CalcTextSize(names[i]);
				float bw = ts.x + 22.0f;
				ImGui::SetCursorScreenPos(ImVec2(wp.x + x, wp.y + 5.0f));
				ImGui::PushID(i);
				ImGui::InvisibleButton("##tab", ImVec2(bw, h - 10.0f));
				bool hovered = ImGui::IsItemHovered();
				if (hovered)
					list->AddRectFilled(ImVec2(wp.x + x, wp.y + 5.0f), ImVec2(wp.x + x + bw, wp.y + h - 5.0f), IM_COL32(60, 220, 120, 120), 6.0f);
				if (ImGui::IsItemClicked())
					m_tab = i;
				ImGui::PopID();
				ImVec4 col = m_tab == i ? ImVec4(1, 1, 1, 1) : ImVec4(1, 1, 1, hovered ? 0.75f : 0.45f);
				list->AddText(ImVec2(wp.x + x + 11.0f, wp.y + (h - ts.y) * 0.5f), ImGui::GetColorU32(col), names[i]);
				if (m_tab == i)
					list->AddRectFilled(ImVec2(wp.x + x + 10.0f, wp.y + h - 3.0f), ImVec2(wp.x + x + bw - 10.0f, wp.y + h - 1.0f), C_Theme::AccentU32(1.0f), 2.0f);
				x += bw;
			}
		}
		float bx = m_win_size.x - 64.0f;
		ImGui::SetCursorScreenPos(ImVec2(wp.x + bx, wp.y + 9.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 0.45f));
		if (ImGui::SmallButton("\xE2\x80\x93##winmin"))
			ShowWindow(FindWindowA("AvirA Discord Tool", nullptr), 6);
		ImGui::PopStyleColor();
		ImGui::SameLine(0, 2);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 0.45f));
		if (ImGui::SmallButton("\xC3\x97##winclose"))
			ExitProcess(0);
		ImGui::PopStyleColor();
		list->AddRectFilled(ImVec2(wp.x, wp.y + h - 1.0f), ImVec2(wp.x + m_win_size.x, wp.y + h), ImGui::GetColorU32(ImVec4(1, 1, 1, 0.09f)));
	}

	void C_App::DrawFooterBar()
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		float fh = 30.0f;
		ImVec2 base = ImVec2(wp.x, wp.y + m_win_size.y - fh);
		list->AddRectFilled(base, ImVec2(wp.x + m_win_size.x, wp.y + m_win_size.y), IM_COL32(21, 20, 31, 255), 10.0f, ImDrawFlags_RoundCornersBottom);
		list->AddRectFilled(ImVec2(base.x, base.y), ImVec2(base.x + m_win_size.x, base.y + 1.0f), ImGui::GetColorU32(ImVec4(1, 1, 1, 0.14f)));
		float cy = base.y + fh * 0.5f;
		list->AddCircleFilled(ImVec2(base.x + 22.0f, cy), 9.5f, C_Theme::AccentU32(0.22f), 20);
		list->AddCircle(ImVec2(base.x + 22.0f, cy), 9.5f, C_Theme::AccentU32(0.5f), 20, 1.2f);
		std::string initials = m_store.MeName().empty() ? "?" : m_store.MeName().substr(0, 1);
		for (auto& ch : initials)
			ch = (char)toupper((unsigned char)ch);
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImVec2 ts = ImGui::CalcTextSize(initials.c_str());
		list->AddText(ImVec2(base.x + 22.0f - ts.x * 0.5f, cy - ts.y * 0.5f), ImGui::GetColorU32(ImVec4(1, 1, 1, 1)), initials.c_str());
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SetCursorScreenPos(ImVec2(base.x + 38.0f, cy - ImGui::GetFontSize() * 0.5f));
		ImGui::TextUnformatted(m_store.MeName().c_str());
		ImGui::SameLine(0, 6);
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 0.40f));
		ImGui::Text("/ %s", m_store.MeId().c_str());
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		{
			C_Llm::S_Usage usage = m_store.Responder()->Llm().Usage();
			std::string chip_llm = "llm " + FormatU64(usage.m_day_ok) + " today";
			std::string gw = m_store.Tracker()->GatewayState();
			std::string chip_gw = "gateway " + gw;
			float x1 = m_win_size.x - 26.0f;
			C_Theme::StatusChip(x1, base.y - wp.y + 3.0f, chip_llm.c_str(), 0.62f, 0.55f, 1.0f, false);
			float w1 = ImGui::CalcTextSize(chip_llm.c_str()).x + 26.0f;
			C_Theme::StatusChip(x1 - w1 - 6.0f, base.y - wp.y + 3.0f, chip_gw.c_str(), 0.55f, 0.75f, 1.0f, gw == "live");
		}
	}

	void C_App::DrawResizeGrip()
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		ImGui::SetCursorScreenPos(ImVec2(wp.x + m_win_size.x - 15.0f, wp.y + m_win_size.y - 15.0f));
		ImGui::InvisibleButton("##grip", ImVec2(15, 15));
		bool hovered = ImGui::IsItemHovered();
		bool held = ImGui::IsItemActive();
		if (held)
		{
			ImVec2 d = ImGui::GetIO().MouseDelta;
			m_win_size = ImVec2(m_win_size.x + d.x, m_win_size.y + d.y);
			if (m_win_size.x < 900.0f)
				m_win_size.x = 900.0f;
			if (m_win_size.y < 620.0f)
				m_win_size.y = 620.0f;
			if (m_win_size.x > 1600.0f)
				m_win_size.x = 1600.0f;
			if (m_win_size.y > 1100.0f)
				m_win_size.y = 1100.0f;
			HWND hwnd = FindWindowA("AvirA Discord Tool", nullptr);
			if (hwnd)
				SetWindowPos(hwnd, nullptr, 0, 0, (int)m_win_size.x, (int)m_win_size.y, SWP_NOMOVE | SWP_NOZORDER);
		}
		if (hovered || held)
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
		for (int i = 0; i < 3; i++)
		{
			for (int j = 0; j < 3 - i; j++)
			{
				ImVec2 p(wp.x + m_win_size.x - 5.0f - 4.0f * i, wp.y + m_win_size.y - 5.0f - 4.0f * j);
				list->AddRectFilled(ImVec2(p.x - 1, p.y - 1), p, ImGui::GetColorU32(ImVec4(1, 1, 1, (hovered || held) ? 0.5f : 0.25f)), 1.0f);
			}
		}
	}

	void C_App::Draw()
	{
		u64 active = NowMillis() - m_boot;
		float fade = active < 350 ? (float)active / 350.0f : 1.0f;
		if (m_store_dirty && NowMillis() - m_last_save > 2000)
		{
			m_store.Save();
			m_store_dirty = false;
			m_last_save = NowMillis();
		}
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fade);
		if (m_s2t_cfg.m_auto_start && !m_s2t_auto_done && m_store.Logged() && !m_s2t.Running())
		{
			m_s2t_auto_done = true;
			StartS2t();
		}
		m_s2t.Tick();
		DrawUi();
		ImGui::PopStyleVar();
	}
}
