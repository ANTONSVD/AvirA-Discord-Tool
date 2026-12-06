#pragma once
#include "AvirA.hpp"
#include <memory>

namespace AvirA
{
	struct S_HttpSession;

	struct S_HttpResult
	{
		int m_status = 0;
		std::string m_body;
		std::string m_error;
		bool m_ok = false;
	};

	struct S_UploadFile
	{
		std::string m_name;
		std::string m_path;
		std::string m_mime;
	};

	class C_Http
	{
	public:
		C_Http();
		~C_Http();
		C_Http(const C_Http& other) = default;
		C_Http& operator=(const C_Http& other) = default;
		void SetToken(const std::string& token);
		void SetBase(const std::string& base);
		void SetSite(const std::string& referer, const std::string& title);
		void SetRecvTimeout(int ms);
		void ClearToken();

		S_HttpResult Get(const std::string& path);
		S_HttpResult GetHeaders(const std::string& url, const std::vector<std::string>& headers);
		S_HttpResult Delete(const std::string& path);
		S_HttpResult PutEmpty(const std::string& path);
		S_HttpResult PutJson(const std::string& path, const std::string& json);
		S_HttpResult PostEmpty(const std::string& path);
		S_HttpResult PostJson(const std::string& path, const std::string& json);
		S_HttpResult PostJsonFull(const std::string& url, const std::string& json);
		S_HttpResult PostJsonHeaders(const std::string& url, const std::string& json, const std::vector<std::string>& headers);
		S_HttpResult PostJsonStream(const std::string& url, const std::string& json, const std::vector<std::string>& headers, const std::function<void(const std::string&)>& on_chunk);
		S_HttpResult PatchJson(const std::string& path, const std::string& json);
		S_HttpResult PatchJsonFull(const std::string& url, const std::string& json);
		S_HttpResult DeleteFull(const std::string& url);
		S_HttpResult PostMultipart(const std::string& path, const std::string& json, const std::vector<S_UploadFile>& files);
		S_HttpResult PostMultipartFull(const std::string& url, const std::string& json, const std::vector<S_UploadFile>& files);
		S_HttpResult PostRawFull(const std::string& url, const std::string& body, const std::string& content, const std::vector<std::string>& headers);
		bool GetFull(const std::string& url, std::string& body, std::string& mime);

	private:
		S_HttpResult Request(const std::string& method, const std::string& url, const std::string& body, const std::string& content, const std::vector<S_UploadFile>& files, std::string* out_mime = nullptr);
		S_HttpResult RequestEx(const std::string& method, const std::string& url, const std::string& body, const std::string& content, const std::vector<S_UploadFile>& files, const std::vector<std::string>& extra, std::string* out_mime = nullptr, const std::function<void(const std::string&)>* on_chunk = nullptr);
		std::string BuildMultipart(const std::string& json, const std::vector<S_UploadFile>& files, const std::string& boundary);
		static std::string MimeFor(const std::string& path);

		std::string m_token;
		std::string m_base = AVIRA_DISCORD_API;
		std::string m_referer;
		std::string m_title;
		int m_recv_timeout = 120000;
		std::shared_ptr<S_HttpSession> m_state;
	};
}
