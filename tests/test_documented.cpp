// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_documented.cpp
 * @brief The documented figures and limits: configuration defaults and ranges (configuration.md),
 * report lengths, Q points and metadata records (SH-2 reference manual), Euler angles over whole
 * turns about each axis, and the UART-RVC angle ranges.
 */
#include <cmath>
#include <numbers>
#include <string>

#include "bno08x_rvc.hpp"
#include "test_support.hpp"

using namespace ts;

namespace {

bool Accepts(void (*change)(Config&)) {
  Config c{};
  change(c);
  return c.Valid();
}

int32_t Distance(int32_t a, int32_t b) {
  const int32_t d = ((a - b) % 36000 + 36000) % 36000;
  return (d > 18000) ? (36000 - d) : d;
}

int32_t Q14(double v) {
  return static_cast<int32_t>(std::lround(v * 16384.0));
}

/// The largest error, in centidegrees, of a turn about one axis (0 x, 1 y, 2 z) from -limit to
/// limit degrees.
int32_t WorstTurn(int32_t axis, int32_t limit) {
  int32_t worst = 0;
  for (int32_t deg = -limit; deg <= limit; ++deg) {
    const double half = static_cast<double>(deg) * std::numbers::pi / 360.0;
    const int32_t s = Q14(std::sin(half));
    const EulerCentiDeg e = ToEulerCentiDeg((axis == 0) ? s : 0, (axis == 1) ? s : 0,
                                            (axis == 2) ? s : 0, Q14(std::cos(half)));
    const std::array<int32_t, 3> angles{e.roll, e.pitch, e.yaw};
    const int32_t got = angles[static_cast<std::size_t>(axis)];
    worst = std::max<int32_t>(worst, Distance(got, deg * 100));
  }
  return worst;
}

/// One frame with these angles and a good checksum, fed to a parser; the out-of-range count.
uint32_t OutOfRange(int16_t yaw, int16_t pitch, int16_t roll) {
  Stats stats{};
  const Config cfg{};
  detail::RvcParser p(stats, cfg);
  Bytes f(19, 0);
  f[0] = 0xAA;
  f[1] = 0xAA;
  const std::array<int16_t, 3> angles{yaw, pitch, roll};
  for (std::size_t i = 0; i < angles.size(); ++i) {
    const auto raw = static_cast<uint32_t>(static_cast<uint16_t>(angles[i]));
    f[3U + (2U * i)] = static_cast<uint8_t>(raw & 0xFFU);
    f[4U + (2U * i)] = static_cast<uint8_t>(raw >> 8U);
  }
  uint32_t sum = 0;
  for (std::size_t i = 2; i < 18U; ++i) {
    sum += f[i];
  }
  f[18] = static_cast<uint8_t>(sum & 0xFFU);
  bool got = false;
  for (const uint8_t b : f) {
    got = p.Feed(b);
  }
  CHECK(got);
  return stats.rvc_out_of_range;
}

} // namespace

TEST_CASE("documented: the configuration defaults are those of configuration.md") {
  const Config c{};
  CHECK(c.variant == Variant::Bno085);
  CHECK(c.read_policy == ReadPolicy::HeaderThenRest);
  CHECK_EQ(c.i2c_address, 0x4AU);
  CHECK_EQ(c.fixed_read_bytes, 64U);
  CHECK(c.strict_variant && c.auto_restore && c.require_init_response && c.frs_verify);
  CHECK(c.strict_cont_len);
  CHECK(!c.poll_without_int && !c.set_feature_confirm && !c.strict_raw && !c.strict_padding);
  CHECK(!c.tare_any_mask && !c.rvc_strict && !c.rvc_inputs_experimental);
  CHECK_EQ(c.startup_timeout_ms, 500U);
  CHECK_EQ(c.op_timeout_ms, 1000U);
  CHECK_EQ(c.frs_write_timeout_ms, 5000U);
  CHECK_EQ(c.wake_timeout_us, 10000U);
  CHECK_EQ(c.reset_pulse_us, 1000U);
  CHECK_EQ(c.advert_retry_ms, 100U);
  CHECK_EQ(c.uart_token_timeout_ms, 1000U);
  CHECK_EQ(c.uart_bsq_retry_ms, 20U);
  CHECK_EQ(c.poll_interval_ms, 10U);
  CHECK_EQ(c.resync_limit, 4U);
  CHECK_EQ(c.resync_window_ms, 100U);
  CHECK_EQ(c.product_id_entries, 1U);
}

