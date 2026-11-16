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
		std::string Root() const;
		std::string ChatUrl() const;
		std::string ModelsUrl() const;
		std::vector<std::string> Headers() const;
		std::string BuildPayload(const std::string& model, const std::string& system, const std::string& user, bool stream, const std::string& image_data_uri) const;
		bool ChatModel(const std::string& model, const std::string& system, const std::string& user, const std::string& image_data_uri, std::string& out, std::string& error, int attempts);
		void CountReq(bool ok, size_t chars);

		mutable std::mutex m_lock;
		std::string m_base;
		int m_format = 0;
		std::string m_key;
		std::vector<S_LlmModel> m_models;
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
