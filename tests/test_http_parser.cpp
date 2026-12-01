#include <gtest/gtest.h>
#include "proxy/http_parser.hpp"
#include <string_view>
#include <span>
#include <vector>
#include <string>
#include <cstddef>

namespace {
    std::span<const std::byte> as_bytes(std::string_view s) {
        return {reinterpret_cast<const std::byte*>(s.data()), s.size()};
    }
}

TEST(HttpParserTest, ValidConnectRequest) {
    std::string_view req = "CONNECT api.openai.com:443 HTTP/1.1\r\nHost: api.openai.com:443\r\n\r\n";
    auto res = proxy::parse_http_request_head(as_bytes(req));
    
    EXPECT_EQ(res.status, proxy::ParseStatus::Complete);
    ASSERT_TRUE(res.request.has_value());
    EXPECT_EQ(res.request->method, "CONNECT");
    EXPECT_EQ(res.request->target_host, "api.openai.com");
    EXPECT_EQ(res.request->target_port, 443);
    EXPECT_EQ(res.request->header_bytes, req.size());
    ASSERT_TRUE(res.request.has_value());
    EXPECT_EQ(res.request->header_bytes, req.size());   
}

TEST(HttpParserTest, ValidGetRequestNoPort) {
    std::string_view req = "GET http://example.com/v1/chat/completions HTTP/1.1\r\nHost: example.com\r\n\r\n";
    auto res = proxy::parse_http_request_head(as_bytes(req));
    
    EXPECT_EQ(res.status, proxy::ParseStatus::Complete);
    ASSERT_TRUE(res.request.has_value());
    EXPECT_EQ(res.request->method, "GET");
    EXPECT_EQ(res.request->target_host, "example.com");
    EXPECT_EQ(res.request->target_port, 80);
}

TEST(HttpParserTest, ValidPostRequestExplicitPort) {
    std::string_view req = "POST http://127.0.0.1:8080/api HTTP/1.0\r\n\r\nbody";
    auto res = proxy::parse_http_request_head(as_bytes(req));
    
    EXPECT_EQ(res.status, proxy::ParseStatus::Complete);
    ASSERT_TRUE(res.request.has_value());
    EXPECT_EQ(res.request->method, "POST");
    EXPECT_EQ(res.request->target_host, "127.0.0.1");
    EXPECT_EQ(res.request->target_port, 8080);
    EXPECT_EQ(res.request->header_bytes, req.size() - 4); // Excludes "body"
    ASSERT_TRUE(res.request.has_value());
    EXPECT_EQ(res.request->header_bytes, req.size() - 4);
}

TEST(HttpParserTest, IncompleteRequest) {
    std::string_view req = "GET http://example.com/ HTTP/1.1\r\nHost: example.com\r\n";
    auto res = proxy::parse_http_request_head(as_bytes(req));
    
    EXPECT_EQ(res.status, proxy::ParseStatus::Incomplete);
}

TEST(HttpParserTest, OversizedHeader) {
    std::string req = "GET http://example.com/ HTTP/1.1\r\n";
    req.append(8192, 'a'); // Exceeds 8192 bytes without \r\n\r\n
    auto res = proxy::parse_http_request_head(as_bytes(req));
    
    EXPECT_EQ(res.status, proxy::ParseStatus::Invalid);
}

TEST(HttpParserTest, InvalidRequests) {
    std::vector<std::string_view> invalid_reqs = {
        "CONNECT :443 HTTP/1.1\r\n\r\n",               // Empty host
        "CONNECT api.openai.com:0 HTTP/1.1\r\n\r\n",   // Port 0
        "CONNECT api.openai.com:443abc HTTP/1.1\r\n\r\n", // Non-numeric port
        "GET /index.html HTTP/1.1\r\n\r\n",            // Missing http://
        "GET http://example.com/ HTTP/2.0\r\n\r\n"     // Invalid HTTP version
    };
    
    for (auto req : invalid_reqs) {
        auto res = proxy::parse_http_request_head(as_bytes(req));
        EXPECT_EQ(res.status, proxy::ParseStatus::Invalid) << "Failed on: " << req;
    }
}
