#include "sentry/model.hpp"

#include <sstream>
#include <iomanip>
#include <random>
#include <filesystem>

namespace {

std::string GenerateUuid() {
	std::random_device rd;
	std::mt19937 gen(rd());
	std::uniform_int_distribution<uint32_t> dis(0, 0xFFFFFFFF);

	std::ostringstream ss;
	ss << std::hex << std::setfill('0');
	ss << std::setw(8) << dis(gen);
	ss << std::setw(4) << (dis(gen) & 0xFFFF);
	ss << std::setw(4) << ((dis(gen) & 0x0FFF) | 0x4000);
	ss << std::setw(4) << ((dis(gen) & 0x3FFF) | 0x8000);
	ss << std::setw(12) << ((uint64_t)dis(gen) << 16 | (dis(gen) & 0xFFFF));
	return ss.str();
}

std::string GenerateSpanId() {
	std::random_device rd;
	std::mt19937_64 gen(rd());
	std::uniform_int_distribution<uint64_t> dis;
	std::ostringstream ss;
	ss << std::hex << std::setfill('0') << std::setw(16) << dis(gen);
	return ss.str();
}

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

std::string TagsJson(const std::map<std::string, std::string>& tags) {
	std::ostringstream out;
	out << "{";
	bool first = true;
	for (const auto& [k, v] : tags) {
		if (!first) out << ",";
		first = false;
		out << "\"" << EscapeJson(k) << "\":\"" << EscapeJson(v) << "\"";
	}
	out << "}";
	return out.str();
}

std::string BreadcrumbsJson(const std::vector<Sentry::Breadcrumb>& crumbs) {
	std::ostringstream out;
	out << "[";
	for (size_t i = 0; i < crumbs.size(); ++i) {
		if (i) out << ",";
		out << "{\"type\":\"default\",\"level\":\"" << Sentry::ToString(crumbs[i].Level)
		    << "\",\"message\":\"" << EscapeJson(crumbs[i].Message) << "\"}";
	}
	out << "]";
	return out.str();
}

std::string StacktraceJson(const std::vector<Sentry::Frame>& frames) {
	std::ostringstream out;
	out << "{\"frames\":[";
	for (size_t i = frames.size(); i-- > 0;) {
		if (i != frames.size() - 1) out << ",";
		const auto& f = frames[i];
		out << "{";
		if (!f.Function.empty())
			out << "\"function\":\"" << EscapeJson(f.Function) << "\",";
		if (!f.Module.empty()) {
			auto module_name = std::filesystem::path(f.Module).filename().string();
			out << "\"module\":\"" << EscapeJson(module_name) << "\",";
		}
		out << "\"instruction_addr\":\"0x" << std::hex << f.Address << "\","
		    << "\"symbol_addr\":\"0x" << std::hex << f.SymbolAddr << "\""
		    << "}";
	}
	out << "]}";
	return out.str();
}

std::string BuildEnvelope(const std::string& event_id, const std::string& environment, const std::string& release, const std::string& item_type, const std::string& payload_json) {
	std::string envelope_header = "{\"event_id\":\"" + event_id + "\","
	                            + "\"environment\":\"" + EscapeJson(environment) + "\","
	                            + "\"release\":\"" + EscapeJson(release) + "\"}";
	std::string item_header     = "{\"type\":\"" + item_type + "\",\"length\":" + std::to_string(payload_json.size()) + "}";
	return envelope_header + "\n" + item_header + "\n" + payload_json + "\n";
}

} // namespace

