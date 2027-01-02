// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_wire_values.cpp
 * @brief Every byte of the requests and every field of the replies: metadata records, command
 * parameters and results, feature flags, and the refusals of a port without SHTP.
 */
#include "test_support.hpp"

using namespace ts;

namespace {

struct Hub {
  rig::Rig<rig::I2cFull> r{hubmodel::Chip::Bno086};
  Hub() {
    static_cast<void>(r.Start(Cfg(Variant::Bno086)));
  }
};

/// A metadata record whose every field holds a different value (RM Figure 27).
std::vector<uint32_t> Record(uint16_t revision, uint16_t specific_len, uint16_t vendor_len) {
  std::vector<uint32_t> w{0x00332211U,
                          0x01020304U,
                          0x05060708U,
                          (static_cast<uint32_t>(revision) << 16U) | 0x090AU,
                          0x0B0C0D0EU,
                          0x11121314U,
                          (static_cast<uint32_t>(vendor_len) << 16U) | 0x1516U,
                          0x17181920U,
                          (0x2122U << 16U) | specific_len};
  if (revision >= 4U) {
    w.push_back(0x23242526U); // max period
  }
  for (uint16_t i = 0; i < (specific_len / 4U); ++i) {
    w.push_back(0x77777777U);
  }
  const char* vendor = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOP";
  for (uint32_t i = 0; i < 40U; i += 4U) {
    uint32_t v = 0;
    for (uint32_t b = 0; b < 4U; ++b) {
      v |= static_cast<uint32_t>(static_cast<uint8_t>(vendor[i + b])) << (8U * b);
    }
    w.push_back(v);
  }
  return w;
}

const Metadata* Read(Hub& h, const std::vector<uint32_t>& words) {
  h.r.wire.hub.frs[0xE302] = words;
  Event e{};
  if (!Run(h.r, h.r.drv.ReadMetadata(SensorId::Accelerometer), e)) {
    return nullptr;
  }
  return h.r.drv.GetMetadata(SensorId::Accelerometer);
}

} // namespace

TEST_CASE("wire: every metadata field comes from its own word and half") {
  Hub h;
  const Metadata* m = Read(h, Record(4, 8, 10));
  REQUIRE(m != nullptr);
  CHECK_EQ(m->version_me, 0x11U);
  CHECK_EQ(m->version_mh, 0x22U);
  CHECK_EQ(m->version_sh, 0x33U);
  CHECK_EQ(m->range, 0x01020304U);
  CHECK_EQ(m->resolution, 0x05060708U);
  CHECK_EQ(m->power_q10, 0x090AU);
  CHECK_EQ(m->revision, 4U);
  CHECK_EQ(m->min_period_us, 0x0B0C0D0EU);
  CHECK_EQ(m->fifo_max, 0x1314U);
  CHECK_EQ(m->fifo_reserved, 0x1112U);
  CHECK_EQ(m->batch_bytes, 0x1516U);
  CHECK_EQ(m->vendor_id_len, 10U);
  CHECK_EQ(m->q1, 0x1920U);
  CHECK_EQ(m->q2, 0x1718U);
  CHECK_EQ(m->specific_len, 8U);
  CHECK_EQ(m->q3, 0x2122U);
  CHECK_EQ(m->max_period_us, 0x23242526U);
  CHECK_EQ(m->activity_classes, 0U); // only the activity classifier's record has a class mask
  CHECK_STR(std::string(m->vendor_id.data()), "abcdefghij");
}

TEST_CASE("wire: metadata before revision 4, a long vendor ID and a record that ends early") {
  Hub h;
  const Metadata* m = Read(h, Record(3, 0, 10));
  REQUIRE(m != nullptr);
  CHECK_EQ(m->max_period_us, 0U);
  CHECK_STR(std::string(m->vendor_id.data()), "abcdefghij");

  m = Read(h, Record(4, 0, 60));
  REQUIRE(m != nullptr);
  CHECK_EQ(std::string(m->vendor_id.data()).size(), m->vendor_id.size() - 1U);

  std::vector<uint32_t> cut = Record(4, 0, 10);
  cut.resize(11); // one word of the vendor ID
  m = Read(h, cut);
  REQUIRE(m != nullptr);
  CHECK_STR(std::string(m->vendor_id.data()), "abcd");

  cut.resize(9); // revision 4 with no max period word
  m = Read(h, cut);
  REQUIRE(m != nullptr);
  CHECK(m->valid);
  CHECK_EQ(m->max_period_us, 0U);
  cut.resize(8);
  CHECK(Read(h, cut) == nullptr);
}

