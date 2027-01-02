// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_tables.cpp
 * @brief The report layouts, sensor tables, register constants, enumeration numbers, configuration
 * limits and integer maths the driver states, each checked value by value.
 */
#include <array>
#include <cmath>
#include <numbers>
#include <string>

#include "bno08x.hpp"
#include "test_harness.hpp"

using namespace bno08x;

namespace {

struct Layout {
  uint8_t id;
  uint8_t length;          // bytes of the report, 0 without a layout
  bool low_byte_only;      // the manual uses the low byte of the 16-bit value
  const char* fields;      // kind and offset: b U8, s S16, u U16, w U32, i S32
  int hub_timestamp_field; // 255 none
};

// RM Figures 82 to 122, one row per report ID.
constexpr Layout kLayouts[] = {
    {0x00, 0, false, "", 255},
    {0x01, 10, false, "s4 s6 s8", 255},
    {0x02, 10, false, "s4 s6 s8", 255},
    {0x03, 10, false, "s4 s6 s8", 255},
    {0x04, 10, false, "s4 s6 s8", 255},
    {0x05, 14, false, "s4 s6 s8 s10 s12", 255},
    {0x06, 10, false, "s4 s6 s8", 255},
    {0x07, 16, false, "s4 s6 s8 s10 s12 s14", 255},
    {0x08, 12, false, "s4 s6 s8 s10", 255},
    {0x09, 14, false, "s4 s6 s8 s10 s12", 255},
    {0x0A, 8, false, "w4", 255},
    {0x0B, 8, false, "w4", 255},
    {0x0C, 6, false, "s4", 255},
    {0x0D, 6, false, "s4", 255},
    {0x0E, 6, false, "s4", 255},
    {0x0F, 16, false, "s4 s6 s8 s10 s12 s14", 255},
    {0x10, 5, false, "b4", 255},
    {0x11, 12, false, "w4 u8", 255},
    {0x12, 6, true, "u4", 255},
    {0x13, 6, false, "b4", 255},
    {0x14, 16, false, "s4 s6 s8 w12", 3},
    {0x15, 16, false, "s4 s6 s8 s10 w12", 4},
    {0x16, 16, false, "s4 s6 s8 w12", 3},
    {0x17, 0, false, "", 255},
    {0x18, 8, false, "w4", 255},
    {0x19, 6, true, "u4", 255},
    {0x1A, 6, true, "u4", 255},
    {0x1B, 6, true, "u4", 255},
    {0x1C, 6, true, "u4", 255},
    {0x1D, 0, false, "", 255},
    {0x1E, 16, false, "b4 b5 b6 b7 b8 b9 b10 b11 b12 b13 b14 b15", 255},
    {0x1F, 6, false, "b4", 255},
    {0x20, 6, true, "u4", 255},
    {0x21, 6, true, "u4", 255},
    {0x22, 6, true, "u4", 255},
    {0x23, 6, false, "u4", 255},
    {0x24, 0, false, "", 255},
    {0x25, 0, false, "", 255},
    {0x26, 0, false, "", 255},
    {0x27, 0, false, "", 255},
    {0x28, 14, false, "s4 s6 s8 s10 s12", 255},
    {0x29, 12, false, "s4 s6 s8 s10", 255},
    {0x2A, 0, false, "", 255},
    {0x2B, 6, false, "b4 b5", 255},
    {0x2C, 24, false, "s4 s6 s8 b10 b11 b12 b13 b14 b15 b16 u18 w20", 255},
    {0x2D, 60, false, "w4 i8 i12 i16 i20 i24 i28 i32 i36 i40 i44 i48 i52 i56", 0},
    {0x2E, 0, false, "", 255},
};

std::string Fields(const detail::SensorSpec& s) {
  std::string out;
  for (std::size_t i = 0; i < s.count; ++i) {
    const char* kind = "bsuwi";
    out += (i != 0 ? " " : "");
    out += kind[static_cast<std::size_t>(s.f[i].kind)];
    out += std::to_string(s.f[i].off);
  }
  return out;
}

struct Named {
  uint8_t id;
  const char* name;
  uint8_t q;
  uint16_t metadata;
};

constexpr Named kNamed[] = {
    {0x01, "Accelerometer", 8, 0xE302},
    {0x02, "GyroscopeCalibrated", 9, 0xE306},
    {0x03, "MagneticFieldCalibrated", 4, 0xE309},
    {0x04, "LinearAcceleration", 8, 0xE303},
    {0x05, "RotationVector", 14, 0xE30B},
    {0x06, "Gravity", 8, 0xE304},
    {0x07, "GyroscopeUncalibrated", 9, 0xE307},
    {0x08, "GameRotationVector", 14, 0xE30C},
    {0x09, "GeomagneticRotationVector", 14, 0xE30D},
    {0x0A, "Pressure", 20, 0xE30E},
    {0x0B, "AmbientLight", 8, 0xE30F},
    {0x0C, "Humidity", 8, 0xE310},
    {0x0D, "Proximity", 4, 0xE311},
    {0x0E, "Temperature", 7, 0xE312},
    {0x0F, "MagneticFieldUncalibrated", 4, 0xE30A},
    {0x10, "TapDetector", 0, 0xE313},
    {0x11, "StepCounter", 0, 0xE315},
    {0x12, "SignificantMotion", 0, 0xE316},
    {0x13, "StabilityClassifier", 0, 0xE317},
    {0x14, "RawAccelerometer", 0, 0xE301},
    {0x15, "RawGyroscope", 0, 0xE305},
    {0x16, "RawMagnetometer", 0, 0xE308},
    {0x17, "Unknown", 0, 0},
    {0x18, "StepDetector", 0, 0xE314},
    {0x19, "ShakeDetector", 0, 0xE318},
    {0x1A, "FlipDetector", 0, 0xE319},
    {0x1B, "PickupDetector", 0, 0xE31A},
    {0x1C, "StabilityDetector", 0, 0xE31B},
    {0x1D, "Unknown", 0, 0},
    {0x1E, "PersonalActivityClassifier", 0, 0xE31C},
    {0x1F, "SleepDetector", 0, 0xE31D},
    {0x20, "TiltDetector", 0, 0xE31E},
    {0x21, "PocketDetector", 0, 0xE31F},
    {0x22, "CircleDetector", 0, 0xE320},
    {0x23, "HeartRateMonitor", 0, 0xE321},
    {0x24, "Unknown", 0, 0},
    {0x28, "ArvrRotationVector", 14, 0xE322},
    {0x29, "ArvrGameRotationVector", 14, 0xE323},
    {0x2A, "GyroIntegratedRotationVector", 14, 0xE324},
    {0x2B, "MotionRequest", 0, 0xE325},
    {0x2C, "OpticalFlow", 0, 0},
    {0x2D, "DeadReckoningPose", 15, 0},
    {0x2E, "WheelEncoder", 0, 0},
};

int32_t Abs(int32_t v) {
  return (v < 0) ? -v : v;
}

} // namespace

