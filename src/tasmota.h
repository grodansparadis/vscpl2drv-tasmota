// tasmota.h
//
// VSCP level II driver for devices running the Tasmota firmware on the local
// network.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to
// deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
// sell copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
// IN THE SOFTWARE.

#ifndef VSCPL2DRV_TASMOTA_H
#define VSCPL2DRV_TASMOTA_H

#include "http.h"
#include "tasmota-api.h"

#include <vscp.h>

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// ----------------------------------------------------------------------------
// A device from the 'devices' list of the configuration file. Matched
// against found devices on host or MAC address.
// ----------------------------------------------------------------------------

struct DeviceConfig {
  std::string host;         // "192.168.1.20" or "192.168.1.20:8080"
  std::string mac;          // normalised MAC (match devices found by a scan)
  std::string name;         // name used in logs (default: from the device)
  bool hasPassword = false; // the web user name is always "admin"
  std::string password;
  int index = -1;           // node nickname (-1 = next free)
  int zone = -1;            // -1 = the global zone
  int subzone = -1;         // -1 = the device index
  bool hasGuid = false;
  uint8_t guid[16] = { 0 };
};

// ----------------------------------------------------------------------------
// A Tasmota device, simulated as a VSCP node
// ----------------------------------------------------------------------------

// Page 0 register map (see registers.cpp and docs/registers.md)
namespace reg {
constexpr uint8_t OUTPUT_FIRST = 0x00; // output 0-15 state: 0 off, 1 on
constexpr uint8_t OUTPUT_LAST = 0x0F;
constexpr uint8_t MODULE = 0x10;      // Tasmota module number (0 = template)
constexpr uint8_t OUTPUT_COUNT = 0x11;
constexpr uint8_t ONLINE = 0x12;
constexpr uint8_t ZONE = 0x13;
constexpr uint8_t SUBZONE = 0x14;
constexpr uint8_t POWER_FIRST = 0x20;   // float32 W, meter 0-7, MSB first
constexpr uint8_t ENERGY_FIRST = 0x40;  // float32 Wh, meter 0-7
constexpr uint8_t CURRENT_FIRST = 0x60; // float32 A, meter 0-7
constexpr int METER_REGS = 8;           // meters with registers
} // namespace reg

struct TasmotaDevice {
  std::string mac;          // key
  std::string host;         // host[:port] it is reached on
  tasmota::DeviceInfo info;
  std::string name;
  std::string password;     // web password, empty = none

  uint8_t index = 0;        // node nickname
  uint8_t zone = 0;
  uint8_t subzone = 0;
  uint8_t guid[16] = { 0 };

  bool online = false;
  int failures = 0;         // failed polls in a row
  std::string lastError;    // why the last poll failed (logged on change)
  std::chrono::steady_clock::time_point nextPoll;
  std::chrono::steady_clock::time_point nextFullReport;

  std::vector<tasmota::Output> outputs;       // last known
  std::map<std::string, double> lastSent;    // "quantity:index" -> value
  std::map<std::string, double> lastValue;   // latest value, for registers

  // Simulated node registers
  uint16_t pageSelect = 0;
  uint8_t userId[5] = { 0 };
};

// A request to switch outputs, queued by writeEvent and done by the worker
struct Command {
  std::string mac;
  int output = -1;          // index in TasmotaDevice::outputs, -1 = all
  tasmota::Action action = tasmota::Action::On;
};

// ----------------------------------------------------------------------------
// The driver
// ----------------------------------------------------------------------------

class CTasmota {
public:
  CTasmota();
  ~CTasmota();

  // Read the configuration and start the worker thread. pGuid is the
  // interface GUID on string form ("FF:FF:...") or nullptr.
  bool open(const std::string &pathConfig, const char *pGuid);
  void close();

  // Event from the VSCP daemon. Returns a CANAL_ERROR_... code.
  int writeEvent(const vscpEvent *pEvent);

  // Blocking fetch of the next event (timeout in milliseconds). On success
  // the caller owns pEvent->pdata (allocated with new[]).
  int readEvent(vscpEvent *pEvent, unsigned long timeoutMs);

private:
  bool loadConfig(const std::string &path);
  void setupLogging(const nlohmann::json &cfg);

