#pragma once

#include <functional>
#include <string>
#include <map>
#include <memory>
#include <cstdint>
#include <chrono>

namespace Sentry{

	enum class HttpClientMethod {
		Post
	};

	extern const char *ToString(HttpClientMethod method);

	enum class HttpError {
		None,           // got an HTTP response (check StatusCode for 2xx)
		Connect,        // could not resolve/connect to host
		Timeout,        // request exceeded the configured timeout
		Tls,            // TLS handshake / certificate failure
		Transport,      // write/read failed mid-flight
		Canceled        // client shutting down
	};

	extern const char *ToString(HttpError error);

	struct HttpResponse {
		HttpError Error = HttpError::None;
		std::int32_t StatusCode = 0; // valid when Error == None
		std::string Body;            // server response body, when available

		bool Ok()const { return Error == HttpError::None && StatusCode >= 200 && StatusCode < 300; }
	};

	class HttpClient {
	public:
		// Sync backends invoke this before returning; async ones may invoke later.
		using ResultCallbackType = std::function<void(const HttpResponse &)>;
	public:
		virtual ~HttpClient() = default;

		// Total request timeout. Backends honor this best-effort.
		void SetTimeout(std::chrono::milliseconds timeout) { m_Timeout = timeout; }
		std::chrono::milliseconds GetTimeout()const { return m_Timeout; }

		virtual void MakeRequest(HttpClientMethod method, const std::string &hostname, const std::string &path, const std::map<std::string, std::string> &headers, std::string &&body, ResultCallbackType &&complete) = 0;

	protected:
		std::chrono::milliseconds m_Timeout{10000};
	};

}//namespace Sentry::
