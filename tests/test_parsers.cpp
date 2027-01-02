// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_parsers.cpp
 * @brief The report layouts, the UART-RVC scanner's resynchronisation, the queue and time limits of
 * the driver and the reports it accepts on the control channel.
 */
#include <string>

#include "test_support.hpp"

using namespace ts;

namespace {

/// A layout as text: each field as its offset and kind, `!` on the hub timestamp.
std::string Layout(const detail::SensorSpec& s) {
  static const std::array<const char*, 5> kKinds{"u8", "s16", "u16", "u32", "s32"};
  std::string out;
  for (std::size_t i = 0; i < s.count; ++i) {
    out += std::to_string(s.f[i].off);
    out += kKinds[static_cast<std::size_t>(s.f[i].kind)];
    out += (i == s.hub_ts) ? "! " : " ";
  }
  return out;
}

struct Small {
  static constexpr std::size_t kRxCargo = 256;
  static constexpr std::size_t kTxCargo = 24;
  static constexpr std::size_t kOpQueue = 2;
  static constexpr std::size_t kEventQueue = 4;
};

/// A UART-RVC frame with this index and a good checksum.
Bytes Frame(uint8_t index, uint8_t fill = 0) {
  Bytes f(19, fill);
  f[0] = 0xAA;
  f[1] = 0xAA;
  f[2] = index;
  uint32_t sum = 0;
  for (std::size_t i = 2; i < 18U; ++i) {
    sum += f[i];
  }
  f[18] = static_cast<uint8_t>(sum & 0xFFU);
  return f;
}

struct Scanner {
  Stats stats{};
  Config cfg{};
  detail::RvcParser parser{stats, cfg};
  std::string Feed(const Bytes& b) {
    std::string got;
    for (const uint8_t v : b) {
      if (parser.Feed(v)) {
        got += std::to_string(parser.Frame().index) + " ";
      }
    }
    return got;
  }
};

} // namespace

TEST_CASE("layouts: every sensor report's fields (RM Figures 82 to 122)") {
  const std::string vec3 = "4s16 6s16 8s16 ";
  const std::string quat = "4s16 6s16 8s16 10s16 ";
  const std::string quat_acc = quat + "12s16 ";
  const std::string six = vec3 + "10s16 12s16 14s16 ";
  std::array<std::string, detail::kSpecs.size()> want{};
  for (const std::size_t id : {0x01U, 0x02U, 0x03U, 0x04U, 0x06U}) {
    want[id] = vec3;
  }
  for (const std::size_t id : {0x05U, 0x09U, 0x28U}) {
    want[id] = quat_acc;
  }
  want[0x07] = six;
  want[0x0F] = six;
  want[0x08] = quat;
  want[0x29] = quat;
  want[0x0A] = "4u32 ";
  want[0x0B] = "4u32 ";
  for (const std::size_t id : {0x0CU, 0x0DU, 0x0EU}) {
    want[id] = "4s16 ";
  }
  want[0x10] = "4u8 ";
  want[0x11] = "4u32 8u16 ";
  want[0x13] = "4u8 ";
  want[0x14] = vec3 + "12u32! ";
  want[0x15] = vec3 + "10s16 12u32! ";
  want[0x16] = vec3 + "12u32! ";
  want[0x18] = "4u32 ";
  for (const std::size_t id : {0x12U, 0x19U, 0x1AU, 0x1BU, 0x1CU, 0x20U, 0x21U, 0x22U, 0x23U}) {
    want[id] = "4u16 ";
  }
  for (uint32_t i = 0; i < 12U; ++i) {
    want[0x1E] += std::to_string(4U + i) + "u8 ";
  }
  want[0x1F] = "4u8 ";
  want[0x2B] = "4u8 5u8 ";
  want[0x2C] = vec3 + "10u8 11u8 12u8 13u8 14u8 15u8 16u8 18u16 20u32 ";
  want[0x2D] = "4u32! ";
  for (uint32_t i = 0; i < 13U; ++i) {
    want[0x2D] += std::to_string(8U + (4U * i)) + "s32 ";
  }
  for (std::size_t id = 0; id < detail::kSpecs.size(); ++id) {
    CHECK_STR(Layout(detail::kSpecs[id]), want[id]);
    CHECK_EQ(detail::kSpecs[id].lsb_only, (id == 0x12U) || (id == 0x19U) || (id == 0x1AU) ||
                                              (id == 0x1BU) || (id == 0x1CU) || (id == 0x20U) ||
                                              (id == 0x21U) || (id == 0x22U));
  }
}

TEST_CASE("sensitivity: only sensors that report on change take a change sensitivity") {
  rig::Rig<rig::I2cFull> r{hubmodel::Chip::Bno086};
  REQUIRE(r.Start(Cfg(Variant::Bno086)));
  std::string refused;
  for (uint32_t v = 1; v < 0x2EU; ++v) {
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): unknown IDs on purpose
    const auto id = static_cast<SensorId>(v);
    if (std::string_view(SensorName(id)) == "Unknown") {
      continue;
    }
    FeatureConfig f = Feat(10000);
    f.change_sensitivity = 1;
    const Error e = r.drv.SetFeature(id, f).error;
    if (e == Error::InvalidArgument) {
      refused += std::to_string(v) + " ";
    }
    r.RunMs(5);
  }
  CHECK_STR(refused, "16 18 19 24 25 26 27 28 31 32 33 34 43 44 45 ");
}