TEST_CASE("each report layout has the fields, length and timestamp of the manual") {
  std::size_t rows = 0;
  for (const Layout& w : kLayouts) {
    CHECK_EQ(w.id, rows);
    const detail::SensorSpec& s = detail::kSpecs[w.id];
    CHECK_STR(Fields(s), w.fields);
    CHECK_EQ(s.lsb_only, w.low_byte_only);
    CHECK_EQ(static_cast<int>(s.hub_ts), w.hub_timestamp_field);
    CHECK_EQ(static_cast<uint32_t>(reg::detail::kReportLengths[w.id]),
             static_cast<uint32_t>(w.length));
    std::size_t end = 0;
    for (std::size_t i = 0; i < s.count; ++i) {
      const std::size_t e = s.f[i].off + detail::FieldWidth(s.f[i].kind);
      end = (e > end) ? e : end;
    }
    CHECK(end <= w.length);
    ++rows;
  }
  CHECK_EQ(rows, reg::detail::kSensorTableSize);
}

TEST_CASE("each sensor has its name, Q point and metadata record") {
  for (const Named& w : kNamed) {
    const auto id = static_cast<SensorId>(w.id);
    CHECK_STR(SensorName(id), w.name);
    CHECK_EQ(QPoint(id), w.q);
    CHECK_EQ(MetadataRecord(id), w.metadata);
  }
  CHECK_STR(SensorName(static_cast<SensorId>(kSensorSlots)), "Unknown");
  CHECK_EQ(QPoint(static_cast<SensorId>(kSensorSlots)), 0);
  CHECK_EQ(MetadataRecord(static_cast<SensorId>(kSensorSlots)), 0);
}

