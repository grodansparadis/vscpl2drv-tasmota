// main.cpp
//
// Test application for the vscpl2drv-tasmota driver. Opens the driver with a
// configuration file through its exported VSCP level II API, prints every
// event it sends (decoded), and sends events to it from commands on stdin.
//
//   testapp <config.json> [seconds]
//
// With [seconds] the program runs that long and exits (stdin is not read).
//
// Commands:
//   on <channel|255> [zone] [subzone]      CLASS1.CONTROL TurnOn
//   off <channel|255> [zone] [subzone]     CLASS1.CONTROL TurnOff
//   toggle <channel|255> [zone] [subzone]  CLASS1.CONTROL Toggle state
//   read <nickname> <register>             CLASS1.PROTOCOL Read register
//   write <nickname> <register> <value>    CLASS1.PROTOCOL Write register
//   who [nickname]                         CLASS1.PROTOCOL Who is there?
//   quit
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#include <canal.h>
#include <vscp-class.h>
#include <vscp-type.h>
#include <vscp.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

extern "C" {
long VSCPOpen(const char *config_path, const char *guid);
int VSCPClose(long handle);
int VSCPWrite(long handle, const vscpEvent *event, unsigned long timeout);
int VSCPRead(long handle, vscpEvent *event, unsigned long timeout);
unsigned long VSCPGetVersion(void);
const char *VSCPGetVendorString(void);
}

static std::string
guidStr(const uint8_t *g)
{
  char buf[64];
  snprintf(buf, sizeof(buf), "..:%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X", g[8], g[9], g[10],
           g[11], g[12], g[13], g[14], g[15]);
  return buf;
}

static float
getFloat(const uint8_t *p)
{
  uint32_t bits = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
                  (static_cast<uint32_t>(p[2]) << 8) | p[3];
  float f;
  memcpy(&f, &bits, sizeof(f));
  return f;
}

static void
printEvent(const vscpEvent &ev)
{
  const uint8_t *d = ev.pdata;
  std::string what;
  char buf[160];

  if ((VSCP_CLASS1_MEASUREMENT == ev.vscp_class) && (5 == ev.sizeData) && ((d[0] & 0xE0) == 0xA0)) {
    const char *name = "?";
    const char *unit = "";
    switch (ev.vscp_type) {
      case VSCP_TYPE_MEASUREMENT_POWER:
        name = "power", unit = "W";
        break;
      case VSCP_TYPE_MEASUREMENT_ELECTRIC_CURRENT:
        name = "current", unit = "A";
        break;
      case VSCP_TYPE_MEASUREMENT_ELECTRICAL_POTENTIAL:
        name = "voltage", unit = "V";
        break;
      case VSCP_TYPE_MEASUREMENT_ENERGY:
        name = "energy", unit = ((d[0] >> 3) & 3) == 2 ? "Wh" : "?";
        break;
      case VSCP_TYPE_MEASUREMENT_POWER_FACTOR:
        name = "power factor";
        break;
    }
    snprintf(buf, sizeof(buf), "MEASUREMENT %s meter %d = %g %s", name, d[0] & 7, getFloat(d + 1), unit);
    what = buf;
  }
  else if ((VSCP_CLASS1_INFORMATION == ev.vscp_class) && (ev.sizeData >= 3)) {
    const char *t = (VSCP_TYPE_INFORMATION_ON == ev.vscp_type)    ? "ON"
                    : (VSCP_TYPE_INFORMATION_OFF == ev.vscp_type) ? "OFF"
                    : (VSCP_TYPE_INFORMATION_NODE_HEARTBEAT == ev.vscp_type) ? "HEARTBEAT"
                                                                             : "INFORMATION";
    snprintf(buf, sizeof(buf), "%s channel %d zone %d subzone %d", t, d[0], d[1], d[2]);
    what = buf;
  }
  else if ((VSCP_CLASS1_PROTOCOL == ev.vscp_class) &&
           (VSCP_TYPE_PROTOCOL_NEW_NODE_ONLINE == ev.vscp_type) && (ev.sizeData >= 1)) {
    snprintf(buf, sizeof(buf), "NEW NODE ONLINE nickname %d", d[0]);
    what = buf;
  }
  else if ((VSCP_CLASS1_PROTOCOL == ev.vscp_class) && (VSCP_TYPE_PROTOCOL_RW_RESPONSE == ev.vscp_type) &&
           (ev.sizeData >= 2)) {
    snprintf(buf, sizeof(buf), "REGISTER 0x%02X = %d (0x%02X)", d[0], d[1], d[1]);
    what = buf;
  }
  else if ((VSCP_CLASS2_PROTOCOL == ev.vscp_class) && (32 == ev.vscp_type) && (ev.sizeData >= 48)) {
    std::string mdf(reinterpret_cast<const char *>(d + 16), strnlen(reinterpret_cast<const char *>(d + 16), 32));
    what = "WHO IS THERE RESPONSE mdf='" + mdf + "'";
  }
  else {
    snprintf(buf, sizeof(buf), "class %d type %d, %d data byte(s)", ev.vscp_class, ev.vscp_type, ev.sizeData);
    what = buf;
  }

  printf("%s  %s\n", guidStr(ev.GUID).c_str(), what.c_str());
  fflush(stdout);
}