  void workerLoop();
  void scanLoop();
  void discover();
  void pollDevices(bool all);
  void runCommands();
  void sendHeartbeats();

  // m_deviceMutex must be held for these
  TasmotaDevice *registerDevice(const std::string &host,
                               const tasmota::DeviceInfo &info,
                               const DeviceConfig *cfg);
  const DeviceConfig *findConfig(const std::string &host, const std::string &mac);
  void applyStatus(TasmotaDevice &dev, const tasmota::Status &status);
  void setOffline(TasmotaDevice &dev, const std::string &why);
  std::string baseUrl(const std::string &host) const;
  http::Request makeRequest(const TasmotaDevice &dev, const std::string &path) const;
  std::string passwordFor(const std::string &host) const;

  // Events
  void emitOnOff(const TasmotaDevice &dev, int channel, bool on);
  void emitMeasurement(const TasmotaDevice &dev,
                       const tasmota::Reading &reading);
  void emitNewNode(const TasmotaDevice &dev);
  void queueEvent(uint16_t vscpClass,
                  uint16_t vscpType,
                  const uint8_t *guid,
                  const std::vector<uint8_t> &data,
                  uint8_t priority = VSCP_PRIORITY_NORMAL);

  int handleControl(uint16_t vscpType,
                    const uint8_t *pdata,
                    uint16_t size,
                    const uint8_t *destGuid);
  void queueCommand(const Command &cmd);

  // Simulated VSCP nodes (registers.cpp). m_deviceMutex must be held.
  uint8_t readRegister(TasmotaDevice &dev, uint16_t page, uint8_t offset);
  uint8_t writeRegister(TasmotaDevice &dev, uint16_t page, uint8_t offset, uint8_t value);
  int handleProtocolEvent(uint16_t vscpType, const uint8_t *pdata, uint16_t size);
  void respondWhoIsThere(const TasmotaDevice &dev);

  // --- configuration -------------------------------------------------------
  std::string m_password;            // web password of all devices
  std::vector<std::string> m_scan;   // CIDR networks to scan
  unsigned m_scanInterval = 600;     // s, 0 = scan only at start
  int m_scanPort = 80;
  long m_scanTimeout = 1500;         // ms
  int m_scanParallel = 32;           // concurrent scan requests
  int m_parallel = 64;               // concurrent polls/commands
  long m_requestTimeout = 3000;      // ms
  unsigned m_pollInterval = 5;       // s
  unsigned m_heartbeatInterval = 60; // s, 0 = no heartbeats
  unsigned m_measurementInterval = 60; // s, 0 = changes only
  unsigned m_retryInterval = 30;     // s, offline devices
  int m_offlineAfter = 3;            // failed polls
  uint8_t m_zone = 0;
  std::string m_mdfUrl;              // max 32 characters, no "http://"
  std::map<tasmota::Quantity, double> m_deadband;
  std::vector<DeviceConfig> m_configs;

  // --- state ---------------------------------------------------------------
  uint8_t m_guid[16] = { 0 };        // interface GUID
  std::shared_ptr<spdlog::logger> m_log;

  std::mutex m_deviceMutex;
  std::map<std::string, TasmotaDevice> m_devices; // keyed on MAC
  bool m_indexUsed[256] = { false };
  bool m_indexReserved[256] = { false };
  int m_nextIndex = 0;

  std::mutex m_cmdMutex;
  std::deque<Command> m_commands;
  std::atomic<bool> m_pollNow { false };
  int m_scans = 0;                            // network scans done
  std::set<std::string> m_authWarned;         // hosts warned about a password
  std::chrono::steady_clock::time_point m_lastScan;

  std::mutex m_queueMutex;
  std::condition_variable m_queueCond;
  std::deque<vscpEvent *> m_queue;

  std::mutex m_wakeMutex;
  std::condition_variable m_wakeCond;
  std::thread m_worker;
  std::thread m_scanner;
  std::atomic<bool> m_run { false };
};

#endif // VSCPL2DRV_TASMOTA_H