TEST_CASE("the data sheet lists the sensors the manual alone does not") {
  for (uint32_t id = 0x01; id <= 0x2E; ++id) {
    const bool manual_only = (id == 0x1A) || (id == 0x1B) || ((id >= 0x1F) && (id <= 0x23)) ||
                             ((id >= 0x2B) && (id <= 0x2E));
    CHECK_EQ(InDatasheet(static_cast<SensorId>(id)), !manual_only);
    CHECK_EQ(IsRawSensor(static_cast<SensorId>(id)), (id >= 0x14) && (id <= 0x16));
  }
}

TEST_CASE("fields are read with their width and sign") {
  const std::array<uint8_t, 6> r{0, 0, 0, 0, 0xFE, 0xFF};
  CHECK_EQ(detail::ReadField(r, 0, {4, detail::FieldKind::S16}), -2);
  CHECK_EQ(detail::ReadField(r, 0, {4, detail::FieldKind::U16}), 0xFFFE);
  CHECK_EQ(detail::ReadField(r, 0, {4, detail::FieldKind::U8}), 0xFE);
  CHECK_EQ(detail::FieldWidth(detail::FieldKind::U8), 1U);
  CHECK_EQ(detail::FieldWidth(detail::FieldKind::S16), 2U);
  CHECK_EQ(detail::FieldWidth(detail::FieldKind::U16), 2U);
  CHECK_EQ(detail::FieldWidth(detail::FieldKind::U32), 4U);
  CHECK_EQ(detail::FieldWidth(detail::FieldKind::S32), 4U);
}

TEST_CASE("channel, report and command numbers are those of SHTP and the manual") {
  const std::array<int, 7> chans{reg::kChanCommand,
                                 reg::kChanExecutable,
                                 reg::kChanControl,
                                 reg::kChanInputNormal,
                                 reg::kChanInputWake,
                                 reg::kChanGyroRv,
                                 static_cast<int>(reg::kChannelCount)};
  const std::array<int, 7> chans_want{0, 1, 2, 3, 4, 5, 6};
  CHECK(chans == chans_want);
  CHECK_EQ(reg::kExecReset, 1);
  CHECK_EQ(reg::kExecOn, 2);
  CHECK_EQ(reg::kExecSleep, 3);
  CHECK_EQ(reg::kExecResetComplete, 1);
  CHECK_EQ(reg::kShtpAdvertise, 0);
  CHECK_EQ(reg::kShtpErrorList, 1);
  CHECK_EQ(reg::kShtpErrorCodeMax, 12);
  const std::array<uint8_t, 16> ids{
      reg::kRepGetFeatureReq, reg::kRepSetFeature,      reg::kRepGetFeatureRsp,
      reg::kRepBaseTimestamp, reg::kRepTimestampRebase, reg::kRepProductIdReq,
      reg::kRepProductIdRsp,  reg::kRepFrsWriteReq,     reg::kRepFrsWriteData,
      reg::kRepFrsWriteRsp,   reg::kRepFrsReadReq,      reg::kRepFrsReadRsp,
      reg::kRepCommandReq,    reg::kRepCommandRsp,      reg::kRepForceFlush,
      reg::kRepFlushDone};
  const std::array<uint8_t, 16> ids_want{0xFE, 0xFD, 0xFC, 0xFB, 0xFA, 0xF9, 0xF8, 0xF7,
                                         0xF6, 0xF5, 0xF4, 0xF3, 0xF2, 0xF1, 0xF0, 0xEF};
  CHECK(ids == ids_want);
  const std::array<uint8_t, 14> cmds{
      reg::kCmdErrors,        reg::kCmdCounters,   reg::kCmdTare,        reg::kCmdInitialize,
      reg::kCmdSaveDcd,       reg::kCmdMeCal,      reg::kCmdPeriodicDcd, reg::kCmdOscillator,
      reg::kCmdClearDcdReset, reg::kCmdSimpleCal,  reg::kCmdBootloader,  reg::kCmdInteractiveCal,
      reg::kCmdWheel,         reg::kCmdUnsolicited};
  const std::array<uint8_t, 14> cmds_want{0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x09,
                                          0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x80};
  CHECK(cmds == cmds_want);
}

