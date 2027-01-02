#include <gtest/gtest.h>
#include <httplib.h>

#include <atomic>
#include <chrono>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "iptv/network/http_client.hpp"

namespace iptv::network {
namespace {

std::string bodyStr(const HttpResponse& r) {
  const auto& b = r.getBody();
  return std::string(reinterpret_cast<const char*>(b.data()), b.size());
}

int statusInt(const HttpResponse& r) { return static_cast<int>(r.getStatusCode()); }

class NetworkHttpMatrixTest : public ::testing::Test {
 protected:
  void SetUp() override {
    server_.Get("/ok", [](const httplib::Request&, httplib::Response& res) {
      res.set_content("hello-iptv", "text/plain");
    });
    server_.Get("/empty", [](const httplib::Request&, httplib::Response& res) {
      res.status = 200;
      res.set_content("", "text/plain");
    });
    server_.Get("/no-content",
                [](const httplib::Request&, httplib::Response& res) { res.status = 204; });
    server_.Get("/partial", [](const httplib::Request&, httplib::Response& res) {
      res.status = 206;
      res.set_content("chunk", "application/octet-stream");
    });
    server_.Get("/binary", [](const httplib::Request&, httplib::Response& res) {
      std::string data(1024, '\0');
      for (size_t i = 0; i < data.size(); ++i)
        data[i] = static_cast<char>(i & 0xFF);
      res.set_content(data, "application/octet-stream");
    });
    server_.Get("/large", [](const httplib::Request&, httplib::Response& res) {
      res.set_content(std::string(65536, 'X'), "application/octet-stream");
    });
    server_.Get("/echo-headers", [](const httplib::Request& req, httplib::Response& res) {
      res.set_content(req.get_header_value("User-Agent") + "|" + req.get_header_value("Referer"),
                      "text/plain");
    });
    for (int code : {301, 302, 307, 308}) {
      server_.Get("/r" + std::to_string(code),
                  [code](const httplib::Request&, httplib::Response& res) {
                    res.set_redirect("/ok", code);
                  });
    }
    server_.Get("/r-chain", [](const httplib::Request&, httplib::Response& res) {
      res.set_redirect("/r302", 301);
    });
    server_.Get("/r-loop", [](const httplib::Request&, httplib::Response& res) {
      res.set_redirect("/r-loop", 302);
    });
    for (int code : {401, 403, 404, 429, 500, 502, 503}) {
      server_.Get("/status/" + std::to_string(code),
                  [code](const httplib::Request&, httplib::Response& res) {
                    res.status = code;
                    res.set_content("err", "text/plain");
                  });
    }
    server_.Get("/flaky-503", [this](const httplib::Request&, httplib::Response& res) {
      if (flaky_calls_.fetch_add(1) < 2) {
        res.status = 503;
        res.set_content("busy", "text/plain");
        return;
      }
      res.set_content("recovered", "text/plain");
    });
    server_.Get("/slow", [](const httplib::Request&, httplib::Response& res) {
      std::this_thread::sleep_for(std::chrono::milliseconds(600));
      res.set_content("late", "text/plain");
    });
    port_ = server_.bind_to_any_port("127.0.0.1");
    ASSERT_GT(port_, 0);
    server_thread_ = std::thread([this]() { server_.listen_after_bind(); });
    for (int i = 0; i < 100 && !server_.is_running(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }

  void TearDown() override {
    server_.stop();
    if (server_thread_.joinable())
      server_thread_.join();
  }

  std::string url(const std::string& path) const {
    return "http://127.0.0.1:" + std::to_string(port_) + path;
  }

  HttpClient makeFastClient() const {
    HttpClient c;
    c.setNetworkConfig(NetworkConfig{});
    c.setRetryPolicy(RetryPolicy{0, std::chrono::milliseconds(1), std::chrono::milliseconds(1),
                                 BackoffStrategy::None});
    return c;
  }

  httplib::Server server_;
  std::thread server_thread_;
  int port_{0};
  std::atomic<int> flaky_calls_{0};
};

TEST_F(NetworkHttpMatrixTest, Redirect301FollowsToTarget) {
  auto c = makeFastClient();
  const auto res = c.download(url("/r301"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

TEST_F(NetworkHttpMatrixTest, Redirect302FollowsToTarget) {
  auto c = makeFastClient();
  const auto res = c.download(url("/r302"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

TEST_F(NetworkHttpMatrixTest, Redirect307FollowsToTarget) {
  auto c = makeFastClient();
  const auto res = c.download(url("/r307"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

TEST_F(NetworkHttpMatrixTest, Redirect308FollowsToTarget) {
  auto c = makeFastClient();
  const auto res = c.download(url("/r308"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

TEST_F(NetworkHttpMatrixTest, RedirectTwoHopChainResolves) {
  auto c = makeFastClient();
  const auto res = c.download(url("/r-chain"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

TEST_F(NetworkHttpMatrixTest, RedirectInfiniteLoopFailsCleanly) {
  auto c = makeFastClient();
  EXPECT_FALSE(c.download(url("/r-loop")).isSuccess());
}

TEST_F(NetworkHttpMatrixTest, Status204NoContentIsSuccess) {
  auto c = makeFastClient();
  const auto res = c.download(url("/no-content"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(statusInt(res), 204);
}

TEST_F(NetworkHttpMatrixTest, Status206PartialContentReturnsBody) {
  auto c = makeFastClient();
  const auto res = c.download(url("/partial"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(statusInt(res), 206);
  EXPECT_EQ(bodyStr(res), "chunk");
}

TEST_F(NetworkHttpMatrixTest, Status401ReturnsUnauthorized) {
  auto c = makeFastClient();
  EXPECT_EQ(statusInt(c.download(url("/status/401"))), 401);
}

TEST_F(NetworkHttpMatrixTest, Status403ReturnsForbidden) {
  auto c = makeFastClient();
  EXPECT_EQ(statusInt(c.download(url("/status/403"))), 403);
}

TEST_F(NetworkHttpMatrixTest, Status404ReturnsNotFound) {
  auto c = makeFastClient();
  EXPECT_EQ(statusInt(c.download(url("/status/404"))), 404);
}

TEST_F(NetworkHttpMatrixTest, Status429ReturnsTooManyRequests) {
  auto c = makeFastClient();
  EXPECT_EQ(statusInt(c.download(url("/status/429"))), 429);
}

TEST_F(NetworkHttpMatrixTest, Status500And502ReturnServerErrors) {
  auto c = makeFastClient();
  EXPECT_EQ(statusInt(c.download(url("/status/500"))), 500);
  EXPECT_EQ(statusInt(c.download(url("/status/502"))), 502);
}

TEST_F(NetworkHttpMatrixTest, Transient503RecoversWithRetryPolicy) {
  HttpClient c;
  c.setRetryPolicy(RetryPolicy{3, std::chrono::milliseconds(5), std::chrono::milliseconds(10),
                               BackoffStrategy::Fixed});
  const auto res = c.download(url("/flaky-503"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "recovered");
  EXPECT_EQ(flaky_calls_.load(), 3);
}

TEST_F(NetworkHttpMatrixTest, CustomUserAgentAndRefererAreSent) {
  auto c = makeFastClient();
  NetworkConfig cfg;
  cfg.user_agent = "VSMN-Matrix/1.0";
  cfg.referer = "https://iptv.example.com/";
  c.setNetworkConfig(cfg);
  const auto res = c.download(url("/echo-headers"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "VSMN-Matrix/1.0|https://iptv.example.com/");
}

TEST_F(NetworkHttpMatrixTest, PipeHeadersInUrlDoNotCrashClient) {
  auto c = makeFastClient();
  const auto res = c.download(url("/echo-headers|User-Agent=CustomPipe&Referer=https://ref.test/"));
  EXPECT_TRUE(statusInt(res) == 200 || statusInt(res) == 404 || !res.isSuccess());
}

TEST_F(NetworkHttpMatrixTest, FollowRedirectsDisabledReturns302Directly) {
  auto c = makeFastClient();
  NetworkConfig cfg;
  cfg.follow_redirects = false;
  c.setNetworkConfig(cfg);
  EXPECT_EQ(statusInt(c.download(url("/r302"))), 302);
}

TEST_F(NetworkHttpMatrixTest, Empty200BodyReturnsEmptyString) {
  auto c = makeFastClient();
  const auto res = c.download(url("/empty"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_TRUE(res.getBody().empty());
}

TEST_F(NetworkHttpMatrixTest, BinaryPayloadPreservesNullBytes) {
  auto c = makeFastClient();
  const auto res = c.download(url("/binary"));
  EXPECT_TRUE(res.isSuccess());
  ASSERT_EQ(res.getBody().size(), 1024U);
  EXPECT_EQ(res.getBody()[0], 0x00U);
  EXPECT_EQ(res.getBody()[255], 0xFFU);
}

TEST_F(NetworkHttpMatrixTest, Large64KPayloadDownloadsIntact) {
  auto c = makeFastClient();
  const auto res = c.download(url("/large"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(res.getBytesDownloaded(), 65536U);
}

TEST_F(NetworkHttpMatrixTest, SlowEndpointHitsShortTimeout) {
  auto c = makeFastClient();
  EXPECT_FALSE(c.download(url("/slow"), std::chrono::milliseconds(100)).isSuccess());
}

TEST_F(NetworkHttpMatrixTest, PreStoppedTokenAbortsImmediately) {
  auto c = makeFastClient();
  std::stop_source ss;
  ss.request_stop();
  const auto t0 = std::chrono::steady_clock::now();
  const auto res = c.download(url("/slow"), std::chrono::seconds(5), ss.get_token());
  const auto ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
          .count();
  EXPECT_FALSE(res.isSuccess());
  EXPECT_LT(ms, 250);
}

TEST_F(NetworkHttpMatrixTest, ConcurrentStopTokenCancelsInFlightRequest) {
  auto c = makeFastClient();
  std::stop_source ss;
  std::thread killer([&ss]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    ss.request_stop();
  });
  const auto res = c.download(url("/slow"), std::chrono::seconds(5), ss.get_token());
  killer.join();
  EXPECT_FALSE(res.isSuccess());
}

TEST_F(NetworkHttpMatrixTest, FourConcurrentClientsDownloadCleanly) {
  std::atomic<int> ok_count{0};
  std::vector<std::thread> workers;
  for (int i = 0; i < 4; ++i) {
    workers.emplace_back([this, &ok_count]() {
      auto c = makeFastClient();
      for (int j = 0; j < 5; ++j) {
        if (bodyStr(c.download(url("/ok"))) == "hello-iptv")
          ok_count.fetch_add(1);
      }
    });
  }
  for (auto& t : workers)
    t.join();
  EXPECT_EQ(ok_count.load(), 20);
}

TEST_F(NetworkHttpMatrixTest, MoveConstructedClientRemainsUsable) {
  auto c1 = makeFastClient();
  HttpClient c2(std::move(c1));
  const auto res = c2.download(url("/ok"));
  EXPECT_TRUE(res.isSuccess());
  EXPECT_EQ(bodyStr(res), "hello-iptv");
}

}  // namespace
}  // namespace iptv::network
