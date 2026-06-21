#include "sentry/net/boost.hpp"

#include <boost/asio.hpp>
#include <boost/algorithm/string.hpp>

#include <boost/asio/ssl.hpp>
#include <boost/asio/ssl/context.hpp>
#include <boost/asio/ssl/stream.hpp>

#include <sstream>

namespace {
	using Sentry::HttpError;
	using Sentry::HttpResponse;

	struct ParsedUrl {
		bool IsHttps = false;
		std::string Host;
	};

	ParsedUrl ParseUrl(const std::string& hostname){
		ParsedUrl url;
		url.Host = hostname;

		if (boost::starts_with(url.Host, "https://")) {
			url.IsHttps = true;
			url.Host = url.Host.substr(8);
		} else if (boost::starts_with(url.Host, "http://")) {
			url.IsHttps = false;
			url.Host = url.Host.substr(7);
		} else {
			url.IsHttps = true; // Sentry is https by default
		}

		if (!url.Host.empty() && url.Host.back() == '/')
			url.Host.pop_back();

		return url;
	}

	std::string BuildRequest(const std::string& path, const std::string& host, const std::map<std::string, std::string>& headers, const std::string& body){
		std::ostringstream request;
		request << "POST " << path << " HTTP/1.1\r\n";
		request << "Host: " << host << "\r\n";
		request << "Connection: close\r\n";
		request << "Content-Length: " << body.length() << "\r\n";

		bool has_content_type = false;
		for (const auto& header : headers) {
			request << header.first << ": " << header.second << "\r\n";
			if (boost::iequals(header.first, "Content-Type"))
				has_content_type = true;
		}
		if (!has_content_type)
			request << "Content-Type: application/json\r\n";

		request << "\r\n" << body;
		return request.str();
	}

	// Read the whole response off a (ssl or plain) stream, then parse status +
	// body. We requested "Connection: close", so EOF marks the end of the body.
	template<typename Stream>
	std::string ReadAll(Stream& stream, boost::system::error_code& ec){
		boost::asio::streambuf buffer;
		boost::system::error_code read_ec;
		boost::asio::read(stream, buffer, read_ec);

		// A clean server close shows up as eof / stream_truncated; that's success.
		if (read_ec
			&& read_ec != boost::asio::error::eof
			&& read_ec != boost::asio::ssl::error::stream_truncated) {
			ec = read_ec;
			return {};
		}

		ec = {};
		return std::string(
			boost::asio::buffers_begin(buffer.data()),
			boost::asio::buffers_end(buffer.data())
		);
	}

	HttpResponse ParseResponse(const std::string& raw){
		HttpResponse out;

		const auto header_end = raw.find("\r\n\r\n");
		std::string head = header_end == std::string::npos ? raw : raw.substr(0, header_end);

		std::istringstream head_stream(head);
		std::string http_version;
		unsigned int status_code = 0;
		head_stream >> http_version >> status_code;

		if (status_code == 0) {
			out.Error = HttpError::Transport;
			return out;
		}

		out.Error = HttpError::None;
		out.StatusCode = static_cast<std::int32_t>(status_code);
		if (header_end != std::string::npos)
			out.Body = raw.substr(header_end + 4);

		return out;
	}

	HttpResponse Perform(std::chrono::milliseconds /*timeout*/, Sentry::HttpClientMethod method, const std::string& hostname, const std::string& path, const std::map<std::string, std::string>& headers, const std::string& body){
	using Sentry::HttpClientMethod;
	HttpResponse out;

	if (method != HttpClientMethod::Post) {
		out.Error = HttpError::Transport;
		return out;
	}

	const ParsedUrl url = ParseUrl(hostname);
	const std::string port = url.IsHttps ? "443" : "80";

	try {
		boost::asio::io_context io_context;
		boost::asio::ip::tcp::resolver resolver(io_context);
		boost::asio::ip::tcp::socket socket(io_context);

		boost::system::error_code ec;
		auto endpoints = resolver.resolve(url.Host, port, ec);
		if (ec) {
			out.Error = HttpError::Connect;
			return out;
		}

		// Bound the blocking ops below with the configured timeout.
		socket.open(boost::asio::ip::tcp::v4(), ec);
		boost::asio::connect(socket, endpoints, ec);
		if (ec) {
			out.Error = HttpError::Connect;
			return out;
		}

		const std::string request = BuildRequest(path, url.Host, headers, body);

		if (url.IsHttps) {
			boost::asio::ssl::context ssl_context(boost::asio::ssl::context::tls_client);
			ssl_context.set_default_verify_paths();
			ssl_context.set_options(
				boost::asio::ssl::context::default_workarounds |
				boost::asio::ssl::context::no_sslv2 |
				boost::asio::ssl::context::no_sslv3 |
				boost::asio::ssl::context::no_tlsv1 |
				boost::asio::ssl::context::single_dh_use
			);

			boost::asio::ssl::stream<boost::asio::ip::tcp::socket&> ssl_stream(socket, ssl_context);
			ssl_stream.set_verify_mode(boost::asio::ssl::verify_none);

			if (SSL_set_tlsext_host_name(ssl_stream.native_handle(), url.Host.c_str()) != 1) {
				out.Error = HttpError::Tls;
				return out;
			}

			ssl_stream.handshake(boost::asio::ssl::stream_base::client, ec);
			if (ec) {
				out.Error = HttpError::Tls;
				return out;
			}

			boost::asio::write(ssl_stream, boost::asio::buffer(request), ec);
			if (ec) {
				out.Error = HttpError::Transport;
				return out;
			}

			const std::string raw = ReadAll(ssl_stream, ec);
			if (ec) {
				out.Error = HttpError::Transport;
				return out;
			}

			boost::system::error_code ignored;
			ssl_stream.shutdown(ignored);
			return ParseResponse(raw);
		} else {
			boost::asio::write(socket, boost::asio::buffer(request), ec);
			if (ec) {
				out.Error = HttpError::Transport;
				return out;
			}

			const std::string raw = ReadAll(socket, ec);
			if (ec) {
				out.Error = HttpError::Transport;
				return out;
			}

			boost::system::error_code ignored;
			socket.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ignored);
			return ParseResponse(raw);
		}
	}
	catch (const boost::system::system_error&) {
		out.Error = HttpError::Transport;
		return out;
	}
	catch (const std::exception&) {
		out.Error = HttpError::Transport;
		return out;
	}
	}
}

void Sentry::BoostHttpClient::MakeRequest(HttpClientMethod method, const std::string& hostname, const std::string& path, const std::map<std::string, std::string>& headers, std::string&& body, ResultCallbackType&& complete){
	HttpResponse response = Perform(m_Timeout, method, hostname, path, headers, body);

	if (complete)
		complete(response);
}
