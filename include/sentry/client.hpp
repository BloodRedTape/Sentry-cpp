#pragma once

#include "sentry/model.hpp"
#include "sentry/net/client.hpp"

namespace Sentry {

class Client {
	std::unique_ptr<HttpClient> m_Http;
	std::string m_Dsn;
	std::string m_Host;
	std::string m_ProjectPath;
	std::string m_AuthHeader;
	std::string m_Release;
	std::string m_Environment;
	std::string m_Service;
public:
	Client(std::unique_ptr<HttpClient> http, const std::string& dsn,
	       const std::string& release, const std::string& environment,
	       const std::string& service = {});

	bool IsValid() const { return !m_Host.empty(); }

	void CaptureException(ExceptionEvent event, HttpClient::ResultCallbackType callback = {});
	void CaptureMessage(MessageEvent event, HttpClient::ResultCallbackType callback = {});
	void CaptureLog(LogItem log, HttpClient::ResultCallbackType callback = {});
	void CaptureTransaction(TransactionEvent event, HttpClient::ResultCallbackType callback = {});

	// Synchronous — blocks until sent or timeout. Safe to call from crash handler.
	void CaptureExceptionSync(ExceptionEvent event);

private:
	void Send(std::string envelope, HttpClient::ResultCallbackType callback);
};

} // namespace Sentry