TEST_CASE("wire: SetFeature carries each flag in its own bit") {
  Hub h;
  const auto flags = [&h](const FeatureConfig& f) {
    Event e{};
    static_cast<void>(Run(h.r, h.r.drv.SetFeature(SensorId::Accelerometer, f), e));
    return h.r.wire.hub.feat[1].flags;
  };
  FeatureConfig f = Feat(10000);
  CHECK_EQ(flags(f), 0U);
  f.relative = true;
  CHECK_EQ(flags(f), 0x01U);
  f.relative = false;
  f.change_enable = true;
  CHECK_EQ(flags(f), 0x02U);
  f.change_enable = false;
  f.wake = true;
  CHECK_EQ(flags(f), 0x04U);
  f.wake = false;
  f.always_on = true;
  CHECK_EQ(flags(f), 0x08U);
}

TEST_CASE("wire: GetFeature returns each field of the reply in its own value") {
  Hub h;
  FeatureConfig f = Feat(20000, 30000, true);
  f.change_sensitivity = 513;
  f.change_enable = true;
  f.sensor_config = 0x01020304U;
  Event e{};
  REQUIRE(Run(h.r, h.r.drv.SetFeature(SensorId::Accelerometer, f), e));
  REQUIRE(Run(h.r, h.r.drv.GetFeature(SensorId::Accelerometer), e));
  CHECK_EQ(e.v[0], 0x06);
  CHECK_EQ(e.v[1], 513);
  CHECK_EQ(e.v[2], 20000);
  CHECK_EQ(e.v[3], 30000);
  CHECK_EQ(e.v[4], 0x01020304);
}

TEST_CASE("wire: the product ID fields") {
  Hub h;
  Event e{};
  REQUIRE(Run(h.r, h.r.drv.ReadProductId(), e));
  const ProductId& p = h.r.drv.Product();
  CHECK_EQ(p.version_major, 3U);
  CHECK_EQ(p.version_minor, 2U);
  CHECK_EQ(p.build, 0x5678U);
  CHECK_EQ(p.version_patch, 7U);
  CHECK_EQ(p.part_number, h.r.wire.hub.k.product_part_number);
}

TEST_CASE("wire: tare, reorientation and wheel parameters") {
  Hub h;
  Event e{};
  REQUIRE(Run(h.r, h.r.drv.Tare(AxisMask::All, TareBasis::RotationVector), e));
  CHECK_EQ(e.error, Error::Ok);
  REQUIRE(Run(h.r, h.r.drv.PersistTare(), e));
  CHECK_EQ(e.error, Error::Ok);
  CHECK_EQ(h.r.wire.hub.tares, 1U); // persisting is not another tare
  Quat14 q{};
  q.x = 0x0201;
  q.y = 0x0403;
  q.z = 0x0605;
  q.w = 0x0807;
  REQUIRE(Run(h.r, h.r.drv.SetReorientation(q), e));
  CHECK_EQ(e.error, Error::Ok);
  const Bytes expected{1, 2, 3, 4, 5, 6, 7, 8};
  CHECK(h.r.wire.hub.last_reorient == expected);

  WheelSample w{};
  w.wheel = 1;
  w.timestamp_us = 0x04030201U;
  w.data = 0x0605U;
  w.velocity = true;
  REQUIRE(Run(h.r, h.r.drv.SendWheel(w), e));
  CHECK_EQ(e.error, Error::Ok);
  const Bytes velocity{1, 1, 2, 3, 4, 5, 6, 1};
  CHECK(h.r.wire.hub.last_wheel == velocity);
  w.wheel = 0;
  w.velocity = false;
  REQUIRE(Run(h.r, h.r.drv.SendWheel(w), e));
  const Bytes position{0, 1, 2, 3, 4, 5, 6, 0};
  CHECK(h.r.wire.hub.last_wheel == position);
  w.wheel = 2;
  CHECK_EQ(h.r.drv.SendWheel(w).error, Error::InvalidArgument);
}