TEST_CASE("report lengths and record limits are those of the manual") {
  CHECK_EQ(reg::kLenGetFeature, 17U);
  CHECK_EQ(reg::kLenProductId, 16U);
  CHECK_EQ(reg::kLenCommand, 12U);
  CHECK_EQ(reg::kLenCommandRsp, 16U);
  CHECK_EQ(reg::kLenFrsWriteReq, 6U);
  CHECK_EQ(reg::kLenFrsWriteData, 12U);
  CHECK_EQ(reg::kLenFrsWriteRsp, 4U);
  CHECK_EQ(reg::kLenFrsReadReq, 8U);
  CHECK_EQ(reg::kLenFrsReadRsp, 16U);
  CHECK_EQ(reg::kLenTimestamp, 5U);
  CHECK_EQ(reg::kUserRecordWords, 64U);
  CHECK_EQ(reg::kFrsMetadataLast, 0xE325);
}

TEST_CASE("FRS status codes and calibration bits are those of the manual") {
  const std::array<uint8_t, 13> write{
      reg::kFrsWWordsReceived,  reg::kFrsWUnrecognised,  reg::kFrsWBusy,
      reg::kFrsWCompleted,      reg::kFrsWReady,         reg::kFrsWFailed,
      reg::kFrsWNotInWriteMode, reg::kFrsWInvalidLength, reg::kFrsWRecordValid,
      reg::kFrsWRecordInvalid,  reg::kFrsWDeviceError,   reg::kFrsWReadOnly,
      reg::kFrsWMemoryFull};
  for (std::size_t i = 0; i < write.size(); ++i) {
    CHECK_EQ(write[i], i);
  }
  CHECK_EQ(reg::kFrsRNoError, 0);
  CHECK_EQ(reg::kFrsRUnrecognised, 1);
  CHECK_EQ(reg::kFrsRBusy, 2);
  CHECK_EQ(reg::kFrsRCompleted, 3);
  CHECK_EQ(reg::kFrsREmpty, 5);
  CHECK_EQ(reg::kFrsRDeviceError, 8);
  CHECK_EQ(reg::kCalAccel, 0x01);
  CHECK_EQ(reg::kCalGyro, 0x02);
  CHECK_EQ(reg::kCalMag, 0x04);
  CHECK_EQ(reg::kCalPlanar, 0x08);
  CHECK_EQ(reg::kCalOnTable, 0x10);
}

TEST_CASE("bus and timing facts are those of the data sheet") {
  CHECK_EQ(reg::kI2cAddrLow, 0x4A);
  CHECK_EQ(reg::kI2cAddrHigh, 0x4B);
  CHECK_EQ(reg::kBootI2cAddrLow, 0x28);
  CHECK_EQ(reg::kBootI2cAddrHigh, 0x29);
  CHECK_EQ(reg::kI2cMaxHz, 400000U);
  CHECK_EQ(reg::kSpiMaxHz, 3000000U);
  CHECK_EQ(reg::kUartShtpBaud, 3000000U);
  CHECK_EQ(reg::kUartRvcBaud, 115200U);
  CHECK_EQ(reg::kUartHostByteGapUs, 100U);
  CHECK_EQ(reg::kResetPulseMinNs, 10U);
  CHECK_EQ(reg::kStartupT1Ms, 90U);
  CHECK_EQ(reg::kStartupT2Ms, 4U);
  CHECK_EQ(reg::kWakeTypicalUs, 150U);
  CHECK_EQ(reg::kHintHostTimeoutMs, 10U);
  CHECK_EQ(reg::kRvcFrameLen, 19U);
  CHECK_EQ(reg::kRvcRateHz, 100U);
  CHECK_EQ(reg::kReportRateMinPct, 90U);
  CHECK_EQ(reg::kReportRateMaxPct, 210U);
  CHECK_EQ(reg::kDelayTickUs, 100U);
  CHECK_EQ(reg::kSupplyVddMinMv, 2400U);
  CHECK_EQ(reg::kSupplyVddMaxMv, 3600U);
  CHECK_EQ(reg::kSupplyVddioMinMv, 1700U);
  CHECK_EQ(reg::kSupplyVddioMaxMv, 3600U);
}

