#include "Http.hpp"
#include <Windows.h>
#include <winhttp.h>

namespace AvirA
{
	struct S_HttpSession
	{
		std::mutex m_lock;
		HINTERNET m_session = nullptr;
		HINTERNET m_connect = nullptr;
		std::string m_connect_key;
	};

	static HINTERNET GlobalWinSession()
	{
		static HINTERNET session = WinHttpOpen(L"AvirA-Discord-Tool/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
		return session;
	}

	static bool IsDiscordHost(const std::string& host)
	{
		std::string name = host;
		for (size_t i = 0; i < name.size(); i++)
		{
			if (name[i] >= 'A' && name[i] <= 'Z')
				name[i] = (char)(name[i] - 'A' + 'a');
		}
		const char* tails[] = { "discord.com", "discordapp.com", "discordapp.net", "discord.gg" };
		for (size_t i = 0; i < 4; i++)
		{
			std::string tail = tails[i];
			if (name == tail)
				return true;
			if (name.size() > tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0 && name[name.size() - tail.size() - 1] == '.')
				return true;
		}
		return false;
	}

	C_Http::C_Http()
	{
		m_state = std::make_shared<S_HttpSession>();
	}

	C_Http::~C_Http()
	{
		m_state.reset();
	}

	void C_Http::SetToken(const std::string& token)
	{
		m_token = Trimmed(token);
	}

	void C_Http::SetSite(const std::string& referer, const std::string& title)
	{
		m_referer = Trimmed(referer);
		m_title = Trimmed(title);
	}

	void C_Http::SetBase(const std::string& base)
	{
		m_base = base;
	}

	void C_Http::SetRecvTimeout(int ms)
	{
		m_recv_timeout = ms > 5000 ? ms : 5000;
	}

	void C_Http::ClearToken()
	{
		m_token.clear();
	}

	std::string C_Http::MimeFor(const std::string& path)
	{
		size_t dot = path.find_last_of('.');
		std::string ext;
		if (dot != std::string::npos)
			ext = path.substr(dot);
		for (size_t i = 0; i < ext.size(); i++)
			ext[i] = (char)tolower(ext[i]);
		if (ext == ".png")
			return "image/png";
		if (ext == ".jpg" || ext == ".jpeg")
			return "image/jpeg";
		if (ext == ".gif")
			return "image/gif";
		if (ext == ".webp")
			return "image/webp";
		if (ext == ".mp4")
			return "video/mp4";
		if (ext == ".mov")
			return "video/quicktime";
		if (ext == ".webm")
			return "video/webm";
			if (ext == ".mp3")
				return "audio/mpeg";
			if (ext == ".wav")
				return "audio/wav";
		if (ext == ".ogg")
			return "audio/ogg";
		if (ext == ".txt")
			return "text/plain";
		if (ext == ".zip")
			return "application/zip";
		return "application/octet-stream";
	}

	std::string C_Http::BuildMultipart(const std::string& json, const std::vector<S_UploadFile>& files, const std::string& boundary)
	{
		std::string out;
		out += "--" + boundary + "\r\n";
		out += "Content-Disposition: form-data; name=\"payload_json\"\r\n";
		out += "Content-Type: application/json\r\n\r\n";
		out += json + "\r\n";
		for (size_t i = 0; i < files.size(); i++)
		{
			FILE* file = nullptr;
			if (fopen_s(&file, files[i].m_path.c_str(), "rb") != 0 || !file)
				continue;
			std::fseek(file, 0, SEEK_END);
			long size = std::ftell(file);
			std::fseek(file, 0, SEEK_SET);
			std::string data;
			if (size > 0 && size < 100 * 1024 * 1024)
			{
				data.resize((size_t)size);
				size_t got = std::fread(&data[0], 1, data.size(), file);
				data.resize(got);
			}
			std::fclose(file);
			if (data.empty())
				continue;
			std::string name = files[i].m_name.empty() ? files[i].m_path : files[i].m_name;
			size_t slash = name.find_last_of("\\/");
			if (slash != std::string::npos)
				name = name.substr(slash + 1);
			out += "--" + boundary + "\r\n";
			out += "Content-Disposition: form-data; name=\"files[" + FormatU64(i) + "]\"; filename=\"" + name + "\"\r\n";
			std::string mime = files[i].m_mime.empty() ? MimeFor(name) : files[i].m_mime;
			out += "Content-Type: " + mime + "\r\n\r\n";
			out += data + "\r\n";
		}
		out += "--" + boundary + "--\r\n";
		return out;
	}

	S_HttpResult C_Http::Get(const std::string& path)
	{
		return Request("GET", m_base + path, "", "", {});
	}

	S_HttpResult C_Http::GetHeaders(const std::string& url, const std::vector<std::string>& headers)
	{
		return RequestEx("GET", url, "", "", {}, headers);
	}

	S_HttpResult C_Http::Delete(const std::string& path)
	{
		return Request("DELETE", m_base + path, "", "", {});
	}

	S_HttpResult C_Http::PutEmpty(const std::string& path)
	{
		return Request("PUT", m_base + path, "", "", {});
	}

	S_HttpResult C_Http::PutJson(const std::string& path, const std::string& json)
	{
		return Request("PUT", m_base + path, json, "application/json", {});
	}

	S_HttpResult C_Http::PostEmpty(const std::string& path)
	{
		return Request("POST", m_base + path, "", "", {});
	}

	S_HttpResult C_Http::PostJson(const std::string& path, const std::string& json)
	{
		return Request("POST", m_base + path, json, "application/json", {});
	}

	S_HttpResult C_Http::PostJsonFull(const std::string& url, const std::string& json)
	{
		return Request("POST", url, json, "application/json", {});
	}

	S_HttpResult C_Http::PostJsonHeaders(const std::string& url, const std::string& json, const std::vector<std::string>& headers)
	{
		return RequestEx("POST", url, json, "application/json", {}, headers);
	}

	S_HttpResult C_Http::PatchJson(const std::string& path, const std::string& json)
	{
		return Request("PATCH", m_base + path, json, "application/json", {});
	}

	S_HttpResult C_Http::PatchJsonFull(const std::string& url, const std::string& json)
	{
		return Request("PATCH", url, json, "application/json", {});
	}

	S_HttpResult C_Http::DeleteFull(const std::string& url)
	{
		return Request("DELETE", url, "", "", {});
	}

	S_HttpResult C_Http::PostMultipartFull(const std::string& url, const std::string& json, const std::vector<S_UploadFile>& files)
	{
		std::string boundary = "AvirA" + FormatU64(NowSeconds()) + FormatU64(NowMillis() % 1000000);
		std::string body = BuildMultipart(json, files, boundary);
		return Request("POST", url, body, "multipart/form-data; boundary=" + boundary, {});
	}

	S_HttpResult C_Http::PostRawFull(const std::string& url, const std::string& body, const std::string& content, const std::vector<std::string>& headers)
	{
		return RequestEx("POST", url, body, content, {}, headers);
	}

	bool C_Http::GetFull(const std::string& url, std::string& body, std::string& mime)
	{
		std::string found;
		S_HttpResult result = Request("GET", url, "", "", {}, &found);
		if (!result.m_ok)
			return false;
		body = result.m_body;
		mime = found;
		return true;
	}

	S_HttpResult C_Http::PostMultipart(const std::string& path, const std::string& json, const std::vector<S_UploadFile>& files)
	{
		std::string boundary = "AvirA" + FormatU64(NowSeconds()) + FormatU64(NowMillis() % 1000000);
		std::string body = BuildMultipart(json, files, boundary);
		return Request("POST", m_base + path, body, "multipart/form-data; boundary=" + boundary, {});
	}

	S_HttpResult C_Http::Request(const std::string& method, const std::string& url, const std::string& body, const std::string& content, const std::vector<S_UploadFile>& files, std::string* out_mime)
	{
		return RequestEx(method, url, body, content, files, {}, out_mime);
	}

	S_HttpResult C_Http::PostJsonStream(const std::string& url, const std::string& json, const std::vector<std::string>& headers, const std::function<void(const std::string&)>& on_chunk)
	{
		return RequestEx("POST", url, json, "application/json", {}, headers, nullptr, &on_chunk);
	}

	S_HttpResult C_Http::RequestEx(const std::string& method, const std::string& url, const std::string& body, const std::string& content, const std::vector<S_UploadFile>& files, const std::vector<std::string>& extra, std::string* out_mime, const std::function<void(const std::string&)>* on_chunk)
	{
		S_HttpResult out;
		std::wstring wide(url.begin(), url.end());
		std::wstring wmethod(method.begin(), method.end());
		URL_COMPONENTSW parts = {};
		parts.dwStructSize = sizeof(parts);
		wchar_t host[256] = {};
		wchar_t path[2048] = {};
		parts.lpszHostName = host;
		parts.dwHostNameLength = 255;
		parts.lpszUrlPath = path;
		parts.dwUrlPathLength = 2047;
		if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts))
		{
			out.m_error = "Bad url";
			return out;
		}
		std::string host_narrow;
		for (size_t i = 0; host[i] != L'\0' && i < 255; i++)
			host_narrow.push_back((char)host[i]);
		std::string connect_key = host_narrow + "|" + FormatI32((i32)parts.nPort) + "|" + (parts.nScheme == INTERNET_SCHEME_HTTPS ? "s" : "p");
		HINTERNET connect = nullptr;
		{
			std::lock_guard<std::mutex> guard(m_state->m_lock);
			m_state->m_session = GlobalWinSession();
			if (!m_state->m_session)
			{
				out.m_error = "No session";
				return out;
			}
			if (m_state->m_connect_key != connect_key || !m_state->m_connect)
			{
				m_state->m_connect = WinHttpConnect(m_state->m_session, host, parts.nPort, 0);
				m_state->m_connect_key = connect_key;
			}
			connect = m_state->m_connect;
		}
		if (!connect)
		{
			out.m_error = "No connect";
			return out;
		}
		DWORD flags = 0;
		if (parts.nScheme == INTERNET_SCHEME_HTTPS)
			flags |= WINHTTP_FLAG_SECURE;
		HINTERNET request = WinHttpOpenRequest(connect, wmethod.c_str(), path, nullptr, nullptr, nullptr, flags);
		if (!request)
		{
			out.m_error = "No request";
			return out;
		}
		WinHttpSetTimeouts(request, 15000, 15000, 60000, m_recv_timeout);
		std::wstring headers = L"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36\r\n";
		headers += L"Accept-Language: en-US,en;q=0.9\r\n";
		if (!m_token.empty())
		{
			std::string auth = "Authorization: " + m_token + "\r\n";
			headers += std::wstring(auth.begin(), auth.end());
		}
		if (IsDiscordHost(host_narrow))
		{
			headers += L"Origin: https://discord.com\r\n";
			if (!m_referer.empty())
			{
				std::string referer = "Referer: " + m_referer + "\r\n";
				headers += std::wstring(referer.begin(), referer.end());
			}
			else
				headers += L"Referer: https://discord.com/channels/@me\r\n";
			if (!m_title.empty())
			{
				std::string title = "X-Title: " + m_title + "\r\n";
				headers += std::wstring(title.begin(), title.end());
			}
		}
		for (size_t i = 0; i < extra.size(); i++)
		{
			std::string line = extra[i] + "\r\n";
			headers += std::wstring(line.begin(), line.end());
		}
		if (!content.empty())
		{
			std::string line = "Content-Type: " + content + "\r\n";
			headers += std::wstring(line.begin(), line.end());
		}
		WinHttpAddRequestHeaders(request, headers.c_str(), (DWORD)headers.size(), WINHTTP_ADDREQ_FLAG_ADD);
		BOOL sent = FALSE;
		if (body.empty())
			sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
		else
			sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (void*)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
		if (!sent)
		{
			out.m_error = "Send failed";
			WinHttpCloseHandle(request);
			return out;
		}
		if (!WinHttpReceiveResponse(request, nullptr))
		{
			out.m_error = "No response";
			WinHttpCloseHandle(request);
			return out;
		}
		DWORD status = 0;
		DWORD status_size = sizeof(status);
		WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &status_size, nullptr);
		out.m_status = (int)status;
		if (out_mime)
		{
			wchar_t mime_buf[128] = {};
			DWORD mime_size = sizeof(mime_buf);
			if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_TYPE, nullptr, mime_buf, &mime_size, nullptr))
			{
				std::wstring wide = mime_buf;
				size_t semi = wide.find(L';');
				if (semi != std::wstring::npos)
					wide = wide.substr(0, semi);
				std::string narrow;
				for (size_t i = 0; i < wide.size() && wide[i] < 128; i++)
					narrow.push_back((char)wide[i]);
				*out_mime = Trimmed(narrow);
			}
		}
		std::string collected;
		DWORD chunk = 0;
		do
		{
			DWORD available = 0;
			if (!WinHttpQueryDataAvailable(request, &available))
				break;
			if (!available)
				break;
			std::string part;
			part.resize(available);
			DWORD got = 0;
			if (!WinHttpReadData(request, &part[0], available, &got))
				break;
			part.resize(got);
			collected += part;
			if (on_chunk)
				(*on_chunk)(part);
			chunk++;
			if (chunk > 20000)
				break;
		} while (true);
		out.m_body = collected;
		out.m_ok = out.m_status >= 200 && out.m_status < 300;
		if (!out.m_ok && out.m_body.empty())
			out.m_error = "HTTP " + FormatI32(out.m_status);
		WinHttpCloseHandle(request);
		return out;
	}
}