TEST_CASE("wire: ME calibration flags one at a time, simple calibration interval, intents") {
  Hub h;
  Event e{};
  for (uint32_t bit = 0; bit < 5U; ++bit) {
    MeCal cal{};
    cal.accel = bit == 0U;
    cal.gyro = bit == 1U;
    cal.mag = bit == 2U;
    cal.planar = bit == 3U;
    cal.on_table = bit == 4U;
    REQUIRE(Run(h.r, h.r.drv.ConfigureMeCal(cal), e));
    REQUIRE(Run(h.r, h.r.drv.GetMeCal(), e));
    const std::array<uint32_t, 5> at{1, 2, 3, 4, 5};
    for (uint32_t i = 0; i < 5U; ++i) {
      CHECK_EQ(e.v[at[i]], (i == bit) ? 1 : 0);
    }
  }
  REQUIRE(Run(h.r, h.r.drv.StartSimpleCal(0x04030201U), e));
  CHECK_EQ(h.r.wire.hub.simple_cal_interval, 0x04030201U);
  REQUIRE(Run(h.r, h.r.drv.SetMotionIntent(MotionIntent::InMotionAccelerating), e));
  CHECK_EQ(e.error, Error::Ok);
  CHECK_EQ(h.r.wire.hub.last_motion_intent, 4U);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): an invalid value on purpose
  CHECK_EQ(h.r.drv.SetMotionIntent(static_cast<MotionIntent>(5)).error, Error::InvalidArgument);
  REQUIRE(Run(h.r, h.r.drv.ClearCounts(SensorId::Accelerometer), e));
  CHECK_EQ(e.error, Error::Ok);
}

TEST_CASE("wire: an SH-2 error event carries the six bytes of the report") {
  Hub h;
  h.r.wire.hub.sh2_errors.push_back(B({1, 2, 3, 4, 5, 6}));
  Event e{};
  REQUIRE(Run(h.r, h.r.drv.ReportErrors(1), e));
  std::size_t seen = 0;
  for (const Event& ev : h.r.events) {
    if (ev.kind == EventKind::Sh2Error) {
      ++seen;
      for (std::size_t i = 0; i < 6U; ++i) {
        CHECK_EQ(ev.v[i], static_cast<int32_t>(i + 1U));
      }
    }
  }
  CHECK_EQ(seen, 1U);
}

TEST_CASE("wire: FRS records up to the largest size") {
  Hub h;
  std::vector<uint32_t> words(kFrsMaxWords);
  for (std::size_t i = 0; i < words.size(); ++i) {
    words[i] = static_cast<uint32_t>(i) * 3U;
  }
  Event e{};
  REQUIRE(Run(h.r, h.r.drv.WriteFrs(0x2D3E, words), e));
  CHECK_EQ(e.error, Error::Ok);
  CHECK(h.r.wire.hub.frs[0x2D3E] == words);
  words.push_back(0U);
  CHECK_EQ(h.r.drv.WriteFrs(0x2D3E, words).error, Error::InvalidArgument);
  FrsBuffer out{};
  out.length = 9;
  out.last_status = 9;
  const Result<OpId> id = h.r.drv.ReadFrs(0x2D3E, out);
  REQUIRE(id.ok());
  CHECK_EQ(out.length, 0U);
  CHECK_EQ(out.last_status, 0U);
  REQUIRE(Run(h.r, id, e));
  CHECK_EQ(out.length, kFrsMaxWords);
  CHECK_EQ(out.words[127], 381U);
}

TEST_CASE("wire: a receive-only UART port refuses every SHTP request") {
  rig::Rig<rig::RvcPort> r;
  REQUIRE(r.drv.Begin(Cfg()).ok());
  FrsBuffer out{};
  const std::array<uint32_t, 1> words{1};
  const auto refused = [](Error e) { return e == Error::Unsupported; };
  CHECK(refused(r.drv.SetFeature(SensorId::Accelerometer, Feat(10000)).error));
  CHECK(refused(r.drv.GetFeature(SensorId::Accelerometer).error));
  CHECK(refused(r.drv.Flush(SensorId::Accelerometer).error));
  CHECK(refused(r.drv.ReadProductId().error));
  CHECK(refused(r.drv.ReadMetadata(SensorId::Accelerometer).error));
  CHECK(refused(r.drv.ReadFrs(0x2D3E, out).error));
  CHECK(refused(r.drv.WriteFrs(0x2D3E, words).error));
  CHECK(refused(r.drv.PersistTare().error));
}

TEST_CASE("wire: a sensor ID the driver does not know has no feature, sample or metadata") {
  Hub h;
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): an invalid value on purpose
  const auto bad = static_cast<SensorId>(0x3F);
  CHECK_EQ(h.r.drv.Latest(bad).error, Error::InvalidArgument);
  CHECK_EQ(h.r.drv.Feature(bad).error, Error::InvalidArgument);
  CHECK(h.r.drv.GetMetadata(bad) == nullptr);
  CHECK_EQ(h.r.drv.Latest(SensorId::Accelerometer).error, Error::NotAdvertised);
}