TEST_CASE("the enumerations carry their documented numbers") {
  CHECK_EQ(static_cast<int>(Error::NotInitialized), 1);
  CHECK_EQ(static_cast<int>(Error::InvalidArgument), 2);
  CHECK_EQ(static_cast<int>(Error::Bus), 3);
  CHECK_EQ(static_cast<int>(Error::Busy), 7);
  CHECK_EQ(static_cast<int>(Error::DeviceFault), 8);
  CHECK_EQ(static_cast<int>(Error::Unsupported), 9);
  CHECK_EQ(static_cast<int>(Error::Framing), 16);
  CHECK_EQ(static_cast<int>(Error::HubReset), 17);
  CHECK_EQ(static_cast<int>(Error::Overflow), 18);
  CHECK_EQ(static_cast<int>(Error::Oversize), 20);
  CHECK_EQ(static_cast<int>(Error::NotAdvertised), 21);
  CHECK_EQ(static_cast<int>(LogLevel::Error), 0);
  CHECK_EQ(static_cast<int>(Transport::UartRvc), 3);
  CHECK_EQ(static_cast<int>(Variant::Bno080), 0);
  CHECK_EQ(static_cast<int>(Variant::Bno085), 1);
  CHECK_EQ(static_cast<int>(Variant::Bno086), 2);
  CHECK_EQ(static_cast<int>(State::Faulted), 5);
  CHECK_EQ(static_cast<int>(Accuracy::Unreliable), 0);
  CHECK_EQ(static_cast<int>(Accuracy::Low), 1);
  CHECK_EQ(static_cast<int>(Accuracy::Medium), 2);
  CHECK_EQ(static_cast<int>(Accuracy::High), 3);
  CHECK_EQ(static_cast<int>(EventKind::Reset), 3);
  CHECK_EQ(static_cast<int>(EventKind::FlushDone), 4);
  CHECK_EQ(static_cast<int>(EventKind::HubError), 5);
  CHECK_EQ(static_cast<int>(EventKind::Dropped), 6);
  CHECK_EQ(static_cast<int>(EventKind::Rvc), 7);
  CHECK_EQ(static_cast<int>(EventKind::Sh2Error), 8);
  CHECK_EQ(static_cast<int>(TareBasis::RotationVector), 0);
  CHECK_EQ(static_cast<int>(TareBasis::GeomagneticRotationVector), 2);
  CHECK_EQ(static_cast<int>(TareBasis::GyroIntegrated), 3);
  CHECK_EQ(static_cast<int>(TareBasis::ArvrRotationVector), 4);
  CHECK_EQ(kEventValues, 16U);
  CHECK_EQ(kFrsMaxWords, 128U);
}

TEST_CASE("classifier and calibration result numbers are those of the manual") {
  CHECK_EQ(static_cast<int>(MotionIntent::Unknown), 0);
  CHECK_EQ(static_cast<int>(MotionIntent::StationaryNoVibration), 1);
  CHECK_EQ(static_cast<int>(MotionIntent::StationaryWithVibration), 2);
  CHECK_EQ(static_cast<int>(MotionIntent::InMotion), 3);
  CHECK_EQ(static_cast<int>(MotionIntent::InMotionAccelerating), 4);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::Ok), 0);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::NoGyroOffset), 1);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::NoStationary), 2);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::RotationOutOfSpec), 3);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::GyroOffsetOutOfSpec), 4);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::AccelOffset), 5);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::GyroGain), 6);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::GyroPeriod), 7);
  CHECK_EQ(static_cast<int>(SimpleCalStatus::GyroSampleDrops), 8);
}

