#pragma once

#include <string>
#include <vector>
#include <map>
#include <cstdint>

namespace Sentry {

enum class ErrorLevel { Debug, Info, Warning, Error, Fatal };

const char* ToString(ErrorLevel level);

struct Breadcrumb {
	ErrorLevel       Level = ErrorLevel::Info;
	std::string Message;
};

struct Frame {
	std::string    Function;
	std::string    Module;
	std::uintptr_t Address    = 0;
	std::uintptr_t SymbolAddr = 0;
	std::size_t    Offset     = 0;
};

struct ExceptionEvent {
	ErrorLevel                              Level  = ErrorLevel::Error;
	std::string                        Type;
	std::string                        Value;
	std::vector<Frame>                 Stacktrace;
	std::vector<Breadcrumb>            Breadcrumbs;
	std::map<std::string, std::string> Tags;

	std::string ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service = {}) const;
};

struct MessageEvent {
	ErrorLevel                              Level = ErrorLevel::Warning;
	std::string                        Message;
	std::vector<Breadcrumb>            Breadcrumbs;
	std::map<std::string, std::string> Tags;

	std::string ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service = {}) const;
};

struct LogItem {
	ErrorLevel       Level = ErrorLevel::Info;
	std::string Message;
};

struct Span {
	std::string SpanId;
	std::string ParentSpanId;
	std::string Op;
	std::string Description;
	double      StartTimestamp = 0.0;
	double      Timestamp      = 0.0;
	std::string Status         = "ok";
};

struct TransactionEvent {
	std::string                        Name;
	std::string                        Op;
	std::map<std::string, std::string> Tags;
	std::vector<Span>                  Spans;
	double                             StartTimestamp = 0.0;
	double                             Timestamp      = 0.0;

	std::string ToEnvelopePayload(const std::string& release, const std::string& environment, const std::string& service = {}) const;
};

} // namespace Sentry
