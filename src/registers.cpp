// registers.cpp
//
// Each Tasmota device is simulated as a VSCP node with a register space,
// addressed by its nickname (the device index).
//
//   Page 0
//     0x00-0x0F  Output 0-15 state: 0 off, 1 on. Write 0/1 to switch,
//                any other value toggles.                          rw
//     0x10       Tasmota module number (low byte, 0 = template)     r
//     0x11       Number of outputs                                  r
//     0x12       Online (0/1)                                       r
//     0x13       Zone                                               r
//     0x14       Subzone                                            r
//     0x20-0x3F  Power W, float32 MSB first, meter 0-7              r
//     0x40-0x5F  Energy Wh, float32 MSB first, meter 0-7            r
//     0x60-0x7F  Current A, float32 MSB first, meter 0-7            r
//   0x80-0xFF    VSCP standard registers (all pages)
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman and contributors,
// the VSCP project <info@vscp.org>

#include "tasmota.h"
#include "version.h"

#include <canal.h>
#include <vscp-class.h>
#include <vscp-type.h>

#include <cstring>

static uint8_t
floatByte(const TasmotaDevice &dev, const char *quantity, int meter, int byte)
{
  auto it = dev.lastValue.find(std::string(quantity) + ":" + std::to_string(meter));
  const float f = (it == dev.lastValue.end()) ? 0.0f : static_cast<float>(it->second);
  uint32_t bits;
  memcpy(&bits, &f, sizeof(bits));
  return static_cast<uint8_t>((bits >> (8 * (3 - byte))) & 0xff);
}

uint8_t
CTasmota::readRegister(TasmotaDevice &dev, uint16_t page, uint8_t offset)
{
  if (offset >= 0x80) {
    switch (offset) {
      case 0x80: // alarm status
      case 0x83: // error counter
        return 0;
      case 0x81: // VSCP specification major version
        return 1;
      case 0x82: // VSCP specification minor version
        return 0;
      case 0x84:
      case 0x85:
      case 0x86:
      case 0x87:
      case 0x88:
        return dev.userId[offset - 0x84];
      case 0x91: // nickname
        return dev.index;
      case 0x92:
        return static_cast<uint8_t>(dev.pageSelect >> 8);
      case 0x93:
        return static_cast<uint8_t>(dev.pageSelect & 0xff);
      case 0x94: // firmware: year (two digits).month.patch of the driver
        return VSCPL2DRV_TASMOTA_MAJOR_VERSION % 100;
      case 0x95:
        return VSCPL2DRV_TASMOTA_MINOR_VERSION;
      case 0x96:
        return VSCPL2DRV_TASMOTA_PATCH_VERSION % 256;
      case 0x97: // boot loader algorithm: none
        return 0xff;
      case 0x98: // buffer size
        return 8;
      case 0x99: // register pages used
        return 1;
      default:
        break;
    }
    if ((offset >= 0xD0) && (offset <= 0xDF)) {
      return dev.guid[offset - 0xD0];
    }
    if (offset >= 0xE0) {
      const size_t i = offset - 0xE0;
      return (i < m_mdfUrl.size()) ? static_cast<uint8_t>(m_mdfUrl[i]) : 0;
    }
    return 0;
  }

  if (0 != page) {
    return 0;
  }

  if (offset <= reg::OUTPUT_LAST) {
    return (offset < dev.outputs.size() && dev.outputs[offset].on) ? 1 : 0;
  }

  switch (offset) {
    case reg::MODULE:
      return static_cast<uint8_t>(dev.info.module & 0xff);
    case reg::OUTPUT_COUNT:
      return static_cast<uint8_t>(dev.outputs.size() > 255 ? 255 : dev.outputs.size());
    case reg::ONLINE:
      return dev.online ? 1 : 0;
    case reg::ZONE:
      return dev.zone;
    case reg::SUBZONE:
      return dev.subzone;
    default:
      break;
  }

  if ((offset >= reg::POWER_FIRST) && (offset < reg::ENERGY_FIRST)) {
    const int o = offset - reg::POWER_FIRST;
    return floatByte(dev, "power", o / 4, o % 4);
  }
  if ((offset >= reg::ENERGY_FIRST) && (offset < reg::CURRENT_FIRST)) {
    const int o = offset - reg::ENERGY_FIRST;
    return floatByte(dev, "energy", o / 4, o % 4);
  }
  if (offset >= reg::CURRENT_FIRST) {
    const int o = offset - reg::CURRENT_FIRST;
    return floatByte(dev, "current", o / 4, o % 4);
  }
  return 0;
}

// Returns the value a read gives after the write
uint8_t
CTasmota::writeRegister(TasmotaDevice &dev, uint16_t page, uint8_t offset, uint8_t value)
{
  if (offset >= 0x80) {
    if ((offset >= 0x84) && (offset <= 0x88)) {
      dev.userId[offset - 0x84] = value;
      return value;
    }
    if (0x92 == offset) {
      dev.pageSelect = static_cast<uint16_t>((value << 8) | (dev.pageSelect & 0xff));
      return value;
    }
    if (0x93 == offset) {
      dev.pageSelect = static_cast<uint16_t>((dev.pageSelect & 0xff00) | value);
      return value;
    }
    return readRegister(dev, page, offset);
  }

  if ((0 == page) && (offset <= reg::OUTPUT_LAST) && (offset < dev.outputs.size())) {
    const tasmota::Action action = (0 == value)   ? tasmota::Action::Off
                                  : (1 == value) ? tasmota::Action::On
                                                 : tasmota::Action::Toggle;
    queueCommand({ dev.mac, offset, action });
    // The command runs in the worker; answer with the requested state
    return (value <= 1) ? value : (dev.outputs[offset].on ? 0 : 1);
  }

  return readRegister(dev, page, offset);
}