TEST_CASE("control channel: timestamps and several reports in one cargo are walked over") {
  rig::Rig<rig::I2cFull> r;
  REQUIRE(r.Start(Cfg()));
  const Bytes flush{0xEF, 0x01};
  Bytes cargo = Cat(Base(0), flush);
  cargo = Cat(Cat(cargo, Bytes{0xFA, 0, 0, 0, 0}), flush);
  r.wire.hub.Inject(2, cargo);
  r.RunMs(20);
  CHECK_EQ(r.Count(EventKind::FlushDone), 2U);
  CHECK_EQ(r.drv.GetStats().unknown_report, 0U);
  r.wire.hub.Inject(2, Cat(Bytes{0x42}, flush));
  r.RunMs(20);
  CHECK_EQ(r.drv.GetStats().unknown_report, 1U);
  r.wire.hub.Inject(2, Bytes{0xEF});
  r.RunMs(20);
  CHECK_EQ(r.drv.GetStats().short_report, 1U);
  CHECK_EQ(r.Count(EventKind::FlushDone), 2U);
}

TEST_CASE("limits: the smallest buffers the concept allows work end to end") {
  rig::Rig<rig::I2cFull, Small> r;
  REQUIRE(r.Start(Cfg()));
  r.RunMs(100); // the start-up requests have left the queue
  const Result<OpId> first = r.drv.SetFeature(SensorId::Accelerometer, Feat(10000));
  REQUIRE(first.ok());
  CHECK_EQ(r.drv.SetFeature(SensorId::Gravity, Feat(10000)).error, Error::Busy);
  CHECK(r.drv.SetFeature(SensorId::Gravity, Feat(0)).ok()); // the last slot is a stop's
}

TEST_CASE("queue: seven requests wait and the eighth place is kept for a stop") {
  rig::Rig<rig::I2cFull> r;
  REQUIRE(r.Start(Cfg()));
  r.RunMs(100); // the start-up requests have left the queue
  for (uint32_t i = 0; i < 7U; ++i) {
    CHECK(r.drv.SetFeature(SensorId::Accelerometer, Feat(10000)).ok());
  }
  CHECK_EQ(r.drv.SetFeature(SensorId::Accelerometer, Feat(10000)).error, Error::Busy);
  CHECK(r.drv.SetFeature(SensorId::Gravity, Feat(0)).ok());
}

TEST_CASE("events: 32 wait; the ones lost after them are counted by one Dropped event") {
  rig::Rig<rig::I2cFull> r;
  REQUIRE(r.Start(Cfg()));
  r.RunMs(20);
  for (uint32_t i = 0; i < 40U; ++i) {
    r.wire.hub.Inject(2, Bytes{0xEF, 0x01});
  }
  for (uint32_t i = 0; i < 2000U; ++i) {
    r.wire.now_us += r.step_us;
    r.wire.hub.Tick(r.wire.now_us);
    r.drv.Poll(r.wire.now_us);
  }
  CHECK_EQ(r.drv.GetStats().events_dropped, 8U);
  Event e{};
  uint32_t n = 0;
  while (r.drv.PopEvent(e)) {
    CHECK(e.kind == EventKind::FlushDone);
    ++n;
  }
  CHECK_EQ(n, 32U);
  r.wire.hub.Inject(2, Bytes{0xEF, 0x01});
  r.events.clear();
  r.RunMs(20);
  REQUIRE(r.events.size() == 2U);
  CHECK(r.events[0].kind == EventKind::Dropped);
  CHECK_EQ(r.events[0].detail, 8U);
  CHECK(r.events[1].kind == EventKind::FlushDone);
}

