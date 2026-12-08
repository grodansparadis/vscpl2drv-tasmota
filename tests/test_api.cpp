// test_api.cpp
//
// Unit tests for the Tasmota API layer (tasmota-api.cpp) and the CIDR helper.
// The basic-*.json fixtures in tests/fixtures are responses from a real
// Sonoff Basic (Tasmota 15.1.0) with the MAC address, addresses and Wi-Fi
// names replaced. The doc-*.json fixtures are written in the format the
// Tasmota documentation gives, for devices with energy monitors and several
// relays.
//
//   test_api <fixtures directory>
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#include "http.h"
#include "tasmota-api.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

using json = nlohmann::json;
using namespace tasmota;

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                    \
  do {                                                                                 \
    g_checks++;                                                                        \
    if (!(cond)) {                                                                     \
      g_failed++;                                                                      \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);         \
    }                                                                                  \
  } while (0)

static std::string g_dir;

static json
load(const char *name)
{
  std::ifstream in(g_dir + "/" + name);
  if (!in.is_open()) {
    fprintf(stderr, "Cannot open fixture %s\n", name);
    g_failed++;
    return json();
  }
  return json::parse(in);
}

static bool
reading(const Status &st, Quantity q, int index, double &value)
{
  for (const auto &r : st.readings) {
    if ((r.quantity == q) && (r.index == index)) {
      value = r.value;
      return true;
    }
  }
  return false;
}

static bool
near(double a, double b)
{
  return std::fabs(a - b) < 1e-6;
}

static void
testDeviceInfo()
{
  DeviceInfo info;
  std::string err;

  CHECK(parseDeviceInfo(load("basic-status0.json"), info, err));
  CHECK("0A1B2C3D4E5F" == info.mac);
  CHECK(1 == info.module);
  CHECK("Tasmota" == info.deviceName);
  CHECK("Tasmota" == info.friendlyName);
  CHECK("tasmota_3D4E5F" == info.topic);
  CHECK("tasmota-3D4E5F-3679" == info.hostname);
  CHECK("15.1.0(release-tasmota)" == info.firmware);
  CHECK("ESP8266EX" == info.hardware);

  // Not Tasmota
  CHECK(!parseDeviceInfo(json::parse(R"({"type":"SHPLG-S","mac":"0A1B2C3D4E5F"})"), info, err));
  CHECK(!parseDeviceInfo(json::parse("[]"), info, err));
  CHECK(!parseDeviceInfo(
    json::parse(R"({"StatusNET":{"Mac":"nonsense"},"StatusFWR":{"Version":"1"}})"), info, err));
  // A device with a web password
  const json warn = json::parse(R"({"WARNING":"Need user=<username>&password=<password>"})");
  CHECK(isAuthWarning(warn));
  CHECK(!parseDeviceInfo(warn, info, err));
  CHECK(!isAuthWarning(load("basic-power1.json")));
  // Old firmware: FriendlyName is a string
  CHECK(parseDeviceInfo(json::parse(R"({"Status":{"Module":18,"FriendlyName":"Hall"},
      "StatusNET":{"Mac":"60:01:94:07:31:d0"},"StatusFWR":{"Version":"6.6.0"}})"),
                        info,
                        err));
  CHECK(("Hall" == info.friendlyName) && (18 == info.module) && ("6001940731D0" == info.mac));
}

static void
testState()
{
  Status st;
  std::string err;

  // One relay: "POWER"
  CHECK(parseState(load("basic-status11.json"), st, err));
  CHECK((1 == st.outputs.size()) && (1 == st.outputs[0].id) && !st.outputs[0].on);
  CHECK(parseState(load("basic-status0.json"), st, err)); // Status 0 has StatusSTS too
  CHECK(1 == st.outputs.size());

  // Four relays, in order
  CHECK(parseState(load("doc-4ch-status11.json"), st, err));
  CHECK(4 == st.outputs.size());
  if (4 == st.outputs.size()) {
    CHECK((1 == st.outputs[0].id) && st.outputs[0].on);
    CHECK((2 == st.outputs[1].id) && !st.outputs[1].on);
    CHECK((4 == st.outputs[3].id) && st.outputs[3].on);
  }

  // Out of order, a non-relay key starting with POWER, and no relays
  CHECK(parseState(json::parse(R"({"StatusSTS":{"POWER2":"ON","POWER1":"OFF","POWERX":"ON",
                                   "POWER99":"ON"}})"),
                   st,
                   err));
  CHECK((2 == st.outputs.size()) && (1 == st.outputs[0].id) && (2 == st.outputs[1].id) &&
        st.outputs[1].on);
  CHECK(parseState(json::parse(R"({"StatusSTS":{"Time":"x"}})"), st, err) && st.outputs.empty());

  CHECK(!parseState(json::parse(R"({"WARNING":"Need user=<username>&password=<password>"})"), st, err));
  CHECK(err.find("password") != std::string::npos);
  CHECK(!parseState(json::parse(R"({"Command":"Unknown"})"), st, err));
}