namespace Sentry {

const char* ToString(ErrorLevel level) {
	switch (level) {
	case ErrorLevel::Debug:   return "debug";
	case ErrorLevel::Info:    return "info";
	case ErrorLevel::Warning: return "warning";
	case ErrorLevel::Error:   return "error";
	case ErrorLevel::Fatal:   return "fatal";
	}
	return "error";
}

std::string ExceptionEvent::ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service) const {
	std::string event_id = GenerateUuid();

	std::ostringstream payload;
	payload << "{"
	        << "\"event_id\":\"" << event_id << "\","
	        << "\"level\":\"" << ToString(Level) << "\","
	        << "\"release\":\"" << EscapeJson(release) << "\","
	        << "\"environment\":\"" << EscapeJson(environment) << "\","
	        << "\"tags\":" << TagsJson(Tags) << ",";

	if (!service.empty())
		payload << "\"logger\":\"" << EscapeJson(service) << "\",";

	payload << "\"exception\":{\"values\":[{"
	        <<   "\"type\":\"" << EscapeJson(Type) << "\","
	        <<   "\"value\":\"" << EscapeJson(Value) << "\"";

	if (!Stacktrace.empty())
		payload << ",\"stacktrace\":" << StacktraceJson(Stacktrace);

	payload << "}]}";

	if (!Breadcrumbs.empty())
		payload << ",\"breadcrumbs\":{\"values\":" << BreadcrumbsJson(Breadcrumbs) << "}";

	payload << "}";

	return BuildEnvelope(event_id, environment, release, "event", payload.str());
}

std::string MessageEvent::ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service) const {
	std::string event_id = GenerateUuid();

	std::ostringstream payload;
	payload << "{"
	        << "\"event_id\":\"" << event_id << "\","
	        << "\"level\":\"" << ToString(Level) << "\","
	        << "\"release\":\"" << EscapeJson(release) << "\","
	        << "\"environment\":\"" << EscapeJson(environment) << "\","
	        << "\"tags\":" << TagsJson(Tags) << ",";

	if (!service.empty())
		payload << "\"logger\":\"" << EscapeJson(service) << "\",";

	payload << "\"message\":{\"formatted\":\"" << EscapeJson(Message) << "\"}";

	if (!Breadcrumbs.empty())
		payload << ",\"breadcrumbs\":{\"values\":" << BreadcrumbsJson(Breadcrumbs) << "}";

	payload << "}";

	return BuildEnvelope(event_id, environment, release, "event", payload.str());
}

std::string TransactionEvent::ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service) const {
	std::string event_id   = GenerateUuid();
	std::string trace_id   = GenerateUuid();
	std::string root_span  = GenerateSpanId();

	std::ostringstream payload;
	payload << std::fixed << std::setprecision(6);
	payload << "{"
	        << "\"event_id\":\"" << event_id << "\","
	        << "\"type\":\"transaction\","
	        << "\"transaction\":\"" << EscapeJson(Name) << "\","
	        << "\"transaction_info\":{\"source\":\"custom\"},"
	        << "\"release\":\"" << EscapeJson(release) << "\","
	        << "\"environment\":\"" << EscapeJson(environment) << "\","
	        << "\"tags\":" << TagsJson(Tags) << ",";

	if (!service.empty())
		payload << "\"logger\":\"" << EscapeJson(service) << "\",";

	payload << "\"contexts\":{\"trace\":{"
	        <<   "\"trace_id\":\"" << trace_id << "\","
	        <<   "\"span_id\":\"" << root_span << "\","
	        <<   "\"op\":\"" << EscapeJson(Op) << "\","
	        <<   "\"status\":\"ok\""
	        << "}},"
	        << "\"start_timestamp\":" << StartTimestamp << ","
	        << "\"timestamp\":" << Timestamp << ","
	        << "\"spans\":[";

	for (size_t i = 0; i < Spans.size(); ++i) {
		const auto& s = Spans[i];
		if (i) payload << ",";
		payload << "{"
		        << "\"span_id\":\"" << EscapeJson(s.SpanId.empty() ? GenerateSpanId() : s.SpanId) << "\","
		        << "\"parent_span_id\":\"" << EscapeJson(s.ParentSpanId.empty() ? root_span : s.ParentSpanId) << "\","
		        << "\"trace_id\":\"" << trace_id << "\","
		        << "\"op\":\"" << EscapeJson(s.Op) << "\","
		        << "\"description\":\"" << EscapeJson(s.Description) << "\","
		        << "\"start_timestamp\":" << s.StartTimestamp << ","
		        << "\"timestamp\":" << s.Timestamp << ","
		        << "\"status\":\"" << EscapeJson(s.Status) << "\""
		        << "}";
	}

	payload << "]}";

	return BuildEnvelope(event_id, environment, release, "transaction", payload.str());
}

} // namespace Sentry