TEST_CASE("a default event and metadata are empty") {
  const Event e{};
  CHECK_EQ(e.wake, false);
  CHECK_EQ(e.report_seq, 0);
  CHECK_EQ(e.op, 0);
  CHECK_EQ(e.t_us, 0U);
  CHECK_EQ(e.hub_t_us, 0U);
  CHECK_EQ(e.detail, 0U);
  const Metadata m{};
  CHECK_EQ(m.version_me, 0);
  CHECK_EQ(m.version_mh, 0);
  CHECK_EQ(m.version_sh, 0);
  CHECK_EQ(m.power_q10, 0);
  CHECK_EQ(m.revision, 0);
  CHECK_EQ(m.fifo_max, 0);
  CHECK_EQ(m.fifo_reserved, 0);
  CHECK_EQ(m.batch_bytes, 0);
  CHECK_EQ(m.vendor_id_len, 0);
  CHECK_EQ(m.q1, 0);
  CHECK_EQ(m.q2, 0);
  CHECK_EQ(m.q3, 0);
  CHECK_EQ(m.specific_len, 0);
  CHECK_EQ(m.vendor_id.size(), 32U);
  CHECK_EQ(m.activity_classes, 0U);
  const FrsBuffer b{};
  CHECK_EQ(b.length, 0U);
  CHECK_EQ(b.last_status, 0);
  const RvcFrame f{};
  CHECK_EQ(f.index, 0);
  CHECK_EQ(f.yaw, 0);
  CHECK_EQ(f.pitch, 0);
  CHECK_EQ(f.roll, 0);
  CHECK_EQ(f.ax, 0);
  CHECK_EQ(f.ay, 0);
  CHECK_EQ(f.az, 0);
  CHECK_EQ(f.mi, 0);
  CHECK_EQ(f.mr, 0);
  CHECK_EQ(f.mi_mr_valid, false);
  const WheelSample w{};
  CHECK_EQ(w.wheel, 0);
  CHECK_EQ(w.timestamp_us, 0U);
  CHECK_EQ(w.data, 0);
  CHECK_EQ(w.velocity, false);
  const EulerCentiDeg eu{};
  CHECK((eu.yaw == 0) && (eu.pitch == 0) && (eu.roll == 0));
}

TEST_CASE("each time limit of a configuration must be non-zero") {
  CHECK(Config{}.TimesValid());
  CHECK(Config{}.Valid());
  const auto zero = [](auto field) {
    Config c{};
    c.wake_timeout_us = 100;
    field(c);
    return c.TimesValid();
  };
  CHECK(!zero([](Config& c) { c.startup_timeout_ms = 0; }));
  CHECK(!zero([](Config& c) { c.op_timeout_ms = 0; }));
  CHECK(!zero([](Config& c) { c.frs_write_timeout_ms = 0; }));
  CHECK(!zero([](Config& c) { c.wake_timeout_us = 0; }));
  CHECK(!zero([](Config& c) { c.resync_window_ms = 0; }));
  CHECK(!zero([](Config& c) { c.poll_interval_ms = 0; }));
  CHECK(!zero([](Config& c) { c.reset_pulse_us = 0; }));
  CHECK(!zero([](Config& c) { c.uart_bsq_retry_ms = 0; }));
  CHECK(zero([](Config& c) { c.startup_timeout_ms = 1; }));
  CHECK(zero([](Config& c) {
    c.frs_write_timeout_ms = 1;
    c.resync_window_ms = 1;
    c.poll_interval_ms = 1;
    c.reset_pulse_us = 1;
    c.uart_bsq_retry_ms = 1;
  }));
}

TEST_CASE("unit conversions scale by their Q points") {
  CHECK_EQ(ToMmPerS2(256), 1000);
  CHECK_EQ(ToMmPerS2(-512), -2000);
  CHECK_EQ(ToMilliRadPerS(512), 1000);
  CHECK_EQ(ToNanoTesla(16), 1000);
  CHECK_EQ(ToMicroRad(4096), 1000000);
  CHECK_EQ(ToPpm(16384), 1000000);
}

TEST_CASE("the arctangent table holds atan(2^-n) in sixteenths of a centidegree") {
  for (std::size_t n = 0; n < detail::kAtanTable.size(); ++n) {
    const double deg = std::atan(std::ldexp(1.0, -static_cast<int>(n))) * 180.0 / std::numbers::pi;
    CHECK_EQ(detail::kAtanTable[n], static_cast<int32_t>(std::lround(deg * 1600.0)));
  }
  CHECK_EQ(detail::kAtanTable.size(), 14U);
}

