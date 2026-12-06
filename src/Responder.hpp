#pragma once
#include "Discord.hpp"
#include "Llm.hpp"
#include <memory>
#include <condition_variable>

namespace AvirA
{
	struct S_ResponderLog
	{
		u64 m_stamp = 0;
		std::string m_kind;
		std::string m_text;
	};

	struct S_ResponderAccount
	{
		std::string m_id;
		std::string m_name;
		C_DiscordClient m_client;
	};

	class C_Responder
	{
	public:
		C_Responder();
		void Attach(C_DiscordClient* client);

		void SetInterval(int seconds);
		int Interval() const;
		void SetContext(int count);
		int Context() const;
		void SetCooldown(int seconds);
		int Cooldown() const;
		void SetDelay(int seconds);
		int Delay() const;
		void SetReplyMine(bool value);
		bool ReplyMine() const;
		void SetMentionMe(bool value);
		bool MentionMe() const;
		void SetTypingOn(bool value);
		bool TypingOn() const;
		void SetEnglish(bool value);
		bool English() const;
		void SetAiText(bool value);
		bool AiText() const;
		void SetAggressive(bool value);
		bool Aggressive() const;
		void SetTone(int tone);
		int Tone() const;
		void SetMemOn(bool value);
		bool MemOn() const;
		void SetReadDelay(bool value);
		bool ReadDelay() const;
		void SetSummaryOn(bool value);
		bool SummaryOn() const;

		std::vector<std::pair<std::string, std::string>> MemoryDump() const;
		std::vector<std::pair<std::string, std::string>> SummaryDump() const;
		void RestoreMemory(const std::string& id, const std::string& text);
		void RestoreSummary(const std::string& id, const std::string& text);
		void SetEmojis(bool value);
		bool Emojis() const;
		void SetLowercase(bool value);
		bool Lowercase() const;
		void SetLoose(bool value);
		bool Loose() const;
		void SetVaried(bool value);
		bool Varied() const;
		void SetMirror(bool value);
		bool Mirror() const;
		void SetMinLen(int count);
		int MinLen() const;
		void SetFillSkip(bool value);
		bool FillSkip() const;
		void SetFilterMode(int mode);
		int FilterMode() const;
		void SetFilterIds(const std::vector<std::string>& ids);
		std::vector<std::string> FilterIds() const;
		void SetDmOn(bool value);
		bool DmOn() const;
		void SetJudgeOn(bool value);
		bool JudgeOn() const;
		void SetJudgeModel(const std::string& model);
		std::string JudgeModel() const;
		void SetVisionOn(bool value);
		void SetVoiceOn(bool value);
		bool VoiceOn() const;
		bool VisionOn() const;
		void SetFx(int fx);
		int Fx() const;
		void SetVoiceReply(bool value);
		bool VoiceReply() const;
		void SetRefReply(bool value);
		bool RefReply() const;
		void SetBatchOn(bool value);
		bool BatchOn() const;
		void SetPrompt(const std::string& prompt);
		std::string Prompt() const;
		void SetKeywords(const std::vector<std::string>& keywords);
		std::vector<std::string> Keywords() const;

		void SetIdentity(const std::string& name);
		void SetMyId(const std::string& id);
		void SetAccounts(const std::vector<S_ResponderAccount>& accounts);

		C_Llm& Llm();

		void SetSnapshot(const std::vector<S_Channel>& channels);
		void SetWatch(const std::string& id, bool value);
		bool IsWatched(const std::string& id) const;
		size_t WatchCount() const;
		std::vector<S_Channel> WatchedChannels() const;
		void SetDmWatch(const std::string& id, bool value);
		bool IsDmWatched(const std::string& id) const;
		size_t DmWatchCount() const;
		std::vector<std::string> DmWatchList() const;
		void RefreshDms();
		std::vector<S_Channel> DmList() const;

		void Start();
		void Stop();
		bool Running() const;
		void PollOnce();

		std::vector<S_ResponderLog> Logs() const;
		void ClearLogs();

