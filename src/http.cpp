// http.cpp
//
// Parallel HTTP GET requests with libcurl (curl multi). See http.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#include "http.h"

#include <curl/curl.h>

#include <cctype>
#include <cstdlib>
#include <mutex>

namespace http {

// Largest response kept (a Tasmota Status 0 is a few kB)
static constexpr size_t MAX_BODY = 256 * 1024;

static size_t
writeCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
  auto *out = static_cast<std::string *>(userdata);
  const size_t n = size * nmemb;
  if (out->size() + n > MAX_BODY) {
    return 0; // abort the transfer
  }
  out->append(ptr, n);
  return n;
}

void
globalInit()
{
  static std::once_flag flag;
  std::call_once(flag, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

namespace {
struct Transfer {
  CURL *easy = nullptr;
  size_t index = 0;
};
} // namespace

static CURL *
makeEasy(const Request &req, Result &res, long timeoutMs)
{
  CURL *easy = curl_easy_init();
  if (nullptr == easy) {
    return nullptr;
  }

  curl_easy_setopt(easy, CURLOPT_URL, req.url.c_str());
  curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, writeCallback);
  curl_easy_setopt(easy, CURLOPT_WRITEDATA, &res.body);
  curl_easy_setopt(easy, CURLOPT_TIMEOUT_MS, timeoutMs);
  curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT_MS, timeoutMs);
  curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(easy, CURLOPT_FOLLOWLOCATION, 0L);
  // Only HTTP(S): no other protocol a URL from the configuration could name
#if LIBCURL_VERSION_NUM >= 0x075500
  curl_easy_setopt(easy, CURLOPT_PROTOCOLS_STR, "http,https");
#else
  curl_easy_setopt(easy, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif

  return easy;
}

std::vector<Result>
getMany(const std::vector<Request> &requests,
        long timeoutMs,
        int maxParallel,
        const std::atomic<bool> *run)
{
  globalInit();

  std::vector<Result> results(requests.size());
  if (requests.empty()) {
    return results;
  }
  if (maxParallel < 1) {
    maxParallel = 1;
  }

  CURLM *multi = curl_multi_init();
  if (nullptr == multi) {
    for (auto &r : results) {
      r.error = "curl_multi_init failed";
    }
    return results;
  }

  std::vector<Transfer> transfers(requests.size());
  size_t next = 0;
  int running = 0;

  auto addNext = [&]() {
    while ((next < requests.size()) && (running < maxParallel)) {
      Transfer &t = transfers[next];
      t.index = next;
      t.easy = makeEasy(requests[next], results[next], timeoutMs);
      if (nullptr == t.easy) {
        results[next].error = "curl_easy_init failed";
        next++;
        continue;
      }
      curl_easy_setopt(t.easy, CURLOPT_PRIVATE, &t);
      curl_multi_add_handle(multi, t.easy);
      running++;
      next++;
    }
  };

  addNext();

  while (running > 0) {
    if ((nullptr != run) && !run->load()) {
      // Stop: drop the transfers in progress and the ones not started
      for (auto &t : transfers) {
        if (nullptr != t.easy) {
          curl_multi_remove_handle(multi, t.easy);
          curl_easy_cleanup(t.easy);
          t.easy = nullptr;
          results[t.index].error = "cancelled";
        }
      }
      for (size_t i = next; i < requests.size(); i++) {
        results[i].error = "cancelled";
      }
      break;
    }

    int stillRunning = 0;
    curl_multi_perform(multi, &stillRunning);

    int msgs = 0;
    CURLMsg *msg;
    while (nullptr != (msg = curl_multi_info_read(multi, &msgs))) {
      if (CURLMSG_DONE != msg->msg) {
        continue;
      }
      Transfer *t = nullptr;
      curl_easy_getinfo(msg->easy_handle, CURLINFO_PRIVATE, &t);
      Result &res = results[t->index];

      long code = 0;
      curl_easy_getinfo(msg->easy_handle, CURLINFO_RESPONSE_CODE, &code);
      res.status = code;
      if (CURLE_OK != msg->data.result) {
        res.error = curl_easy_strerror(msg->data.result);
      }
      else if ((code < 200) || (code >= 300)) {
        res.error = "HTTP status " + std::to_string(code);
      }
      else {
        res.ok = true;
      }

      curl_multi_remove_handle(multi, msg->easy_handle);
      curl_easy_cleanup(msg->easy_handle);
      t->easy = nullptr;
      running--;
    }

    addNext();

    if (running > 0) {
      curl_multi_poll(multi, nullptr, 0, 100, nullptr);
    }
  }

  curl_multi_cleanup(multi);
  return results;
}

// ----------------------------------------------------------------------------
// CIDR
// ----------------------------------------------------------------------------

static bool
parseIpv4(const std::string &s, uint32_t &addr)
{
  addr = 0;
  size_t pos = 0;
  for (int part = 0; part < 4; part++) {
    if ((pos >= s.size()) || !isdigit(static_cast<unsigned char>(s[pos]))) {
      return false;
    }
    unsigned long v = 0;
    size_t digits = 0;
    while ((pos < s.size()) && isdigit(static_cast<unsigned char>(s[pos]))) {
      v = v * 10 + static_cast<unsigned long>(s[pos] - '0');
      pos++;
      if ((++digits > 3) || (v > 255)) {
        return false;
      }
    }
    addr = (addr << 8) | static_cast<uint32_t>(v);
    if (part < 3) {
      if ((pos >= s.size()) || ('.' != s[pos])) {
        return false;
      }
      pos++;
    }
  }
  return pos == s.size();
}

static std::string
ipv4ToString(uint32_t a)
{
  return std::to_string((a >> 24) & 0xff) + "." + std::to_string((a >> 16) & 0xff) +
         "." + std::to_string((a >> 8) & 0xff) + "." + std::to_string(a & 0xff);
}

bool
expandCidr(const std::string &cidr,
           std::vector<std::string> &hosts,
           std::string &err,
           size_t maxHosts)
{
  std::string addrPart = cidr;
  int prefix = 32;

  const size_t slash = cidr.find('/');
  if (slash != std::string::npos) {
    addrPart = cidr.substr(0, slash);
    const std::string p = cidr.substr(slash + 1);
    char *end = nullptr;
    const long v = strtol(p.c_str(), &end, 10);
    if (p.empty() || (*end != 0) || (v < 0) || (v > 32)) {
      err = "invalid prefix length in '" + cidr + "'";
      return false;
    }
    prefix = static_cast<int>(v);
  }

  uint32_t addr;
  if (!parseIpv4(addrPart, addr)) {
    err = "invalid IPv4 address in '" + cidr + "'";
    return false;
  }

  const uint64_t count = 1ULL << (32 - prefix);
  if (count > maxHosts) {
    err = "network '" + cidr + "' has " + std::to_string(count) +
          " addresses, more than the limit " + std::to_string(maxHosts);
    return false;
  }

  const uint32_t mask = (0 == prefix) ? 0 : (0xffffffffU << (32 - prefix));
  const uint32_t network = addr & mask;

  uint64_t first = 0;
  uint64_t last = count - 1;
  if (prefix <= 30) {
    first = 1;      // skip the network address
    last = count - 2; // and the broadcast address
  }
  for (uint64_t i = first; i <= last; i++) {
    hosts.push_back(ipv4ToString(network + static_cast<uint32_t>(i)));
  }
  return true;
}

} // namespace http