TEST_CASE("the integer square root rounds down") {
  const std::array<uint64_t, 12> v{0,
                                   1,
                                   2,
                                   3,
                                   4,
                                   15,
                                   16,
                                   17,
                                   268435455,
                                   268435456,
                                   0x3FFFFFFFFFFFFFFFULL,
                                   0xFFFFFFFFFFFFFFFFULL};
  const std::array<uint32_t, 12> r{0, 1, 1, 1, 2, 3, 4, 4, 16383, 16384, 2147483647U, 4294967295U};
  for (std::size_t i = 0; i < v.size(); ++i) {
    CHECK_EQ(detail::Isqrt(v[i]), r[i]);
  }
  for (uint64_t n = 0; n < 2000; ++n) {
    const auto root = static_cast<uint64_t>(detail::Isqrt(n));
    CHECK((root * root <= n) && ((root + 1) * (root + 1) > n));
  }
  CHECK_EQ(detail::Asr(5, 1), 2);
  CHECK_EQ(detail::Asr(-5, 1), -2);
  CHECK_EQ(detail::Asr(0, 3), 0);
}

TEST_CASE("the integer arctangent is within two centidegrees on the whole circle") {
  int32_t worst = 0;
  for (int32_t deg = -1799; deg <= 1800; ++deg) {
    const double a = static_cast<double>(deg) * std::numbers::pi / 1800.0;
    for (const double radius : {16384.0, 900000.0}) {
      const auto y = static_cast<int32_t>(std::lround(std::sin(a) * radius));
      const auto x = static_cast<int32_t>(std::lround(std::cos(a) * radius));
      const double truth = std::atan2(y, x) * 18000.0 / std::numbers::pi;
      int32_t err = Abs(detail::Atan2CentiDeg(y, x) - static_cast<int32_t>(std::lround(truth)));
      err = (err > 18000) ? (36000 - err) : err;
      worst = (err > worst) ? err : worst;
    }
  }
  CHECK(worst <= 2);
  CHECK_EQ(detail::Atan2CentiDeg(0, 0), 0);
  CHECK(Abs(detail::Atan2CentiDeg(0, 16384)) <= 2);
  CHECK(Abs(detail::Atan2CentiDeg(16384, 0) - 9000) <= 2);
  CHECK(Abs(detail::Atan2CentiDeg(-16384, 0) + 9000) <= 2);
  CHECK(Abs(Abs(detail::Atan2CentiDeg(0, -16384)) - 18000) <= 2);
}

TEST_CASE("Euler angles of tilted quaternions agree with floating point") {
  int32_t worst = 0;
  for (int i = 0; i < 400; ++i) {
    // A fixed spread of orientations, away from the poles.
    const double yaw = std::fmod(i * 47.0, 340.0) - 170.0;
    const double pitch = std::fmod(i * 29.0, 140.0) - 70.0;
    const double roll = std::fmod(i * 83.0, 340.0) - 170.0;
    const double cy = std::cos(yaw * std::numbers::pi / 360.0);
    const double sy = std::sin(yaw * std::numbers::pi / 360.0);
    const double cp = std::cos(pitch * std::numbers::pi / 360.0);
    const double sp = std::sin(pitch * std::numbers::pi / 360.0);
    const double cr = std::cos(roll * std::numbers::pi / 360.0);
    const double sr = std::sin(roll * std::numbers::pi / 360.0);
    const auto q = [](double v) { return static_cast<int32_t>(std::lround(v * 16384.0)); };
    const EulerCentiDeg e =
        ToEulerCentiDeg(q((sr * cp * cy) - (cr * sp * sy)), q((cr * sp * cy) + (sr * cp * sy)),
                        q((cr * cp * sy) - (sr * sp * cy)), q((cr * cp * cy) + (sr * sp * sy)));
    const auto diff = [](int32_t got, double want) {
      int32_t d = Abs(got - static_cast<int32_t>(std::lround(want * 100.0)));
      return (d > 18000) ? (36000 - d) : d;
    };
    for (const int32_t d : {diff(e.yaw, yaw), diff(e.pitch, pitch), diff(e.roll, roll)}) {
      worst = (d > worst) ? d : worst;
    }
  }
  CHECK(worst <= 12);
}

