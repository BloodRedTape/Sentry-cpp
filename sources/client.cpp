#include "sentry/client.hpp"

#include <sstream>
#include <iomanip>
#include <chrono>

namespace {

std::string EscapeJson(const std::string& s) {
	std::ostringstream out;
	for (unsigned char c : s) {
		switch (c) {
		case '"':  out << "\\\""; break;
		case '\\': out << "\\\\"; break;
		case '\n': out << "\\n";  break;
		case '\r': out << "\\r";  break;
		case '\t': out << "\\t";  break;
		default:
			if (c < 0x20)
				out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << (int)c;
			else
				out << c;
		}
	}
	return out.str();
}

bool ParseDsn(const std::string& dsn, std::string& host, std::string& public_key, std::string& project_path) {
	auto scheme_end = dsn.find("://");
	if (scheme_end == std::string::npos) return false;

	auto at = dsn.find('@', scheme_end + 3);
	if (at == std::string::npos) return false;

	public_key = dsn.substr(scheme_end + 3, at - scheme_end - 3);

	auto slash = dsn.rfind('/');
	if (slash == std::string::npos || slash <= at) return false;

	std::string project_id = dsn.substr(slash + 1);
	host         = dsn.substr(0, scheme_end + 3) + dsn.substr(at + 1, slash - at - 1);
	project_path = "/api/" + project_id;

	return !public_key.empty() && !host.empty() && !project_id.empty();
}

} // namespace

namespace Sentry {

Client::Client(std::unique_ptr<HttpClient> http, const std::string& dsn,
               const std::string& release, const std::string& environment,
               const std::string& service)
	: m_Http(std::move(http))
	, m_Dsn(dsn)
	, m_Release(release)
	, m_Environment(environment)
	, m_Service(service)
{
	std::string public_key;
	if (!ParseDsn(dsn, m_Host, public_key, m_ProjectPath))
		return;

	m_AuthHeader = "Sentry sentry_version=7, sentry_client=frustumbot/1.0, sentry_key=" + public_key;
}

void Client::Send(std::string envelope, HttpClient::ResultCallbackType callback) {
	std::map<std::string, std::string> headers = {
		{"X-Sentry-Auth", m_AuthHeader},
		{"Content-Type",  "application/x-sentry-envelope"},
	};

	m_Http->MakeRequest(
		HttpClientMethod::Post,
		m_Host,
		m_ProjectPath + "/envelope/",
		headers,
		std::move(envelope),
		std::move(callback)
	);
}

void Client::CaptureException(ExceptionEvent event, HttpClient::ResultCallbackType callback) {
	if (!IsValid()) return;
	Send(event.ToEnvelopePayload(m_Release, m_Environment, m_Service), std::move(callback));
}

void Client::CaptureMessage(MessageEvent event, HttpClient::ResultCallbackType callback) {
	if (!IsValid()) return;
	Send(event.ToEnvelopePayload(m_Release, m_Environment, m_Service), std::move(callback));
}

void Client::CaptureLog(LogItem log, HttpClient::ResultCallbackType callback) {
	if (!IsValid()) return;

	auto now = std::chrono::duration<double>(
		std::chrono::system_clock::now().time_since_epoch()).count();

	std::ostringstream item;
	item << "{\"timestamp\":" << std::fixed << std::setprecision(3) << now << ","
	     << "\"level\":\"" << ToString(log.Level) << "\","
	     << "\"body\":\"" << EscapeJson(log.Message) << "\","
	     << "\"attributes\":{"
	     << "\"sentry.release\":{\"value\":\"" << EscapeJson(m_Release) << "\",\"type\":\"string\"},"
	     << "\"sentry.environment\":{\"value\":\"" << EscapeJson(m_Environment) << "\",\"type\":\"string\"}";

	if (!m_Service.empty())
		item << ",\"service.name\":{\"value\":\"" << EscapeJson(m_Service) << "\",\"type\":\"string\"}";

	item << "}}";

	std::string payload_str     = "{\"version\":2,\"items\":[" + item.str() + "]}";
	std::string item_header     = "{\"type\":\"log\",\"item_count\":1,\"content_type\":\"application/vnd.sentry.items.log+json\",\"length\":"
	                            + std::to_string(payload_str.size()) + "}";
	std::string envelope_header = "{\"environment\":\"" + EscapeJson(m_Environment) + "\","
	                            + "\"release\":\"" + EscapeJson(m_Release) + "\"}";

	Send(envelope_header + "\n" + item_header + "\n" + payload_str + "\n", std::move(callback));
}

void Client::CaptureTransaction(TransactionEvent event, HttpClient::ResultCallbackType callback) {
	if (!IsValid()) return;
	Send(event.ToEnvelopePayload(m_Release, m_Environment, m_Service), std::move(callback));
}

void Client::CaptureExceptionSync(ExceptionEvent event) {
	if (!IsValid()) return;
	Send(event.ToEnvelopePayload(m_Release, m_Environment, m_Service), {});
}

} // namespace Sentry