static void
testSensors()
{
  Status st;
  std::string err;
  double v = 0;

  // No energy monitor: no readings, no error
  CHECK(parseSensors(load("basic-status10.json"), st, err));
  CHECK(st.readings.empty());

  // Single channel (POW R2). Total is kWh, reported as Wh.
  CHECK(parseSensors(load("doc-pow-status10.json"), st, err));
  CHECK(reading(st, Quantity::Power, 0, v) && (std::fabs(v - 61) < 1e-9));
  CHECK(reading(st, Quantity::Voltage, 0, v) && (std::fabs(v - 231) < 1e-9));
  CHECK(reading(st, Quantity::Current, 0, v) && (std::fabs(v - 0.295) < 1e-9));
  CHECK(reading(st, Quantity::PowerFactor, 0, v) && (std::fabs(v - 0.89) < 1e-9));
  CHECK(reading(st, Quantity::Energy, 0, v) && (std::fabs(v - 123456) < 1e-6));
  CHECK(5 == st.readings.size());

  // Two channels: arrays per channel, the voltage once
  CHECK(parseSensors(load("doc-dual-status10.json"), st, err));
  CHECK(reading(st, Quantity::Power, 0, v) && (std::fabs(v - 25) < 1e-9));
  CHECK(reading(st, Quantity::Power, 1, v) && (std::fabs(v - 0) < 1e-9));
  CHECK(reading(st, Quantity::Current, 0, v) && (std::fabs(v - 0.13) < 1e-9));
  CHECK(reading(st, Quantity::Energy, 1, v) && (std::fabs(v - 1024) < 1e-6));
  CHECK(reading(st, Quantity::Voltage, 0, v) && (std::fabs(v - 230) < 1e-9));
  CHECK(!reading(st, Quantity::Voltage, 1, v));

  CHECK(!parseSensors(json::parse(R"({"StatusSTS":{}})"), st, err));
  CHECK(!parseSensors(json::parse(R"({"WARNING":"Need user=<username>&password=<password>"})"), st, err));
}

static void
testCommands()
{
  CHECK("/cm?cmnd=Status%200" == statusAllPath());
  CHECK("/cm?cmnd=Status%2011" == statePath());
  CHECK("/cm?cmnd=Status%2010" == sensorPath());

  Output o;
  o.id = 1;
  CHECK("/cm?cmnd=Power1%20On" == controlPath(o, Action::On));
  o.id = 3;
  CHECK("/cm?cmnd=Power3%20Off" == controlPath(o, Action::Off));
  CHECK("/cm?cmnd=Power3%20Toggle" == controlPath(o, Action::Toggle));

  CHECK("/cm?cmnd=Status%2011" == withAuth(statePath(), ""));
  CHECK("/cm?cmnd=Status%2011&user=admin&password=s3cret" == withAuth(statePath(), "s3cret"));
  CHECK("/cm?cmnd=Power1%20On&user=admin&password=a%26b%3Dc%20d%25" ==
        withAuth(controlPath({ 1, false }, Action::On), "a&b=c d%"));
}

static void
testHelpers()
{
  CHECK("A8032AB12345" == normaliseMac("a8:03:2a:b1:23:45"));
  CHECK("A8032AB12345" == normaliseMac("A8032AB12345"));
  CHECK("A8032AB12345" == normaliseMac("a8-03-2a-b1-23-45"));
  CHECK(normaliseMac("A8032AB1234").empty());
  CHECK(normaliseMac("G8032AB12345").empty());

  std::vector<std::string> hosts;
  std::string err;
  CHECK(http::expandCidr("192.168.1.0/30", hosts, err));
  CHECK((2 == hosts.size()) && ("192.168.1.1" == hosts[0]) && ("192.168.1.2" == hosts[1]));
  hosts.clear();
  CHECK(http::expandCidr("10.0.0.7", hosts, err) && (1 == hosts.size()) && ("10.0.0.7" == hosts[0]));
  hosts.clear();
  CHECK(http::expandCidr("192.168.1.56/29", hosts, err) && (6 == hosts.size()) &&
        ("192.168.1.57" == hosts[0]) && ("192.168.1.62" == hosts[5]));
  hosts.clear();
  CHECK(http::expandCidr("10.0.0.0/31", hosts, err) && (2 == hosts.size()));
  CHECK(!http::expandCidr("10.0.0.0/16", hosts, err)); // over the limit
  CHECK(!http::expandCidr("10.0.0/24", hosts, err));
  CHECK(!http::expandCidr("10.0.0.256", hosts, err));
  CHECK(!http::expandCidr("10.0.0.0/33", hosts, err));
}

int
main(int argc, char **argv)
{
  g_dir = (argc > 1) ? argv[1] : "fixtures";

  testDeviceInfo();
  testState();
  testSensors();
  testCommands();
  testHelpers();

  printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
