#pragma once

#include "provider.hpp"

namespace Sentry{

	class ManualProvider: public Provider{
		std::string m_Url;
		std::string m_ClientId;
		std::string m_ClientSecret;
		std::vector<Event> m_Pending;
		std::unique_ptr<HttpClient> m_HttpClient;
		std::int32_t m_RunningRequests = 0;
		LogFunctionType m_Logger = Provider::DefaultLogFunction;
	public:
		ManualProvider(std::unique_ptr<HttpClient> &&client, const std::string &client_id, const std::string &client_secret, const std::string &url);

		void RecordEvent(Event &&event)override;

		void Flush()override;

		bool AnyPending()const override{ return m_Pending.size(); }

		bool AnySending()const override{ return m_RunningRequests; }

		void SetLog(LogFunctionType &&log)override;

		void Log(Verbosity verbosity, const std::string &message);
	};

}//namespace Sentry::
