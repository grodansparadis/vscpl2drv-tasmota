// tasmota-api.cpp
//
// The Tasmota HTTP command API. See tasmota-api.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#include "tasmota-api.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

using json = nlohmann::json;

namespace tasmota {

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------

// Percent-encode everything but unreserved characters (RFC 3986)
static std::string
urlEncode(const std::string &s)
{
  std::string out;
  for (unsigned char c : s) {
    if (isalnum(c) || ('-' == c) || ('_' == c) || ('.' == c) || ('~' == c)) {
      out += static_cast<char>(c);
    }
    else {
      char buf[4];
      snprintf(buf, sizeof(buf), "%%%02X", c);
      out += buf;
    }
  }
  return out;
}

// The object under key, also when the response is the bare object: Status 0
// gives {"StatusSTS":{...}, ...}, Status 11 gives {"StatusSTS":{...}}
static const json *
section(const json &j, const char *key)
{
  if (j.is_object() && j.contains(key) && j[key].is_object()) {
    return &j[key];
  }
  return nullptr;
}

// Add a reading from an ENERGY value that is a number (meter 0) or an array
// of numbers (one per channel)
static void
addReadings(Status &status, Quantity q, const json &energy, const char *key, double scale = 1.0)
{
  if (!energy.contains(key)) {
    return;
  }
  const json &v = energy[key];
  if (v.is_number()) {
    status.readings.push_back({ q, 0, v.get<double>() * scale });
  }
  else if (v.is_array()) {
    for (size_t i = 0; i < v.size(); i++) {
      if (v[i].is_number()) {
        status.readings.push_back({ q, static_cast<int>(i), v[i].get<double>() * scale });
      }
    }
  }
}

// ----------------------------------------------------------------------------
// Paths
// ----------------------------------------------------------------------------

std::string
statusAllPath()
{
  return "/cm?cmnd=Status%200";
}

std::string
statePath()
{
  return "/cm?cmnd=Status%2011";
}

std::string
sensorPath()
{
  return "/cm?cmnd=Status%2010";
}

std::string
controlPath(const Output &output, Action action)
{
  const char *what = "On";
  switch (action) {
    case Action::On:
      what = "On";
      break;
    case Action::Off:
      what = "Off";
      break;
    case Action::Toggle:
      what = "Toggle";
      break;
  }
  return "/cm?cmnd=Power" + std::to_string(output.id) + "%20" + what;
}

std::string
withAuth(const std::string &path, const std::string &password)
{
  if (password.empty()) {
    return path;
  }
  // The web user name is always "admin"
  const char sep = (path.find('?') == std::string::npos) ? '?' : '&';
  return path + sep + "user=admin&password=" + urlEncode(password);
}

bool
isAuthWarning(const json &j)
{
  if (!j.is_object() || !j.contains("WARNING") || !j["WARNING"].is_string()) {
    return false;
  }
  return j["WARNING"].get<std::string>().find("password") != std::string::npos;
}

// ----------------------------------------------------------------------------
// Parsing
// ----------------------------------------------------------------------------

bool
parseDeviceInfo(const json &j, DeviceInfo &info, std::string &err)
{
  info = DeviceInfo();

  const json *net = section(j, "StatusNET");
  const json *fwr = section(j, "StatusFWR");
  if ((nullptr == net) || (nullptr == fwr)) {
    err = "no StatusNET/StatusFWR (not a Tasmota device)";
    return false;
  }

  if (!net->contains("Mac") || !(*net)["Mac"].is_string()) {
    err = "no MAC address in StatusNET";
    return false;
  }
  info.mac = normaliseMac((*net)["Mac"].get<std::string>());
  if (info.mac.empty()) {
    err = "invalid MAC address in StatusNET";
    return false;
  }
  info.hostname = net->value("Hostname", "");
  info.firmware = fwr->value("Version", "");
  info.hardware = fwr->value("Hardware", "");

  if (const json *st = section(j, "Status")) {
    if (st->contains("Module") && (*st)["Module"].is_number_integer()) {
      info.module = (*st)["Module"].get<int>();
    }
    info.deviceName = st->value("DeviceName", "");
    info.topic = st->value("Topic", "");
    if (st->contains("FriendlyName")) {
      const json &fn = (*st)["FriendlyName"];
      if (fn.is_array() && !fn.empty() && fn[0].is_string()) {
        info.friendlyName = fn[0].get<std::string>();
      }
      else if (fn.is_string()) {
        info.friendlyName = fn.get<std::string>(); // old firmware
      }
    }
  }

  return true;
}

bool
parseState(const json &j, Status &status, std::string &err)
{
  status.outputs.clear();

  if (isAuthWarning(j)) {
    err = "password needed or wrong";
    return false;
  }
  const json *sts = section(j, "StatusSTS");
  if (nullptr == sts) {
    err = "no StatusSTS in the response";
    return false;
  }

  // POWER (one output) or POWER1, POWER2, ... (several)
  for (auto it = sts->begin(); it != sts->end(); ++it) {
    const std::string &key = it.key();
    if ((key.compare(0, 5, "POWER") != 0) || !it.value().is_string()) {
      continue;
    }
    int id = 1;
    if (key.size() > 5) {
      const std::string num = key.substr(5);
      if (!std::all_of(num.begin(), num.end(), [](unsigned char c) { return isdigit(c); })) {
        continue;
      }
      id = atoi(num.c_str());
      if ((id < 1) || (id > 32)) {
        continue;
      }
    }
    const std::string v = it.value().get<std::string>();
    Output o;
    o.id = id;
    o.on = (v == "ON");
    // POWER and POWER1 never both appear; keep the first if they do
    bool dup = false;
    for (const auto &e : status.outputs) {
      dup = dup || (e.id == id);
    }
    if (!dup) {
      status.outputs.push_back(o);
    }
  }

  std::sort(status.outputs.begin(), status.outputs.end(), [](const Output &a, const Output &b) {
    return a.id < b.id;
  });
  return true;
}

bool
parseSensors(const json &j, Status &status, std::string &err)
{
  status.readings.clear();

  if (isAuthWarning(j)) {
    err = "password needed or wrong";
    return false;
  }
  const json *sns = section(j, "StatusSNS");
  if (nullptr == sns) {
    err = "no StatusSNS in the response";
    return false;
  }

  const json *energy = section(*sns, "ENERGY");
  if (nullptr == energy) {
    return true; // no energy monitor
  }

  addReadings(status, Quantity::Power, *energy, "Power");
  addReadings(status, Quantity::Current, *energy, "Current");
  addReadings(status, Quantity::Voltage, *energy, "Voltage");
  addReadings(status, Quantity::PowerFactor, *energy, "Factor");
  addReadings(status, Quantity::Energy, *energy, "Total", 1000.0); // kWh -> Wh
  return true;
}

std::string
normaliseMac(const std::string &mac)
{
  std::string out;
  for (char c : mac) {
    if ((':' == c) || ('-' == c) || ('.' == c)) {
      continue;
    }
    if (!isxdigit(static_cast<unsigned char>(c))) {
      return "";
    }
    out += static_cast<char>(toupper(static_cast<unsigned char>(c)));
  }
  return (12 == out.size()) ? out : "";
}

const char *
quantityName(Quantity q)
{
  switch (q) {
    case Quantity::Power:
      return "power";
    case Quantity::Current:
      return "current";
    case Quantity::Voltage:
      return "voltage";
    case Quantity::Energy:
      return "energy";
    case Quantity::PowerFactor:
      return "power-factor";
  }
  return "?";
}

} // namespace tasmota
