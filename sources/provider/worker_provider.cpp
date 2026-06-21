#include "sentry/provider/worker_provider.hpp"

Sentry::WorkerProvider::WorkerProvider(std::unique_ptr<HttpClient> &&client,
                                          const std::string &client_id,
                                          const std::string &client_secret,
                                          const std::string &api_url)
    : m_Client(std::move(client)),
      m_ClientId(client_id),
      m_ClientSecret(client_secret),
      m_ApiUrl(api_url),
      m_FlushInterval(std::chrono::seconds(5))
{
    m_WorkerThread = std::thread(&Sentry::WorkerProvider::WorkerLoop, this);
}

Sentry::WorkerProvider::~WorkerProvider()
{
    m_StopFlag = true;
    m_Condition.notify_all();

    Flush();   // Final flush for any remaining data

    if (m_WorkerThread.joinable())
        m_WorkerThread.join();
}

void Sentry::WorkerProvider::RecordEvent(Event &&event)
{
    {
        std::lock_guard<std::mutex> lock(m_EventMutex);
        m_PendingEvents.emplace_back(std::move(event));
    }
    m_Condition.notify_one();  // wake up flush thread
}

bool Sentry::WorkerProvider::AnyPending() const
{
    std::lock_guard<std::mutex> lock(m_EventMutex);
    return !m_PendingEvents.empty();
}

bool Sentry::WorkerProvider::AnySending() const
{
    return m_PendingSends.load() > 0;
}

void Sentry::WorkerProvider::Flush()
{
    CopyAndFlushBatch();
}

void Sentry::WorkerProvider::WorkerLoop()
{
    std::unique_lock<std::mutex> lock(m_ConditionMutex);
    while (!m_StopFlag.load()) {
        m_Condition.wait_for(lock, m_FlushInterval, [this]() {
            return m_StopFlag || AnyPending();
        });

        if (m_StopFlag)
            break;

        if (AnyPending()) {
            CopyAndFlushBatch();
        }
    }
}

void Sentry::WorkerProvider::CopyAndFlushBatch()
{
    std::vector<Event> events;
    {
        std::lock_guard<std::mutex> lock(m_EventMutex);
        if (m_PendingEvents.empty())
            return;
        events.swap(m_PendingEvents);
    }

    // Sentry /track is one event per request.
    for (auto &event : events) {
        const std::string name = event.Name.size() ? event.Name : std::string(ToString(event.Type));

        m_PendingSends.fetch_add(1);

        m_Client->PostEvent(
            m_ApiUrl,
            m_ClientId,
            m_ClientSecret,
            event,
            [this, name](const HttpResponse &response) {
                if (response.Ok()) {
                    m_LogFunction(Verbosity::Verbose, "Event '" + name + "' sent (HTTP " + std::to_string(response.StatusCode) + ").");
                } else if (response.Error != HttpError::None) {
                    m_LogFunction(Verbosity::Error, "Event '" + name + "' failed: " + ToString(response.Error) + ".");
                } else {
                    m_LogFunction(Verbosity::Error, "Event '" + name + "' rejected with HTTP " + std::to_string(response.StatusCode) + ", body[" + std::to_string(response.Body.size()) + "]: " + response.Body);
                }
                m_PendingSends.fetch_sub(1);
            });
    }
}
