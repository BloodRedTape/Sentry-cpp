#include "sentry/net/httplib.hpp"

#ifndef CPPHTTPLIB_OPENSSL_SUPPORT
#define CPPHTTPLIB_OPENSSL_SUPPORT 1
#endif

#include <httplib.h>

namespace {
	Sentry::HttpError MapError(httplib::Error error){
		switch(error){
		case httplib::Error::Connection:
		case httplib::Error::ConnectionTimeout:
			return Sentry::HttpError::Connect;
		case httplib::Error::Read:
		case httplib::Error::Write:
			return Sentry::HttpError::Transport;
		case httplib::Error::SSLConnection:
		case httplib::Error::SSLLoadingCerts:
		case httplib::Error::SSLServerVerification:
			return Sentry::HttpError::Tls;
		default:
			return Sentry::HttpError::Transport;
		}
	}
}

void Sentry::HttplibHttpClient::MakeRequest(HttpClientMethod method, const std::string& hostname, const std::string& path, const std::map<std::string, std::string>& headers, std::string&& body, ResultCallbackType&& complete){
	HttpResponse out;

	if (method != HttpClientMethod::Post) {
		out.Error = HttpError::Transport;
		if (complete) complete(out);
		return;
	}

	httplib::Client client(hostname);

	const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(m_Timeout);
	const auto rest = std::chrono::duration_cast<std::chrono::microseconds>(m_Timeout - seconds);
	client.set_connection_timeout(seconds, rest);
	client.set_read_timeout(seconds, rest);
	client.set_write_timeout(seconds, rest);

	httplib::Headers httplib_headers(headers.begin(), headers.end());
	const std::string content_type = headers.count("Content-Type") ? headers.at("Content-Type") : "application/json";

	auto res = client.Post(path, httplib_headers, body, content_type);

	if (!res) {
		out.Error = MapError(res.error());
		if (complete) complete(out);
		return;
	}

	out.Error = HttpError::None;
	out.StatusCode = res->status;
	out.Body = std::move(res->body);
	if (complete) complete(out);
}