	private:
		struct S_Settings
		{
			bool m_reply_mine = true;
			bool m_mention_me = true;
			bool m_typing = true;
			bool m_english = false;
			bool m_ai_text = false;
			bool m_aggressive = false;
			bool m_emojis = false;
			bool m_lowercase = false;
			bool m_loose = false;
			bool m_varied = false;
			bool m_mirror = false;
			bool m_fill_skip = true;
			int m_min_len = 0;
			int m_tone = 0;
			bool m_mem_on = false;
			bool m_read_delay = false;
			bool m_summ = false;
			bool m_dm_on = false;
			int m_filter_mode = 0;
			std::vector<std::string> m_filter_ids;
			bool m_judge_on = false;
			std::string m_judge_model;
			bool m_vision_on = false;
			bool m_voice_on = true;
			int m_fx = 0;
			bool m_voice_reply = false;
			bool m_ref_reply = true;
			bool m_batch_on = true;
			std::vector<std::string> m_our_names;
			int m_context = 12;
			int m_cooldown = 4;
			int m_delay = 2;
			std::string m_prompt;
			std::vector<std::string> m_keywords;
		};

		void Worker();
		void ScanChannel(const S_Channel& channel);
		void FlushBatches();
		void HandleTrigger(const S_Channel& channel, const std::vector<C_Json>& items, const std::string& message_id, const C_Json* author, const std::string& author_id, const std::string& reason, const S_Settings& snap, const std::vector<S_ResponderAccount>& writers, const std::string& my_id, std::vector<std::string>& mine, bool loose, bool skip_reply);
		void Emit(const std::string& kind, const std::string& text);
		void SaveMemory(const std::string& id, const std::string& text);
		void SaveSummary(const std::string& id, const std::string& text);
		void SpawnTask(std::function<void()> job);
		void TaskFinished();

		C_DiscordClient* m_client = nullptr;
		C_Llm m_llm;
		mutable std::mutex m_lock;
		mutable std::mutex m_log_lock;
		int m_interval = 6;
		int m_context = 12;
		int m_cooldown = 4;
		int m_delay = 2;
		bool m_reply_mine = true;
		bool m_mention_me = true;
		bool m_typing_on = true;
		bool m_english = false;
		bool m_ai_text = false;
		bool m_aggressive = false;
		bool m_emojis = false;
		bool m_lowercase = false;
		bool m_loose = false;
		bool m_varied = false;
		bool m_mirror = false;
		bool m_fill_skip = true;
		int m_min_len = 0;
		int m_tone = 0;
		bool m_mem_on = false;
		bool m_read_delay = false;
		bool m_summ = false;
		bool m_dm_on = false;
		int m_filter_mode = 0;
		std::vector<std::string> m_filter_ids;
		bool m_judge_on = false;
		std::string m_judge_model;
		bool m_vision_on = false;
		bool m_voice_on = true;
		int m_fx = 0;
		bool m_voice_reply = false;
		bool m_ref_reply = true;
		bool m_batch_on = true;
		std::unordered_map<std::string, std::string> m_memory;
		std::unordered_map<std::string, std::string> m_summaries;
		std::unordered_set<std::string> m_summ_busy;
		struct S_Batch
		{
			std::vector<C_Json> m_items;
			std::vector<std::string> m_ids;
			std::string m_channel_name;
			std::string m_reason;
			bool m_loose = false;
			bool m_skip = false;
			S_Settings m_snap;
			u64 m_updated = 0;
		};
		std::unordered_map<std::string, S_Batch> m_batches;
		std::unordered_map<std::string, u64> m_last_mem;
		std::string m_prompt;
		std::vector<std::string> m_keywords;
		std::string m_my_id;
		std::string m_my_name;
		std::vector<S_ResponderAccount> m_accts;
		std::vector<S_Channel> m_snapshot;
		std::vector<std::string> m_watch;
		std::unordered_set<std::string> m_dm_watch;
		std::vector<S_Channel> m_dm_list;
		std::unordered_map<std::string, std::string> m_seen;
		std::unordered_map<std::string, std::vector<std::string>> m_mine;
		std::unordered_map<std::string, u64> m_last_reply;
		std::unordered_map<std::string, u64> m_partners;
		std::unordered_map<std::string, std::vector<std::string>> m_recent;
		std::atomic<int> m_active = 0;
		std::mutex m_task_lock;
		std::condition_variable m_task_cv;
		int m_tasks = 0;
		std::vector<S_ResponderLog> m_logs;
		std::thread m_thread;
		std::atomic<bool> m_running = false;
		std::atomic<bool> m_polling = false;
		std::shared_ptr<std::atomic<bool>> m_alive;
		std::atomic<u64> m_started_ms = 0;
		u64 m_writer_rr = 0;
	};
}
