#include "sentry/provider/auto_provider.hpp"

Sentry::AutoProvider::AutoProvider(std::unique_ptr<HttpClient> &&client, const std::string &client_id, const std::string &client_secret, const std::string &url):
	Sentry::ManualProvider(std::move(client), client_id, client_secret, url)
{}

void Sentry::AutoProvider::RecordEvent(Event&& event) {
	ManualProvider::RecordEvent(std::move(event));

	ManualProvider::Flush();
}
