#include "sentry/net/client.hpp"
#include <cassert>

const char* Sentry::ToString(HttpClientMethod method){
	if(method == HttpClientMethod::Post)
		return "POST";

	assert(false);
	return "<None>";
}

const char* Sentry::ToString(HttpError error){
	switch(error){
	case HttpError::None:      return "None";
	case HttpError::Connect:   return "Connect";
	case HttpError::Timeout:   return "Timeout";
	case HttpError::Tls:       return "Tls";
	case HttpError::Transport: return "Transport";
	case HttpError::Canceled:  return "Canceled";
	}

	return "Unknown";
}
