// tasmota-api.h
//
// The Tasmota HTTP command API (GET /cm?cmnd=...), reduced to what the
// driver needs: device identity, the state of the relays/lights, the energy
// meter readings and the commands that switch an output.
//
//   GET /cm?cmnd=Status%200     everything: identity (StatusNET.Mac,
//                               StatusFWR.Version, Status.DeviceName ...)
//   GET /cm?cmnd=Status%2011    StatusSTS: POWER, POWER1, POWER2 ... "ON"/"OFF"
//   GET /cm?cmnd=Status%2010    StatusSNS: ENERGY {Power, Voltage, Current,
//                               Factor, Total (kWh) ...}
//   GET /cm?cmnd=Power1%20On    switch output 1 (On, Off, Toggle)
//
// A device with a web password answers every command that comes without
// user=admin&password=<password> (or with a wrong password) with
//   {"WARNING":"Need user=<username>&password=<password>"}
// so it can still be recognised as a Tasmota device.
//
// Everything here is free of I/O so it can be unit tested.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#ifndef VSCPL2DRV_TASMOTA_API_H
#define VSCPL2DRV_TASMOTA_API_H

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace tasmota {

// What Status 0 tells about a device
struct DeviceInfo {
  std::string mac;          // 12 upper case hex digits, no separators
  int module = 0;           // Status.Module (0 = template)
  std::string deviceName;   // Status.DeviceName
  std::string friendlyName; // Status.FriendlyName[0]
  std::string topic;        // Status.Topic (MQTT topic, unique per device)
  std::string hostname;     // StatusNET.Hostname
  std::string firmware;     // StatusFWR.Version
  std::string hardware;     // StatusFWR.Hardware (ESP8266EX, ESP32-C3 ...)
};

// A switchable output: relay or light (POWER<n>)
struct Output {
  int id = 1;               // Tasmota output number: POWER and POWER1 are 1
  bool on = false;
};

enum class Quantity { Power, Current, Voltage, Energy, PowerFactor };

// One meter value. index is the meter channel: 0 for single channel energy
// monitors, the channel (0, 1, ...) for multi channel ones.
struct Reading {
  Quantity quantity = Quantity::Power;
  int index = 0;
  double value = 0;         // W, A, V, Wh or power factor (-1 - 1)
};

struct Status {
  std::vector<Output> outputs;   // sorted on id
  std::vector<Reading> readings;
};

enum class Action { On, Off, Toggle };

// Command paths (with query), without authentication
std::string statusAllPath();     // Status 0
std::string statePath();         // Status 11
std::string sensorPath();        // Status 10
std::string controlPath(const Output &output, Action action);

// Add user=admin&password=<password> (URL encoded) to a command path.
// Nothing is added for an empty password.
std::string withAuth(const std::string &path, const std::string &password);

// True if the response is the "Need user=...&password=..." warning a device
// with a web password gives without (or with wrong) credentials
bool isAuthWarning(const nlohmann::json &j);

// Parse the response of Status 0. Returns false (with err set) if it is not
// a Tasmota device.
bool parseDeviceInfo(const nlohmann::json &j, DeviceInfo &info, std::string &err);

// Parse the outputs of a Status 11 (or Status 0) response into
// status.outputs
bool parseState(const nlohmann::json &j, Status &status, std::string &err);

// Parse the energy readings of a Status 10 (or Status 0) response into
// status.readings. A device without an energy monitor has none; that is not
// an error.
bool parseSensors(const nlohmann::json &j, Status &status, std::string &err);

// Normalise a MAC address ("60:01:94:07:31:d0", "60-01-94-07-31-D0") to 12
// upper case hex digits. Returns an empty string if it is not a MAC address.
std::string normaliseMac(const std::string &mac);

// Name of a quantity, for logs
const char *quantityName(Quantity q);

} // namespace tasmota

#endif // VSCPL2DRV_TASMOTA_API_H
