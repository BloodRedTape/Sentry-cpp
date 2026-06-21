#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "provider.hpp"
#include "sentry/net/client.hpp"

namespace Sentry{

    class WorkerProvider : public Provider {
    private:
        std::unique_ptr<HttpClient> m_Client;
        std::string m_ClientId;
        std::string m_ClientSecret;
        std::string m_ApiUrl;

        std::vector<Event> m_PendingEvents;
        mutable std::mutex m_EventMutex;

        std::atomic<int> m_PendingSends{0};
        std::atomic<bool> m_StopFlag{false};

        std::thread m_WorkerThread;
        std::condition_variable m_Condition;
        std::mutex m_ConditionMutex;

        std::chrono::seconds m_FlushInterval;

        LogFunctionType m_LogFunction = DefaultLogFunction;
    public:
        WorkerProvider(std::unique_ptr<HttpClient> &&client, const std::string &client_id, const std::string &client_secret, const std::string &api_url);

        ~WorkerProvider();

        void RecordEvent(Event &&event) override;

        void Flush() override;

        bool AnyPending() const override;

        bool AnySending() const override;

        void SetLog(LogFunctionType&& log) override { m_LogFunction = std::move(log); }

    private:
        void WorkerLoop();
        void CopyAndFlushBatch();
    };

}//namespace Sentry::