void
CTasmota::respondWhoIsThere(const TasmotaDevice &dev)
{
  // CLASS2.PROTOCOL, Type=32: GUID (16 bytes) + MDF URL (32 bytes)
  std::vector<uint8_t> data(dev.guid, dev.guid + 16);
  for (size_t i = 0; i < 32; i++) {
    data.push_back((i < m_mdfUrl.size()) ? static_cast<uint8_t>(m_mdfUrl[i]) : 0);
  }
  queueEvent(VSCP_CLASS2_PROTOCOL, VSCP2_TYPE_PROTOCOL_WHO_IS_THERE_RESPONSE, dev.guid, data);
}

int
CTasmota::handleProtocolEvent(uint16_t vscpType, const uint8_t *pdata, uint16_t size)
{
  std::lock_guard<std::mutex> lock(m_deviceMutex);

  if (VSCP_TYPE_PROTOCOL_WHO_IS_THERE == vscpType) {
    const uint8_t nick = (size >= 1) ? pdata[0] : 0xff;
    for (const auto &d : m_devices) {
      // Only devices that answer their status take part
      if (d.second.online && ((0xff == nick) || (nick == d.second.index))) {
        respondWhoIsThere(d.second);
      }
    }
    return CANAL_ERROR_SUCCESS;
  }

  if ((nullptr == pdata) || (size < 2)) {
    return CANAL_ERROR_SUCCESS; // not a register event for us
  }

  TasmotaDevice *dev = nullptr;
  for (auto &d : m_devices) {
    if (d.second.index == pdata[0]) {
      dev = &d.second;
      break;
    }
  }
  if (nullptr == dev) {
    return CANAL_ERROR_SUCCESS;
  }

  switch (vscpType) {
    case VSCP_TYPE_PROTOCOL_READ_REGISTER: {
      const uint8_t offset = pdata[1];
      queueEvent(VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_RW_RESPONSE, dev->guid,
                 { offset, readRegister(*dev, dev->pageSelect, offset) });
      break;
    }

    case VSCP_TYPE_PROTOCOL_WRITE_REGISTER: {
      if (size < 3) {
        return CANAL_ERROR_PARAMETER;
      }
      const uint8_t offset = pdata[1];
      queueEvent(VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_RW_RESPONSE, dev->guid,
                 { offset, writeRegister(*dev, dev->pageSelect, offset, pdata[2]) });
      break;
    }

    case VSCP_TYPE_PROTOCOL_EXTENDED_PAGE_READ: {
      // nickname, page MSB, page LSB, offset, (count, 0 = 256)
      if (size < 4) {
        return CANAL_ERROR_PARAMETER;
      }
      const uint16_t page = static_cast<uint16_t>((pdata[1] << 8) | pdata[2]);
      const uint8_t offset = pdata[3];
      unsigned count = (size >= 5) ? ((0 == pdata[4]) ? 256 : pdata[4]) : 1;
      if (offset + count > 256) {
        count = 256 - offset;
      }
      uint8_t seq = 0;
      for (unsigned i = 0; i < count; i += 4, seq++) {
        std::vector<uint8_t> data = { seq, static_cast<uint8_t>(page >> 8),
                                      static_cast<uint8_t>(page & 0xff),
                                      static_cast<uint8_t>(offset + i) };
        for (unsigned k = i; (k < count) && (k < i + 4); k++) {
          data.push_back(readRegister(*dev, page, static_cast<uint8_t>(offset + k)));
        }
        queueEvent(VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_EXTENDED_PAGE_RESPONSE,
                   dev->guid, data);
      }
      break;
    }

    case VSCP_TYPE_PROTOCOL_EXTENDED_PAGE_WRITE: {
      // nickname, page MSB, page LSB, offset, value(s)
      if (size < 5) {
        return CANAL_ERROR_PARAMETER;
      }
      const uint16_t page = static_cast<uint16_t>((pdata[1] << 8) | pdata[2]);
      const uint8_t offset = pdata[3];
      const unsigned count = (size - 4u > 4u) ? 4u : size - 4u;
      std::vector<uint8_t> data = { 0, static_cast<uint8_t>(page >> 8),
                                    static_cast<uint8_t>(page & 0xff), offset };
      for (unsigned i = 0; i < count; i++) {
        data.push_back(writeRegister(*dev, page, static_cast<uint8_t>(offset + i),
                                     pdata[4 + i]));
      }
      queueEvent(VSCP_CLASS1_PROTOCOL, VSCP_TYPE_PROTOCOL_EXTENDED_PAGE_RESPONSE,
                 dev->guid, data);
      break;
    }

    default:
      break;
  }

  return CANAL_ERROR_SUCCESS;
}