static void
send(long h, uint16_t cls, uint16_t type, const std::vector<uint8_t> &data)
{
  vscpEvent ev;
  memset(&ev, 0, sizeof(ev));
  ev.vscp_class = cls;
  ev.vscp_type = type;
  ev.sizeData = static_cast<uint16_t>(data.size());
  ev.pdata = const_cast<uint8_t *>(data.data());
  const int rv = VSCPWrite(h, &ev, 1000);
  if (CANAL_ERROR_SUCCESS != rv) {
    printf("VSCPWrite returned %d\n", rv);
  }
}

int
main(int argc, char **argv)
{
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <config.json> [seconds]\n", argv[0]);
    return 1;
  }

  const unsigned long v = VSCPGetVersion();
  printf("%s, version %lu.%lu.%lu\n", VSCPGetVendorString(), (v >> 24) & 0xff, (v >> 16) & 0xff,
         (v >> 8) & 0xff);

  const long h = VSCPOpen(argv[1], nullptr);
  if (0 == h) {
    fprintf(stderr, "VSCPOpen failed\n");
    return 1;
  }

  std::atomic<bool> run { true };
  std::thread reader([&]() {
    while (run) {
      vscpEvent ev;
      memset(&ev, 0, sizeof(ev));
      if (CANAL_ERROR_SUCCESS == VSCPRead(h, &ev, 200)) {
        printEvent(ev);
        delete[] ev.pdata;
      }
    }
  });

  if (argc >= 3) {
    std::this_thread::sleep_for(std::chrono::seconds(atoi(argv[2])));
  }
  else {
    std::string line;
    while (std::getline(std::cin, line)) {
      std::istringstream in(line);
      std::string cmd;
      in >> cmd;
      std::vector<int> a;
      int x;
      while (in >> x) {
        a.push_back(x);
      }
      auto arg = [&](size_t i, int def) { return (i < a.size()) ? a[i] : def; };

      if ("quit" == cmd) {
        break;
      }
      else if (("on" == cmd) || ("off" == cmd) || ("toggle" == cmd)) {
        const uint16_t t = ("on" == cmd)    ? VSCP_TYPE_CONTROL_TURNON
                           : ("off" == cmd) ? VSCP_TYPE_CONTROL_TURNOFF
                                            : VSCP_TYPE_CONTROL_TOGGLE_STATE;
        send(h, VSCP_CLASS1_CONTROL, t,
             { static_cast<uint8_t>(arg(0, 255)), static_cast<uint8_t>(arg(1, 255)),
               static_cast<uint8_t>(arg(2, 255)) });
      }
      else if (("read" == cmd) && (a.size() >= 2)) {
        send(h, VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_READ_REGISTER,
             { static_cast<uint8_t>(a[0]), static_cast<uint8_t>(a[1]) });
      }
      else if (("write" == cmd) && (a.size() >= 3)) {
        send(h, VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_WRITE_REGISTER,
             { static_cast<uint8_t>(a[0]), static_cast<uint8_t>(a[1]), static_cast<uint8_t>(a[2]) });
      }
      else if ("who" == cmd) {
        send(h, VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_WHO_IS_THERE,
             { static_cast<uint8_t>(arg(0, 255)) });
      }
      else if (!cmd.empty()) {
        printf("Commands: on|off|toggle <channel> [zone] [subzone], read <nick> <reg>, "
               "write <nick> <reg> <value>, who [nick], quit\n");
      }
    }
  }

  run = false;
  reader.join();
  VSCPClose(h);
  return 0;
}