TEST_CASE("time limits: an unanswered request ends after its limit in milliseconds, not before") {
  rig::Rig<rig::I2cFull> r;
  Config c = Cfg();
  c.set_feature_confirm = true;
  c.op_timeout_ms = 500;
  REQUIRE(r.Start(c));
  r.RunMs(700);
  r.wire.hub.set_feature_reply = false;
  const uint32_t start = r.wire.now_us;
  Event e{};
  REQUIRE(Run(r, r.drv.SetFeature(SensorId::Accelerometer, Feat(10000)), e));
  CHECK_EQ(e.error, Error::Timeout);
  CHECK(e.t_us - start >= 500'000U);
  CHECK(e.t_us - start <= 500'600U);
}

TEST_CASE("rvc: a header inside a bad frame is found, and a trailing header byte is kept") {
  Scanner s;
  CHECK_STR(s.Feed(Frame(1)), "1 ");
  // a false header 5 bytes before a real frame: the bad frame slides to the real one
  Bytes b{0xAA, 0xAA, 9, 9, 9};
  b = Cat(b, Frame(2));
  b = Cat(b, Frame(3));
  CHECK_STR(s.Feed(b), "2 3 ");
  CHECK_EQ(s.stats.rvc_bad_csum, 1U);
  // the bad frame ends in the first header byte of the next one
  Bytes bad = Frame(4);
  bad[10] = 1;
  bad[18] = 0xAA;
  const Bytes next = Frame(5);
  Bytes tail(next.begin() + 1, next.end());
  CHECK_STR(s.Feed(Cat(bad, tail)), "5 ");
  CHECK_STR(s.Feed(Cat(Bytes{1, 2, 3}, Frame(6))), "6 ");
  CHECK_EQ(s.stats.rvc_banner_bytes, 3U);
  CHECK_EQ(s.stats.rvc_index_gaps, 1U);
}

TEST_CASE("rvc: the header pair at the last place of a bad frame, and a reset") {
  Scanner s;
  Bytes bad = Frame(1);
  bad[10] = 1;
  bad[17] = 0xAA;
  bad[18] = 0xAA;
  const Bytes next = Frame(2);
  CHECK_STR(s.Feed(Cat(bad, Bytes(next.begin() + 2, next.end()))), "2 ");
  CHECK_STR(s.Feed(Bytes(10, 0xAA)), "");
  s.parser.Reset();
  CHECK_STR(s.Feed(Frame(9)), "9 ");
  CHECK_EQ(s.stats.rvc_index_gaps, 0U);
}

TEST_CASE("rvc: strict mode drops the frame after a gap and index 255 continues at 0") {
  Scanner s;
  s.cfg.rvc_strict = true;
  CHECK_STR(s.Feed(Cat(Frame(254), Frame(255))), "254 255 ");
  CHECK_STR(s.Feed(Cat(Frame(0), Frame(2))), "0 ");
  CHECK_STR(s.Feed(Frame(3)), "3 ");
  CHECK_EQ(s.stats.rvc_index_gaps, 1U);
}

TEST_CASE("advertisement: each limit, channel name and length form is read, others are ignored") {
  using namespace bno08x::detail;
  const auto parse = [](const Bytes& tlv, Advert& a) {
    bool bad = true;
    ParseAdvertisement(tlv, a, bad);
    return bad;
  };
  Advert a = DefaultAdvert();
  CHECK(!parse({2, 2, 0x11, 0x01, 3, 2, 0x22, 0x02, 4, 2, 0x33, 0x03, 5, 2, 0x44, 0x04}, a));
  CHECK_EQ(a.max_cargo_write, 0x0111U);
  CHECK_EQ(a.max_cargo_read, 0x0222U);
  CHECK_EQ(a.max_transfer_write, 0x0333U);
  CHECK_EQ(a.max_transfer_read, 0x0444U);
  Advert b = DefaultAdvert();
  CHECK(!parse({1, 4, 1, 0, 0, 0, 2, 2, 0x11, 0x01, 0x81, 4, 0x01, 8, 0x02, 9}, b));
  CHECK_EQ(b.max_cargo_write, 0U); // another GUID's tag 2 is not the limit
  CHECK_EQ(b.uart_timeout_ms, 0U);
  CHECK_EQ(b.report_len[1], 8U);
  CHECK_EQ(b.report_len[2], 9U);
  Advert c = DefaultAdvert();
  const Bytes name = AsBytes("control");
  Bytes tlv{6, 1, 9, 9, static_cast<uint8_t>(name.size())};
  CHECK(!parse(Cat(tlv, name), c));
  CHECK_EQ(c.channel[2], 2U); // a channel number past the six roles is ignored
  tlv = {7, 1, 5, 9, static_cast<uint8_t>(name.size())};
  CHECK(!parse(Cat(tlv, name), c));
  CHECK_EQ(c.channel[2], 5U);
  Advert d = DefaultAdvert();
  CHECK(!parse({0x81, 4, 0x10, 0x27, 0, 0, 5, 0}, d)); // a TLV of no value ends the cargo
  CHECK_EQ(d.uart_timeout_ms, 10000U);
}

TEST_CASE("advertisement: channel names match exactly, with or without the terminating zero") {
  using bno08x::detail::ChannelRole;
  CHECK_EQ(ChannelRole(AsBytes("control")), reg::kChanControl);
  CHECK_EQ(ChannelRole(Cat(AsBytes("control"), Bytes{0})), reg::kChanControl);
  CHECK_EQ(ChannelRole(AsBytes("device")), reg::kChanExecutable);
  CHECK_EQ(ChannelRole(AsBytes("executable")), reg::kChanExecutable);
  CHECK_EQ(ChannelRole(AsBytes("inputNormal")), reg::kChanInputNormal);
  CHECK_EQ(ChannelRole(AsBytes("inputWake")), reg::kChanInputWake);
  CHECK_EQ(ChannelRole(AsBytes("inputGyroRv")), reg::kChanGyroRv);
  CHECK_EQ(ChannelRole(AsBytes("contro")), reg::kChannelCount);
  CHECK_EQ(ChannelRole(AsBytes("controls")), reg::kChannelCount);
  CHECK_EQ(ChannelRole(Bytes{}), reg::kChannelCount);
}
