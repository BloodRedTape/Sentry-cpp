#pragma once

#include "sentry/provider/manual_provider.hpp"

namespace Sentry{

	class AutoProvider: public ManualProvider{
	public:
		AutoProvider(std::unique_ptr<HttpClient> &&client, const std::string &client_id, const std::string &client_secret, const std::string &url);

		void RecordEvent(Event &&event)override;
	};

}//namespace Sentry::
