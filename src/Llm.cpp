#include "Llm.hpp"
#include <Windows.h>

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

	static std::string ErrorBody(const S_HttpResult& result)
	{
		if (!result.m_body.empty())
		{
			C_Json root = C_Json::Parse(result.m_body);
			const C_Json* err = root.Find("error");
			if (err)
			{
				if (err->m_type == E_JsonType::Text && !err->m_text.empty())
					return err->m_text;
				std::string message = err->GetText("message");
				if (!message.empty())
					return message;
			}
			std::string message = root.GetText("message");
			if (!message.empty())
				return message;
			if (root.m_type == E_JsonType::Text && !root.m_text.empty())
				return root.m_text;
			return CutText(result.m_body, 200);
		}
		return result.m_error.empty() ? ("HTTP " + FormatI32(result.m_status)) : result.m_error;
	}

	static std::string ContentOf(const C_Json& root, int format)
	{
		const C_Json* choices = root.Find("choices");
		if (format != 1 && choices && choices->m_type == E_JsonType::List && choices->Size() > 0)
		{
			const C_Json& item = choices->At(0);
			const C_Json* message = item.Find("message");
			if (!message)
				return "";
			const C_Json* content = message->Find("content");
			if (content && content->m_type == E_JsonType::Text)
				return content->m_text;
			if (content && content->m_type == E_JsonType::List)
			{
				std::string joined;
				for (size_t i = 0; i < content->Size(); i++)
					joined += content->At(i).GetText("text");
				return joined;
			}
			return "";
		}
		const C_Json* content = root.Find("content");
		if (content && content->m_type == E_JsonType::List)
		{
			std::string joined;
			for (size_t i = 0; i < content->Size(); i++)
				joined += content->At(i).GetText("text");
			return joined;
		}
		if (content && content->m_type == E_JsonType::Text)
			return content->m_text;
		return "";
	}

	static std::string ReasoningOf(const C_Json& root)
	{
		const C_Json* choices = root.Find("choices");
		if (choices && choices->m_type == E_JsonType::List && choices->Size() > 0)
		{
			const C_Json& item = choices->At(0);
			const C_Json* message = item.Find("message");
			if (message)
			{
				std::string text = message->GetText("reasoning_content");
				if (text.empty())
					text = message->GetText("reasoning");
				return text;
			}
		}
		return "";
	}

	static std::string StripThinking(const std::string& text)
	{
		size_t open = text.find("<think>");
		if (open == std::string::npos)
			return text;
		size_t close = text.find("</think>", open);
		if (close == std::string::npos)
			return Trimmed(text.substr(0, open));
		return text.substr(0, open) + text.substr(close + 8);
	}

	static int RetryWaitMs(const std::string& body)
	{
		double wait = 0.8;
		if (!body.empty())
		{
			C_Json root = C_Json::Parse(body);
			const C_Json* found = root.Find("retry_after");
			if (found && found->m_type == E_JsonType::Number && found->m_number > 0)
				wait = found->m_number;
		}
		if (wait < 0.1)
			wait = 0.6;
		if (wait > 1.5)
			wait = 1.5;
		return (int)(wait * 1000);
	}

	static void FeedSse(const std::string& line, std::string& acc, std::string& think, int format)
	{
		if (line.rfind("data:", 0) != 0)
			return;
		std::string data = Trimmed(line.substr(5));
		if (data.empty() || data == "[DONE]")
			return;
		C_Json root = C_Json::Parse(data);
		if (format == 1)
		{
			if (root.GetText("type") == "content_block_delta")
			{
				const C_Json* delta = root.Find("delta");
				if (delta)
				{
					std::string text = delta->GetText("text");
					if (!text.empty())
						acc += text;
				}
			}
			return;
		}
		const C_Json* choices = root.Find("choices");
		if (choices && choices->m_type == E_JsonType::List && choices->Size() > 0)
		{
			const C_Json& item = choices->At(0);
			const C_Json* delta = item.Find("delta");
			if (!delta)
				return;
			std::string text = delta->GetText("content");
			if (!text.empty())
				acc += text;
			std::string reasoning = delta->GetText("reasoning_content");
			if (reasoning.empty())
				reasoning = delta->GetText("reasoning");
			if (!reasoning.empty())
				think += reasoning;
		}
	}

	static bool CleanModelName(const std::string& name, std::string& out)
	{
		out = Trimmed(name);
		if (out.empty() || out.size() > 120 || out.find('\x1F') != std::string::npos)
			return false;
		if (out.rfind("models/", 0) == 0)
			out = out.substr(7);
		return !out.empty();
	}

	static bool ProviderNameTaken(const std::vector<S_LlmProvider>& providers, const std::string& name)
	{
		for (size_t i = 0; i < providers.size(); i++)
		{
			if (providers[i].m_name == name)
				return true;
		}
		return false;
	}

	static std::string UniqueProviderName(const std::vector<S_LlmProvider>& providers, const std::string& wanted)
	{
		std::string base = Trimmed(wanted);
		if (base.size() > 63)
			base = base.substr(0, 63);
		if (base.empty())
			base = "Provider";
		if (!ProviderNameTaken(providers, base))
			return base;
		for (int n = 2; n < 1000; n++)
		{
			std::string candidate = base + " " + FormatI32(n);
			if (!ProviderNameTaken(providers, candidate))
				return candidate;
		}
		return base;
	}

	C_Llm::C_Llm()
	{
		m_http.SetRecvTimeout(45000);
		S_LlmProvider provider;
		provider.m_name = "Default";
		m_providers.push_back(provider);
	}

	void C_Llm::SetBase(const std::string& base)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active < m_providers.size())
			m_providers[m_active].m_base = Trimmed(base);
	}

	void C_Llm::SetFormat(int format)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active < m_providers.size())
			m_providers[m_active].m_format = format == 1 ? 1 : 0;
	}

	void C_Llm::SetKey(const std::string& key)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active < m_providers.size())
			m_providers[m_active].m_key = Trimmed(key);
	}

	std::string C_Llm::Base() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_active < m_providers.size() ? m_providers[m_active].m_base : "";
	}

	int C_Llm::Format() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_active < m_providers.size() ? m_providers[m_active].m_format : 0;
	}

	std::string C_Llm::Key() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_active < m_providers.size() ? m_providers[m_active].m_key : "";
	}

	int C_Llm::AddProvider(const std::string& name)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_providers.size() >= 12)
			return -1;
		S_LlmProvider provider;
		provider.m_name = UniqueProviderName(m_providers, name);
		m_providers.push_back(provider);
		return (int)m_providers.size() - 1;
	}

	int C_Llm::DuplicateProvider(size_t index)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= m_providers.size() || m_providers.size() >= 12)
			return -1;
		S_LlmProvider copy = m_providers[index];
		copy.m_name = UniqueProviderName(m_providers, copy.m_name.empty() ? "Provider copy" : copy.m_name + " copy");
		m_providers.push_back(copy);
		return (int)m_providers.size() - 1;
	}

	void C_Llm::RemoveProvider(size_t index)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= m_providers.size())
			return;
		m_providers.erase(m_providers.begin() + index);
		if (m_providers.empty())
		{
			S_LlmProvider provider;
			provider.m_name = "Default";
			m_providers.push_back(provider);
		}
		if (m_active > index)
			m_active--;
		if (m_active >= m_providers.size())
			m_active = m_providers.size() - 1;
	}

	void C_Llm::RenameProvider(size_t index, const std::string& name)
	{
		std::string clean = Trimmed(name);
		if (clean.empty() || clean.size() > 63 || clean.find('\x1F') != std::string::npos)
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= m_providers.size())
			return;
		m_providers[index].m_name = clean;
	}

	bool C_Llm::SetActiveProvider(size_t index)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= m_providers.size())
			return false;
		m_active = index;
		return true;
	}

	int C_Llm::ActiveProvider() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return (int)m_active;
	}

	std::vector<S_LlmProvider> C_Llm::Providers() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_providers;
	}

	void C_Llm::SetProviderConfig(size_t index, const std::string& name, const std::string& base, int format, const std::string& key)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= 12)
			return;
		while (m_providers.size() <= index)
		{
			S_LlmProvider provider;
			provider.m_name = "Provider " + FormatI32((int)m_providers.size() + 1);
			m_providers.push_back(provider);
		}
		std::string clean = Trimmed(name);
		if (!clean.empty() && clean.size() <= 63 && clean.find('\x1F') == std::string::npos)
			m_providers[index].m_name = clean;
		m_providers[index].m_base = Trimmed(base);
		m_providers[index].m_format = format == 1 ? 1 : 0;
		m_providers[index].m_key = Trimmed(key);
	}

	void C_Llm::AddModelAt(size_t index, const std::string& name, bool on)
	{
		std::string clean;
		if (!CleanModelName(name, clean))
			return;
		std::lock_guard<std::mutex> guard(m_lock);
		if (index >= m_providers.size())
			return;
		std::vector<S_LlmModel>& models = m_providers[index].m_models;
		for (size_t i = 0; i < models.size(); i++)
		{
			if (models[i].m_name == clean)
			{
				models[i].m_on = on;
				return;
			}
		}
		if (models.size() >= 30)
			return;
		S_LlmModel item;
		item.m_name = clean;
		item.m_on = on;
		models.push_back(item);
	}

	int C_Llm::AddModel(const std::string& name)
	{
		std::string clean;
		if (!CleanModelName(name, clean))
			return -1;
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active >= m_providers.size())
			return -1;
		std::vector<S_LlmModel>& models = m_providers[m_active].m_models;
		for (size_t i = 0; i < models.size(); i++)
		{
			if (models[i].m_name == clean)
				return (int)i;
		}
		if (models.size() >= 30)
			return -1;
		S_LlmModel item;
		item.m_name = clean;
		item.m_on = true;
		models.push_back(item);
		return (int)models.size() - 1;
	}

	void C_Llm::RemoveModel(size_t index)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active < m_providers.size() && index < m_providers[m_active].m_models.size())
			m_providers[m_active].m_models.erase(m_providers[m_active].m_models.begin() + index);
	}

	void C_Llm::SetModelOn(size_t index, bool value)
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_active < m_providers.size() && index < m_providers[m_active].m_models.size())
			m_providers[m_active].m_models[index].m_on = value;
	}

	std::vector<S_LlmModel> C_Llm::Models() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		return m_active < m_providers.size() ? m_providers[m_active].m_models : std::vector<S_LlmModel>();
	}

	size_t C_Llm::EnabledCount() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		size_t count = 0;
		if (m_active >= m_providers.size())
			return 0;
		for (size_t i = 0; i < m_providers[m_active].m_models.size(); i++)
		{
			if (m_providers[m_active].m_models[i].m_on)
				count++;
		}
		return count;
	}

	std::string C_Llm::EnabledNames() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		std::string out;
		if (m_active >= m_providers.size())
			return out;
		for (size_t i = 0; i < m_providers[m_active].m_models.size(); i++)
		{
			if (!m_providers[m_active].m_models[i].m_on)
				continue;
			if (!out.empty())
				out += ", ";
			out += m_providers[m_active].m_models[i].m_name;
		}
		return out;
	}

	S_LlmProvider C_Llm::ActiveProviderCopy() const
	{
		std::lock_guard<std::mutex> guard(m_lock);
		if (m_providers.empty())
			return S_LlmProvider();
		size_t index = m_active < m_providers.size() ? m_active : 0;
		return m_providers[index];
	}

	static std::string RootOf(const std::string& base)
	{
		std::string out = Trimmed(base);
		if (out.empty())
			return "";
		if (out.find("://") == std::string::npos)
			out = "https://" + out;
		while (out.size() > 1 && out.back() == '/')
			out.pop_back();
		return out;
	}

	static std::string AudioUrlOf(const S_LlmProvider& provider)
	{
		std::string base = RootOf(provider.m_base);
		if (base.empty()) return "";
		bool v1 = base.size() >= 3 && base.compare(base.size() - 3, 3, "/v1") == 0;
		return base + (v1 ? "/audio/transcriptions" : "/v1/audio/transcriptions");
	}

	static std::string ChatUrlOf(const S_LlmProvider& provider)
	{
		std::string base = RootOf(provider.m_base);
		if (base.empty())
			return "";
		bool v1 = base.size() >= 3 && base.compare(base.size() - 3, 3, "/v1") == 0;
		if (provider.m_format == 1)
			return base + (v1 ? "/messages" : "/v1/messages");
		return base + (v1 ? "/chat/completions" : "/v1/chat/completions");
	}

	static std::string ModelsUrlOf(const S_LlmProvider& provider)
	{
		std::string base = RootOf(provider.m_base);
		if (base.empty())
			return "";
		bool v1 = base.size() >= 3 && base.compare(base.size() - 3, 3, "/v1") == 0;
		return base + (v1 ? "/models" : "/v1/models");
	}

	static std::vector<std::string> HeadersOf(const S_LlmProvider& provider)
	{
		std::vector<std::string> out;
		std::string key = Trimmed(provider.m_key);
		if (provider.m_format == 1)
		{
			if (!key.empty())
				out.push_back("x-api-key: " + key);
			out.push_back("anthropic-version: 2023-06-01");
		}
		else if (!key.empty())
		{
			out.push_back("Authorization: Bearer " + key);
		}
		return out;
	}

	static std::string BuildPayloadOf(const S_LlmProvider& provider, const std::string& model, const std::string& system, const std::string& user, bool stream, const std::string& image_data_uri)
	{
		C_Json body = C_Json::MakeDict();
		body.Set("model", model);
		body.Set("max_tokens", 1024);
		body.Set("temperature", 0.8);
		bool has_image = !image_data_uri.empty();
		C_Json messages = C_Json::MakeList();
		if (provider.m_format == 1)
		{
			body.Set("system", system);
			C_Json item = C_Json::MakeDict();
			item.Set("role", "user");
			if (has_image)
			{
				C_Json parts = C_Json::MakeList();
				C_Json tp = C_Json::MakeDict();
				tp.Set("type", "text");
				tp.Set("text", user);
				parts.Push(tp);
				C_Json im = C_Json::MakeDict();
				im.Set("type", "image");
				C_Json src = C_Json::MakeDict();
				src.Set("type", "base64");
				std::string uri = image_data_uri;
				size_t comma = uri.find(',');
				size_t semi = uri.find(';');
				if (semi != std::string::npos && comma != std::string::npos && semi < comma)
					src.Set("media_type", uri.substr(semi + 1, comma - semi - 1));
				else
					src.Set("media_type", "image/png");
				src.Set("data", comma == std::string::npos ? uri : uri.substr(comma + 1));
				im.Set("source", src);
				parts.Push(im);
				item.Set("content", parts);
			}
			else
				item.Set("content", user);
			messages.Push(item);
			body.Set("messages", messages);
			body.Set("stream", stream);
		}
		else
		{
			body.Set("stream", stream);
			C_Json sys = C_Json::MakeDict();
			sys.Set("role", "system");
			sys.Set("content", system);
			messages.Push(sys);
			C_Json item = C_Json::MakeDict();
			item.Set("role", "user");
			if (has_image)
			{
				C_Json parts = C_Json::MakeList();
				C_Json tp = C_Json::MakeDict();
				tp.Set("type", "text");
				tp.Set("text", user);
				parts.Push(tp);
				C_Json im = C_Json::MakeDict();
				im.Set("type", "image_url");
				C_Json inner = C_Json::MakeDict();
				inner.Set("url", image_data_uri);
				im.Set("image_url", inner);
				parts.Push(im);
				item.Set("content", parts);
			}
			else
				item.Set("content", user);
			messages.Push(item);
			body.Set("messages", messages);
		}
		return body.Dump();
	}

	bool C_Llm::ChatModel(const S_LlmProvider& provider, const std::string& model, const std::string& system, const std::string& user, const std::string& image_data_uri, std::string& out, std::string& error, int attempts)
	{
		out.clear();
		error.clear();
		int format = provider.m_format;
		if (RootOf(provider.m_base).empty())
		{
			error = "Base url is empty";
			return false;
		}
		std::string url = ChatUrlOf(provider);
		std::vector<std::string> head = HeadersOf(provider);
		bool stream = true;
		std::string last_error;
		int wait_ms = 0;
		for (int attempt = 0; attempt < attempts; attempt++)
		{
			if (attempt)
				std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms ? wait_ms : (attempt == 1 ? 400 : 900)));
			wait_ms = 0;
			std::string acc;
			std::string think;
			std::string sse;
			auto on_chunk = [&](const std::string& part) {
				sse += part;
				size_t at = 0;
				while (true)
				{
					size_t nl = sse.find('\n', at);
					if (nl == std::string::npos)
						break;
					FeedSse(Trimmed(sse.substr(at, nl - at)), acc, think, format);
					at = nl + 1;
				}
				sse.erase(0, at);
			};
			S_HttpResult result = m_http.PostJsonStream(url, BuildPayloadOf(provider, model, system, user, stream, image_data_uri), head, on_chunk);
			if (!result.m_ok)
			{
				last_error = model + ": " + ErrorBody(result);
				if (result.m_status == 400 && result.m_body.find("stream") != std::string::npos && stream)
				{
					stream = false;
					continue;
				}
				bool retryable = result.m_status == 0 || result.m_status == 429 || result.m_status >= 500;
				if (!retryable || attempt == attempts - 1)
					break;
				wait_ms = RetryWaitMs(result.m_body);
				continue;
			}
			std::string text = Trimmed(StripThinking(acc));
			if (text.empty() && format != 1)
			{
				C_Json root = C_Json::Parse(result.m_body);
				text = Trimmed(StripThinking(ContentOf(root, format)));
				if (text.empty())
					text = Trimmed(StripThinking(ReasoningOf(root)));
			}
			if (text.empty())
			{
				last_error = model + ": empty response";
				continue;
			}
			out = text;
			return true;
		}
		error = last_error;
		return false;
	}

	void C_Llm::CountReq(bool ok, size_t chars)
	{
		u64 today = NowSeconds() / 86400;
		if (m_day.load() != today)
		{
			m_day.store(today);
			m_day_ok.store(0);
			m_day_err.store(0);
		}
		m_req++;
		if (ok)
		{
			m_ok++;
			m_day_ok++;
			m_chars += chars;
		}
		else
		{
			m_err++;
			m_day_err++;
		}
	}

	C_Llm::S_Usage C_Llm::Usage() const
	{
		S_Usage out;
		out.m_req = m_req.load();
		out.m_ok = m_ok.load();
		out.m_err = m_err.load();
		out.m_chars = m_chars.load();
		out.m_day_ok = m_day_ok.load();
		out.m_day_err = m_day_err.load();
		out.m_day = m_day.load();
		return out;
	}

	void C_Llm::UsageReset()
	{
		m_req.store(0);
		m_ok.store(0);
		m_err.store(0);
		m_chars.store(0);
		m_day_ok.store(0);
		m_day_err.store(0);
		m_day.store(NowSeconds() / 86400);
	}

	bool C_Llm::Chat(const std::string& system, const std::string& user, std::string& out, std::string& error, std::string* used_model, const std::string& image_data_uri)
	{
		out.clear();
		error.clear();
		if (used_model)
			used_model->clear();
		S_LlmProvider provider = ActiveProviderCopy();
		std::vector<std::string> enabled;
		for (size_t i = 0; i < provider.m_models.size(); i++)
		{
			if (provider.m_models[i].m_on)
				enabled.push_back(provider.m_models[i].m_name);
		}
		if (enabled.empty())
		{
			error = "No enabled models";
			CountReq(false, 0);
			return false;
		}
		u64 start = (u64)(m_rr++ % enabled.size());
		for (size_t n = 0; n < enabled.size(); n++)
		{
			std::string model = enabled[(start + n) % enabled.size()];
			if (ChatModel(provider, model, system, user, image_data_uri, out, error, 3))
			{
				CountReq(true, out.size());
				if (used_model)
					*used_model = model;
				return true;
			}
		}
		CountReq(false, 0);
		return false;
	}

	bool C_Llm::ChatSingle(const std::string& model, const std::string& system, const std::string& user, std::string& out, std::string& error, const std::string& image_data_uri)
	{
		out.clear();
		error.clear();
		S_LlmProvider provider = ActiveProviderCopy();
		bool ok = ChatModel(provider, model, system, user, image_data_uri, out, error, 2);
		CountReq(ok, ok ? out.size() : 0);
		return ok;
	}

	bool C_Llm::Transcribe(const std::string& bytes, std::string& out, std::string& error)
	{
		return TranscribeEx(bytes, "audio/ogg", "voice-message.ogg", "whisper-1", "", "", out, error);
	}

	bool C_Llm::TranscribeEx(const std::string& bytes, const std::string& mime, const std::string& filename, const std::string& model, const std::string& language, const std::string& prompt, std::string& out, std::string& error)
	{
		out.clear();
		error.clear();
		if (bytes.empty())
		{
			error = "transcribe: empty audio";
			return false;
		}
		S_LlmProvider provider = ActiveProviderCopy();
		if (RootOf(provider.m_base).empty())
		{
			error = "Base url is empty";
			return false;
		}
		std::string clean_mime = mime.empty() ? "audio/ogg" : mime;
		std::string clean_name = filename.empty() ? "voice-message.ogg" : filename;
		std::string clean_model = model.empty() ? "whisper-1" : model;
		if (clean_model == "whisper-1")
		{
			if (provider.m_base.find("groq.com") != std::string::npos)
				clean_model = "whisper-large-v3-turbo";
			else if (provider.m_base.find("openrouter.ai") != std::string::npos)
				clean_model = "openai/whisper-1";
		}
		std::string boundary = "AvirA" + FormatU64(NowSeconds()) + FormatU64(NowMillis() % 1000000);
		std::string body;
		body += "--" + boundary + "\r\n";
		body += "Content-Disposition: form-data; name=\"file\"; filename=\"" + clean_name + "\"\r\n";
		body += "Content-Type: " + clean_mime + "\r\n\r\n";
		body += bytes;
		body += "\r\n";
		body += "--" + boundary + "\r\n";
		body += "Content-Disposition: form-data; name=\"model\"\r\n\r\n";
		body += clean_model + "\r\n";
		if (!language.empty() && language != "auto")
		{
			body += "--" + boundary + "\r\n";
			body += "Content-Disposition: form-data; name=\"language\"\r\n\r\n";
			body += language + "\r\n";
		}
		if (!prompt.empty())
		{
			body += "--" + boundary + "\r\n";
			body += "Content-Disposition: form-data; name=\"prompt\"\r\n\r\n";
			body += prompt + "\r\n";
		}
		body += "--" + boundary + "\r\n";
		body += "Content-Disposition: form-data; name=\"response_format\"\r\n\r\n";
		body += "json\r\n";
		body += "--" + boundary + "--\r\n";
		S_HttpResult result = m_http.PostRawFull(AudioUrlOf(provider), body, "multipart/form-data; boundary=" + boundary, HeadersOf(provider));
		if (!result.m_ok)
		{
			error = "transcribe: " + (result.m_error.empty() ? ErrorBody(result) : result.m_error);
			if (result.m_status == 401) error += " (invalid speech API key)";
			else if (result.m_status == 402) error += " (speech provider requires paid audio credit)";
			else if (result.m_status == 404) error += " (speech model or endpoint not found)";
			CountReq(false, 0);
			return false;
		}
		C_Json answer = C_Json::Parse(result.m_body);
		out = Trimmed(answer.GetText("text"));
		if (out.empty())
		{
			error = "transcribe: empty result";
			CountReq(false, 0);
			return false;
		}
		CountReq(true, out.size());
		return true;
	}

	bool C_Llm::Test(std::string& status)
	{
		status.clear();
		std::string out;
		std::string error;
		std::string model;
		u64 t0 = NowMillis();
		if (!Chat("You are a connectivity test.", "Reply with the single word: pong", out, error, &model))
		{
			status = error;
			return false;
		}
		status = "OK " + FormatU64(NowMillis() - t0) + "ms  " + model + "  " + CutText(out, 40);
		return true;
	}

	bool C_Llm::FetchModels(std::vector<std::string>& out, std::string& error)
	{
		out.clear();
		error.clear();
		S_LlmProvider provider = ActiveProviderCopy();
		if (RootOf(provider.m_base).empty())
		{
			error = "Base url is empty";
			return false;
		}
		S_HttpResult result = m_http.GetHeaders(ModelsUrlOf(provider), HeadersOf(provider));
		if (!result.m_ok)
		{
			error = ErrorBody(result);
			return false;
		}
		C_Json root = C_Json::Parse(result.m_body);
		const C_Json* list = root.Find("data");
		if ((!list || list->m_type != E_JsonType::List))
			list = root.Find("models");
		if (!list || list->m_type != E_JsonType::List)
		{
			error = "Unexpected response";
			return false;
		}
		for (size_t i = 0; i < list->Size() && out.size() < 100; i++)
		{
			const C_Json& item = list->At(i);
			std::string id = item.GetText("id");
			if (id.empty() && item.m_type == E_JsonType::Text)
				id = item.m_text;
			if (!id.empty())
				out.push_back(id);
		}
		std::sort(out.begin(), out.end());
		if (out.empty())
		{
			error = "No models returned";
			return false;
		}
		return true;
	}
}