TEST_CASE("documented: each configuration limit is exact") {
  CHECK(!Accepts([](Config& c) { c.fixed_read_bytes = 3; }));
  CHECK(Accepts([](Config& c) { c.fixed_read_bytes = 4; }));
  CHECK(Accepts([](Config& c) { c.fixed_read_bytes = 1024; }));
  CHECK(!Accepts([](Config& c) { c.fixed_read_bytes = 1025; }));
  CHECK(Accepts([](Config& c) { c.product_id_entries = 5; }));
  CHECK(!Accepts([](Config& c) { c.product_id_entries = 6; }));
  CHECK(!Accepts([](Config& c) { c.op_timeout_ms = 0; }));
  CHECK(!Accepts([](Config& c) { c.frs_write_timeout_ms = 0; }));
  CHECK(!Accepts([](Config& c) { c.resync_window_ms = 0; }));
  CHECK(!Accepts([](Config& c) { c.poll_interval_ms = 0; }));
  CHECK(!Accepts([](Config& c) { c.reset_pulse_us = 0; }));
  CHECK(!Accepts([](Config& c) { c.uart_bsq_retry_ms = 0; }));
  CHECK(Accepts([](Config& c) { c.wake_timeout_us = 1; }));
  // WAKE is released before an operation ends: the wait is strictly shorter than its limit.
  CHECK(Accepts([](Config& c) { c.wake_timeout_us = 999'999; }));
  CHECK(!Accepts([](Config& c) { c.wake_timeout_us = 1'000'000; }));
  CHECK(Accepts([](Config& c) { c.i2c_address = 0x4A; }));
  CHECK(!Accepts([](Config& c) { c.i2c_address = 0x4C; }));
  CHECK(Accepts([](Config& c) { c.variant = Variant::Bno086; }));
  CHECK(Accepts([](Config& c) { c.read_policy = ReadPolicy::Fixed; }));
}

TEST_CASE("documented: input report lengths by sensor (RM Figures 82 to 122)") {
  // Index is the report ID; 0 is an ID without a layout on the input channels.
  constexpr std::array<uint8_t, 0x2F> kLength{
      0, 10, 10, 10, 10, 14, 10, 16, 12, 14, 8, 8, 6,  6,  6,  16, // 0x00 to 0x0F
      5, 12, 6,  6,  16, 16, 16, 0,  8,  6,  6, 6, 6,  0,  16, 6,  // 0x10 to 0x1F
      6, 6,  6,  6,  0,  0,  0,  0,  14, 12, 0, 6, 24, 60, 0};     // 0x20 to 0x2E
  for (std::size_t id = 0; id < kLength.size(); ++id) {
    CHECK_EQ(reg::detail::kReportLengths[id], kLength[id]);
  }
}

TEST_CASE("documented: the Q point of each sensor's first value") {
  constexpr std::array<uint8_t, 0x2F> kQ{0, 8, 9, 4, 8, 14, 8, 9, 14, 14, 20, 8, 8, 4,  7, 4,
                                         0, 0, 0, 0, 0, 0,  0, 0, 0,  0,  0,  0, 0, 0,  0, 0,
                                         0, 0, 0, 0, 0, 0,  0, 0, 14, 14, 14, 0, 0, 15, 0};
  for (uint32_t id = 0; id < kQ.size(); ++id) {
    SensorId s{};
    if (ToSensorId(static_cast<uint8_t>(id), s)) {
      CHECK_EQ(QPoint(s), kQ[id]);
    }
  }
}

TEST_CASE("documented: the metadata record of each sensor (RM Figure 27)") {
  constexpr std::array<uint16_t, 0x2F> kRecord{
      0,      0xE302, 0xE306, 0xE309, 0xE303, 0xE30B, 0xE304, 0xE307, 0xE30C, 0xE30D,
      0xE30E, 0xE30F, 0xE310, 0xE311, 0xE312, 0xE30A, 0xE313, 0xE315, 0xE316, 0xE317,
      0xE301, 0xE305, 0xE308, 0,      0xE314, 0xE318, 0xE319, 0xE31A, 0xE31B, 0,
      0xE31C, 0xE31D, 0xE31E, 0xE31F, 0xE320, 0xE321, 0,      0,      0,      0,
      0xE322, 0xE323, 0xE324, 0xE325, 0,      0,      0};
  for (uint32_t id = 0; id < kRecord.size(); ++id) {
    SensorId s{};
    if (ToSensorId(static_cast<uint8_t>(id), s)) {
      CHECK_EQ(MetadataRecord(s), kRecord[id]);
    }
  }
}

TEST_CASE("documented: Euler angles over whole turns about each axis") {
  CHECK(WorstTurn(0, 179) <= 12);
  CHECK(WorstTurn(2, 179) <= 12);
  CHECK(WorstTurn(1, 80) <= 12); // near the poles the Q14 input limits the pitch
}

TEST_CASE("documented: the Euler angle of the zero quaternion is zero") {
  const EulerCentiDeg e = ToEulerCentiDeg(0, 0, 0, 0);
  CHECK_EQ(e.yaw, 0);
  CHECK_EQ(e.roll, 0);
}

TEST_CASE("documented: UART-RVC angles beyond yaw and roll 180 and pitch 90 degrees are counted") {
  CHECK_EQ(OutOfRange(18000, 9000, 18000), 0U);
  CHECK_EQ(OutOfRange(-18000, -9000, -18000), 0U);
  CHECK_EQ(OutOfRange(18001, 0, 0), 1U);
  CHECK_EQ(OutOfRange(-18001, 0, 0), 1U);
  CHECK_EQ(OutOfRange(0, 9001, 0), 1U);
  CHECK_EQ(OutOfRange(0, -9001, 0), 1U);
  CHECK_EQ(OutOfRange(0, 0, 18001), 1U);
  CHECK_EQ(OutOfRange(0, 0, -18001), 1U);
}

TEST_CASE("documented: a new driver has counted nothing and holds nothing from a hub") {
  const rig::Rig<rig::I2cFull> r;
  const Stats counters = r.drv.GetStats();
  using Words = std::array<uint32_t, sizeof(Stats) / sizeof(uint32_t)>;
  for (const uint32_t n : std::bit_cast<Words>(counters)) {
    CHECK_EQ(n, 0U);
  }
  const ProductId id{};
  CHECK(!id.valid);
  CHECK_EQ(id.reset_cause, 0U); // 0 is "not known"
  CHECK_EQ(id.part_number, 0U);
  const Metadata m{};
  CHECK(!m.valid);
  CHECK_EQ(m.range + m.resolution + m.min_period_us + m.max_period_us, 0U);
  CHECK_EQ(m.vendor_id[0], '\0');
  const FrsBuffer record{};
  CHECK_EQ(record.length, 0U);
}

TEST_CASE("documented: a default request turns nothing on") {
  const FeatureConfig f{};
  CHECK(!f.relative && !f.change_enable && !f.wake && !f.always_on);
  CHECK_EQ(f.interval_us, 0U); // the sensor is off
  CHECK_EQ(f.batch_us, 0U);
  CHECK_EQ(f.sensor_config, 0U);
  CHECK_EQ(f.change_sensitivity, 0);
  const MeCal cal{};
  CHECK(!cal.accel && !cal.gyro && !cal.mag && !cal.planar && !cal.on_table);
}
