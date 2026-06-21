#include "sentry/provider/manual_provider.hpp"

Sentry::ManualProvider::ManualProvider(std::unique_ptr<HttpClient> &&client, const std::string &client_id, const std::string &client_secret, const std::string &url):
	m_Url(url),
	m_ClientId(client_id),
	m_ClientSecret(client_secret),
	m_HttpClient(std::move(client))
{}

void Sentry::ManualProvider::RecordEvent(Event&& event){
	m_Pending.push_back(std::move(event));
}

void Sentry::ManualProvider::Flush(){
	// Sentry /track takes one event per request, so we drain the queue and
	// fire a request per pending event.
	std::vector<Event> events;
	events.swap(m_Pending);

	for(auto &event : events){
		const std::string name = event.Name.size() ? event.Name : std::string(ToString(event.Type));

		auto OnComplete = [this, name](const HttpResponse &response) {
			m_RunningRequests--;

			if(response.Ok())
				Log(Verbosity::Display, "Event '" + name + "' sent (HTTP " + std::to_string(response.StatusCode) + ")");
			else if(response.Error != HttpError::None)
				Log(Verbosity::Error, "Event '" + name + "' failed: " + ToString(response.Error));
			else
				Log(Verbosity::Error, "Event '" + name + "' rejected with HTTP " + std::to_string(response.StatusCode) + ", body[" + std::to_string(response.Body.size()) + "]: " + response.Body);
		};

		m_HttpClient->PostEvent(m_Url, m_ClientId, m_ClientSecret, event, OnComplete);
		m_RunningRequests++;
	}
}

void Sentry::ManualProvider::SetLog(LogFunctionType&& log){
	m_Logger = std::move(log);
}

void Sentry::ManualProvider::Log(Verbosity verbosity, const std::string& message) {
	if(m_Logger)
		m_Logger(verbosity, message);
}
