#pragma once
#include "AvirA.hpp"
#include "Discord.hpp"
#include "Llm.hpp"
#include <Windows.h>
#include <condition_variable>
#include <deque>
#include <memory>

namespace AvirA
{
	struct S_S2tConfig
	{
		bool m_enabled = false;
		int m_mode = 0;
		bool m_bind = false;
		int m_hotkey = 0x77;
		bool m_ctrl = false;
		bool m_alt = false;
		bool m_shift = false;
		std::string m_device;
		std::string m_language = "ru";
		std::string m_stt_provider;
		std::string m_stt_model = "whisper-1";
		std::string m_llm_model;
		std::string m_prompt = "AvirA, Discord, харнесс, Xivivide, войс, спойлер, болд";
		std::string m_account;
		std::string m_manual_channel;
		bool m_focus_discord = true;
		bool m_punctuation = true;
		bool m_ctrl_enter = false;
		bool m_auto_start = false;
		int m_silence_ms = 650;
		int m_max_ms = 20000;
	};

	struct S_S2tStatus
	{
		bool m_running = false;
		bool m_recording = false;
		bool m_busy = false;
		bool m_audio = false;
		float m_level = 0.0f;
		std::string m_state = "Stopped";
		std::string m_error;
		std::string m_last_text;
		std::string m_last_action;
		std::string m_draft;
		std::string m_guild_id;
		std::string m_guild_name;
		std::string m_channel_id;
		std::string m_channel_name;
		std::string m_hotkey;
		u64 m_stamp = 0;
	};

	class C_S2t
	{
	public:
		C_S2t();
		~C_S2t();

		void LoadConfig();
		void SaveConfig();
		S_S2tConfig Config() const;
		void SetConfig(const S_S2tConfig& cfg);
		std::string ConfigPath() const;

		bool Start(const std::string& token, const std::string& stt_base, int stt_format, const std::string& stt_key, const std::string& stt_model, const std::string& llm_base, int llm_format, const std::string& llm_key, const std::string& llm_model);
		void Stop();
		bool Running() const;
		void Tick();
		S_S2tStatus Status() const;
		void SetError(const std::string& error);
		std::vector<std::pair<std::string, std::string>> Devices();

		void SendDraft();
		void ClearDraft();
		void Undo();
		void RefreshDraft();
		void RefreshChannel();

	private:
		struct S_Segment
		{
			std::vector<float> m_samples;
			int m_rate = 48000;
		};

		void AudioLoop();
		void HookLoop();
		void WorkerLoop();
		void FocusLoop();
		void HandleTranscript(const std::string& text);
		void HandleCommandOrInsert(const std::string& text);
		bool HandleCommand(const std::string& text, bool& handled, std::string& error);
		bool GenerateWithLlm(const std::string& instruction, std::string& out, std::string& error);
		std::string ChatContext();
		bool AppendToDraft(const std::string& text, std::string& error);
		bool ReplaceDraft(const std::string& text, std::string& error);
		bool ReadDraftText(std::string& text, std::string& error);
		bool EnsureDiscord(const char* action, bool click_input, std::string& error);
		void SetStatus(const std::string& state, const std::string& error = "");
		void PushTranscript(const std::string& text);
		void FinalizeSegment();
		void EnqueueSegment(std::vector<float>&& samples, int rate);
		void RefreshChannelNow();
		void SaveConfigLocked();
		std::string StatusHotkey() const;

		static LRESULT CALLBACK HookProc(int code, WPARAM wparam, LPARAM lparam);
		static LRESULT CALLBACK MouseHookProc(int code, WPARAM wparam, LPARAM lparam);
		static C_S2t* s_hook_owner;

		mutable std::mutex m_lock;
		mutable std::recursive_mutex m_action_lock;
		std::mutex m_focus_lock;
		std::mutex m_queue_lock;
		std::condition_variable m_queue_cv;
		S_S2tConfig m_cfg;
		S_S2tStatus m_status;
		C_Llm m_llm;
		C_Llm m_stt;
		C_DiscordClient m_client;
		std::string m_token;
		std::string m_llm_model;
		std::string m_stt_model;
		std::string m_guild_name;
		std::string m_last_channel;
		std::string m_undo;
		std::string m_last_transcript;
		std::vector<std::string> m_segments;
		std::shared_ptr<const S_S2tConfig> m_run_cfg;

		std::atomic<bool> m_running{ false };
		std::atomic<bool> m_hold{ false };
		std::atomic<bool> m_hotkey_down{ false };
		std::atomic<bool> m_segment_dirty{ false };
		std::atomic<float> m_mic_level{ 0.0f };
		std::atomic<int> m_hold_state{ 0 };

		std::thread m_audio_thread;
		std::thread m_hook_thread;
		std::thread m_worker_thread;
		std::thread m_focus_thread;
		DWORD m_hook_tid = 0;
		HHOOK m_hook_handle = nullptr;
		HHOOK m_mouse_hook = nullptr;
		std::deque<S_Segment> m_queue;
		std::vector<float> m_segment;
		int m_segment_rate = 48000;
		int m_silence_frames = 0;
		int m_speech_frames = 0;
		int m_speech_ms = 0;
		int m_voiced_ms = 0;
		bool m_speech_active = false;
		std::vector<std::vector<float>> m_pre_roll;
	};
}