TEST_CASE("a pitch beyond the vertical is clamped to it") {
  CHECK(Abs(ToEulerCentiDeg(0, 16384, 0, 16384).pitch - 9000) <= 2);
  CHECK(Abs(ToEulerCentiDeg(0, -16384, 0, 16384).pitch + 9000) <= 2);
}

TEST_CASE("the calibration procedure steps in order and waits for accuracy") {
  CalibrationHelper h;
  const std::array<CalStep, 5> order{CalStep::EnableSensors, CalStep::MovePoses, CalStep::SetDown,
                                     CalStep::RotateAxes, CalStep::WaitAccuracy};
  for (std::size_t i = 0; i < order.size(); ++i) {
    CHECK_EQ(static_cast<int>(h.Step()), static_cast<int>(i));
    CHECK(h.Step() == order[i]);
    h.Advance();
  }
  CHECK(h.Step() == CalStep::WaitAccuracy);
  h.Observe(Accuracy::Low);
  CHECK(!h.ReadyToSave());
  h.Advance();
  CHECK(h.Step() == CalStep::WaitAccuracy);
  h.Observe(Accuracy::Medium);
  CHECK(h.ReadyToSave());
  CHECK(h.Step() == CalStep::Save);
  h.Advance();
  CHECK(h.Step() == CalStep::Done);
  h.Advance();
  CHECK(h.Step() == CalStep::Done);
  h.Reset();
  CHECK(h.Step() == CalStep::EnableSensors);
  CHECK(!h.ReadyToSave());
  h.Observe(Accuracy::High);
  CHECK(h.ReadyToSave());
  CHECK_EQ(CalibrationHelper::MinRateHz(), 50U);
}

TEST_CASE("typed records have their word counts and defaults") {
  CHECK_EQ(kOrientationWords, 4U);
  CHECK_EQ(kPowerMgmtWords, 3U);
  CHECK_EQ(kArvrWords, 4U);
  CHECK_EQ(kSigMotionWords, 2U);
  CHECK_EQ(kShakeWords, 5U);
  CHECK_EQ(kEnvCalWords, 2U);
  CHECK_EQ(kGyroRvConfigWords, 7U);
  const Quat30 q{};
  CHECK((q.x == 0) && (q.y == 0) && (q.z == 0) && (q.w == 0));
  const PowerManagement p{};
  CHECK((p.delta_orientation_q28 == 0) && (p.stable_threshold_q25 == 0));
  CHECK((p.stable_duration_s == 0) && (p.delta_accel_mg == 0));
  const ArvrStabilization a{};
  CHECK((a.scaling_q30 == 0) && (a.max_rotation_q29 == 0));
  CHECK((a.max_error_q29 == 0) && (a.stability_q29 == 0));
  const SignificantMotionConfig s{};
  CHECK((s.accel_threshold_q24 == 0) && (s.step_threshold == 0U));
  const ShakeConfig k{};
  CHECK((k.min_time_us == 0U) && (k.max_time_us == 0U) && (k.threshold_q26 == 0) &&
        (k.count == 0U));
  CHECK(!k.enable_x && !k.enable_y && !k.enable_z);
  const EnvCalibration e{};
  CHECK((e.offset == 0) && (e.scale_q15 == 0));
  const GyroRvConfig g{};
  CHECK_EQ(g.reference_type, 0x0207U);
  CHECK_EQ(g.sync_interval_us, 10000U);
  CHECK((g.max_error_q29 == 0) && (g.prediction_q10 == 0) && (g.alpha_q20 == 0));
  CHECK((g.beta_q20 == 0) && (g.gamma_q20 == 0));
  const auto words = EncodeShake(ShakeConfig{0, 0, 0, 0, true, true, true});
  CHECK_EQ(words[4], 7U);
  const ShakeConfig y = DecodeShake({0, 0, 0, 0, 2});
  CHECK(!y.enable_x && y.enable_y && !y.enable_z);
}
