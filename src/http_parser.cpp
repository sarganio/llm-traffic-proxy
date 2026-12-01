#include "proxy/http_parser.hpp"
constexpr std::size_t DEFAULT_BUFFER_SIZE = 8192;

#include <algorithm>
#include <array>
#include <charconv>
#include <ranges>
#include <string_view>
#include <vector>

namespace proxy
{
    namespace
    {
        auto split_view(std::string_view strView, char delimiter = ' ')
        {
            return strView | std::views::split(delimiter) | std::views::transform([](auto &&rng)
                                                                                  { return std::string_view(rng.begin(), rng.end()); });
        }

        bool is_invalid_request_line(const std::vector<std::string_view> &parts)
        {
            constexpr std::array<std::string_view, 3> kAllowedMethods{"CONNECT", "GET", "POST"};
            return parts.size() != 3 ||
                   (parts[2] != "HTTP/1.1" && parts[2] != "HTTP/1.0") ||
                   std::ranges::find(kAllowedMethods, parts[0]) == kAllowedMethods.end();
        }

        std::optional<uint16_t> parse_port(std::string_view port_sv)
        {
            if (port_sv.empty())
            {
                return std::nullopt;
            }
            uint16_t port = 0;
            const auto [ptr, ec] = std::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), port);
            if (ec != std::errc{} || ptr != port_sv.data() + port_sv.size() || port == 0)
            {
                return std::nullopt;
            }
            return port;
        }
    }

    [[nodiscard]] ParseResult parse_http_request_head(std::span<const std::byte> buffer)
    {
        std::string_view stringReq(reinterpret_cast<const char *>(buffer.data()), buffer.size());
        const auto headerEnd = stringReq.find("\r\n\r\n");
        ParseResult res; // default: Incomplete

        if (headerEnd == std::string_view::npos)
        {
            if (stringReq.size() > DEFAULT_BUFFER_SIZE)
            {
                res.status = ParseStatus::Invalid;
            }
            return res;
        }
        if (headerEnd > DEFAULT_BUFFER_SIZE - 4)
        {
            res.status = ParseStatus::Invalid;
            return res;
        }

        const auto firstLineSize = stringReq.find("\r\n");
        if (firstLineSize < 3)
        {
            res.status = ParseStatus::Invalid;
            return res;
        }

        const std::string_view firstLineStr = stringReq.substr(0, firstLineSize);
        auto splitedView = split_view(firstLineStr);
        const std::vector<std::string_view> firstLineVec(splitedView.begin(), splitedView.end());

        if (is_invalid_request_line(firstLineVec))
        {
            res.status = ParseStatus::Invalid;
            return res;
        }

        const std::string_view method = firstLineVec[0];
        std::string_view uri = firstLineVec[1];

        if (method == "CONNECT")
        {
            auto splitedUri = split_view(uri, ':');
            const std::vector<std::string_view> uriVec(splitedUri.begin(), splitedUri.end());

            if (uriVec.size() != 2 || uriVec[0].empty())
            {
                res.status = ParseStatus::Invalid;
                return res;
            }

            const auto port = parse_port(uriVec[1]);
            if (!port)
            {
                res.status = ParseStatus::Invalid;
                return res;
            }

            res.request = HttpRequestHead{
                .method = std::string(method),
                .target_host = std::string(uriVec[0]),
                .target_port = *port,
                .header_bytes = headerEnd + 4};
            res.status = ParseStatus::Complete;
            return res;
        }

        // Standard HTTP proxy request: http://host[:port]/path
        constexpr std::string_view kHttpPrefix = "http://";
        if (!uri.starts_with(kHttpPrefix))
        {
            res.status = ParseStatus::Invalid;
            return res;
        }

        uri.remove_prefix(kHttpPrefix.size());
        const auto slashPos = uri.find('/');
        const std::string_view authority = (slashPos == std::string_view::npos) ? uri : uri.substr(0, slashPos);

        auto splitedAuth = split_view(authority, ':');
        const std::vector<std::string_view> authVec(splitedAuth.begin(), splitedAuth.end());

        if (authVec.empty() || authVec.size() > 2 || authVec[0].empty())
        {
            res.status = ParseStatus::Invalid;
            return res;
        }

        uint16_t port = 80;
        if (authVec.size() == 2)
        {
            const auto parsedPort = parse_port(authVec[1]);
            if (!parsedPort)
            {
                res.status = ParseStatus::Invalid;
                return res;
            }
            port = *parsedPort;
        }

        res.request = HttpRequestHead{
            .method = std::string(method),
            .target_host = std::string(authVec[0]),
            .target_port = port,
            .header_bytes = headerEnd + 4};
        res.status = ParseStatus::Complete;
        return res;
    }
}