#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace proxy
{
    enum class ParseStatus
    {
        Complete,
        Incomplete,
        Invalid
    };

    struct HttpRequestHead
    {
        std::string method;          // e.g., "CONNECT", "GET", "POST"
        std::string target_host;     // e.g., "api.openai.com"
        uint16_t target_port{80};    // e.g., 443 for CONNECT, 80 default for HTTP
        std::size_t header_bytes{0}; // Total bytes from start up to and including "\r\n\r\n"
    };

    struct ParseResult
    {
        ParseStatus status{ParseStatus::Incomplete};
        std::optional<HttpRequestHead> request{};
    };

    [[nodiscard]] ParseResult parse_http_request_head(std::span<const std::byte> buffer);
bool isResValid(std::vector<std::string_view> &firstLineVec);
}