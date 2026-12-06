#pragma once
#include "Http.hpp"
#include "Json.hpp"

namespace AvirA
{
	struct S_LlmModel
	{
		std::string m_name;
		bool m_on = true;
	};

	struct S_LlmProvider
	{
		std::string m_name;
		std::string m_base;
		int m_format = 0;
		std::string m_key;
		std::vector<S_LlmModel> m_models;
	};

	class C_Llm
	{
	public:
		C_Llm();
		void SetBase(const std::string& base);
		void SetFormat(int format);
		void SetKey(const std::string& key);
		std::string Base() const;
		int Format() const;
		std::string Key() const;

		int AddProvider(const std::string& name = "");
		int DuplicateProvider(size_t index);
		void RemoveProvider(size_t index);
		void RenameProvider(size_t index, const std::string& name);
		bool SetActiveProvider(size_t index);
		int ActiveProvider() const;
		std::vector<S_LlmProvider> Providers() const;
		void SetProviderConfig(size_t index, const std::string& name, const std::string& base, int format, const std::string& key);
		void AddModelAt(size_t index, const std::string& name, bool on);

		int AddModel(const std::string& name);
		void RemoveModel(size_t index);
		void SetModelOn(size_t index, bool value);
		std::vector<S_LlmModel> Models() const;
		size_t EnabledCount() const;
		std::string EnabledNames() const;

		bool Chat(const std::string& system, const std::string& user, std::string& out, std::string& error, std::string* used_model = nullptr, const std::string& image_data_uri = "");
		bool ChatSingle(const std::string& model, const std::string& system, const std::string& user, std::string& out, std::string& error, const std::string& image_data_uri = "");
		bool Test(std::string& status);
		bool FetchModels(std::vector<std::string>& out, std::string& error);
		bool Transcribe(const std::string& bytes, std::string& out, std::string& error);
		bool TranscribeEx(const std::string& bytes, const std::string& mime, const std::string& filename, const std::string& model, const std::string& language, const std::string& prompt, std::string& out, std::string& error);

		struct S_Usage
		{
			u64 m_req = 0;
			u64 m_ok = 0;
			u64 m_err = 0;
			u64 m_chars = 0;
			u64 m_day_ok = 0;
			u64 m_day_err = 0;
			u64 m_day = 0;
		};

		S_Usage Usage() const;
		void UsageReset();

	private:
		S_LlmProvider ActiveProviderCopy() const;
		bool ChatModel(const S_LlmProvider& provider, const std::string& model, const std::string& system, const std::string& user, const std::string& image_data_uri, std::string& out, std::string& error, int attempts);
		void CountReq(bool ok, size_t chars);

		mutable std::mutex m_lock;
		std::vector<S_LlmProvider> m_providers;
		size_t m_active = 0;
		C_Http m_http;
		std::atomic<u64> m_rr = 0;
		std::atomic<u64> m_req = 0;
		std::atomic<u64> m_ok = 0;
		std::atomic<u64> m_err = 0;
		std::atomic<u64> m_chars = 0;
		std::atomic<u64> m_day_ok = 0;
		std::atomic<u64> m_day_err = 0;
		std::atomic<u64> m_day = 0;
	};
}
