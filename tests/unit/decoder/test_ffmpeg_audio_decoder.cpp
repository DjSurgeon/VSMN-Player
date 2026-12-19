#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "aac_source.hpp"
#include "iptv/decoder/ffmpeg_audio_decoder.hpp"

using iptv::decoder::testing::encodeAacSineWave;

namespace iptv::decoder::test {

TEST(FFmpegAudioDecoderTest, InstantiationWithValidCodec) {
  EXPECT_NO_THROW({ FFmpegAudioDecoder decoder("aac"); });
  EXPECT_NO_THROW({ FFmpegAudioDecoder decoder("mp3"); });
}

TEST(FFmpegAudioDecoderTest, InstantiationWithInvalidCodecThrows) {
  EXPECT_THROW({ FFmpegAudioDecoder decoder("invalid_codec_name"); }, std::runtime_error);
}

TEST(FFmpegAudioDecoderTest, IsMoveConstructibleAndMoveAssignable) {
  EXPECT_TRUE(std::is_move_constructible_v<FFmpegAudioDecoder>);
  EXPECT_TRUE(std::is_move_assignable_v<FFmpegAudioDecoder>);
  EXPECT_FALSE(std::is_copy_constructible_v<FFmpegAudioDecoder>);
  EXPECT_FALSE(std::is_copy_assignable_v<FFmpegAudioDecoder>);
}

TEST(FFmpegAudioDecoderTest, UseAfterMoveThrowsLogicError) {
  FFmpegAudioDecoder original("aac");
  FFmpegAudioDecoder moved(std::move(original));

  std::vector<uint8_t> dummy_data = {0x00, 0x01, 0x02};

  // Calling decode on moved-from object should throw
  EXPECT_THROW({ original.decode(dummy_data); }, std::logic_error);

  // Calling flush on moved-from object should throw
  EXPECT_THROW({ original.flush(); }, std::logic_error);

  // Calling getCodecInfo on moved-from object should throw
  EXPECT_THROW({ original.getCodecInfo(); }, std::logic_error);
}

TEST(FFmpegAudioDecoderTest, GetCodecInfoReturnsCorrectName) {
  FFmpegAudioDecoder aac_decoder("aac");
  EXPECT_EQ(aac_decoder.getCodecInfo().name, "aac");

  FFmpegAudioDecoder mp3_decoder("mp3");
  EXPECT_EQ(mp3_decoder.getCodecInfo().name,
            "mp3");  // FFmpeg might resolve "mp3" to "mp3float" or "mp3"
}

TEST(FFmpegAudioDecoderTest, EmptyDecodeReturnsEmptyFrames) {
  FFmpegAudioDecoder decoder("aac");
  std::vector<uint8_t> empty_data;
  auto frames = decoder.decode(empty_data);
  EXPECT_TRUE(frames.empty());
}

TEST(FFmpegAudioDecoderTest, AacDecodeAndResample44100To48000) {
  constexpr int kSourceRate = 44100;
  constexpr int kChannels = 2;
  constexpr int kDurationMs = 200;

  auto packets = encodeAacSineWave(kSourceRate, kChannels, kDurationMs);
  ASSERT_FALSE(packets.empty());

  FFmpegAudioDecoder decoder("aac");
  std::vector<DecodedFrame> all_frames;

  for (const auto& packet : packets) {
    auto frames = decoder.decode(packet);
    all_frames.insert(all_frames.end(), std::make_move_iterator(frames.begin()),
                      std::make_move_iterator(frames.end()));
  }

  auto flushed = decoder.flush();
  all_frames.insert(all_frames.end(), std::make_move_iterator(flushed.begin()),
                    std::make_move_iterator(flushed.end()));

  ASSERT_FALSE(all_frames.empty());
  for (const auto& frame : all_frames) {
    EXPECT_EQ(frame.media_type, MediaType::Audio);
    EXPECT_EQ(frame.sample_rate, 48000);
    EXPECT_EQ(frame.channels, 2);
    EXPECT_EQ(frame.audio_format, AudioFormat::PCM_S16_48KHZ);
    EXPECT_FALSE(frame.data.empty());
  }
}

TEST(FFmpegAudioDecoderTest, PartialPacketDropsDoNotThrow) {
  constexpr int kSourceRate = 44100;
  constexpr int kChannels = 2;
  constexpr int kDurationMs = 200;

  auto packets = encodeAacSineWave(kSourceRate, kChannels, kDurationMs);
  ASSERT_GT(packets.size(), 2u);

  FFmpegAudioDecoder decoder("aac");

  // Drop every other packet to simulate partial loss.
  for (size_t i = 0; i < packets.size(); i += 2) {
    EXPECT_NO_THROW({ decoder.decode(packets[i]); });
  }

  EXPECT_NO_THROW({ decoder.flush(); });
}

TEST(FFmpegAudioDecoderTest, Decoded440HzSineWavePreservesRmsEnergyAndPitch) {
  auto packets = encodeAacSineWave(48000, 2, 500);
  ASSERT_FALSE(packets.empty());

  FFmpegAudioDecoder decoder("aac");
  std::vector<int16_t> left_channel;
  auto append_frames = [&](const std::vector<DecodedFrame>& frames) {
    for (const auto& f : frames) {
      ASSERT_EQ(f.sample_rate, 48000);
      ASSERT_EQ(f.channels, 2);
      const size_t total_samples = f.data.size() / sizeof(int16_t);
      for (size_t i = 0; i + 1 < total_samples; i += 2) {
        int16_t s = 0;
        std::memcpy(&s, f.data.data() + i * sizeof(int16_t), sizeof(int16_t));
        left_channel.push_back(s);
      }
    }
  };

  for (const auto& pkt : packets) {
    append_frames(decoder.decode(pkt));
  }
  append_frames(decoder.flush());

  ASSERT_GT(left_channel.size(), 6000u);
  const size_t start = 2048;
  const size_t end = left_channel.size() - 1024;
  double sum_sq = 0.0;
  size_t zero_crossings = 0;
  for (size_t i = start; i < end; ++i) {
    const double val = static_cast<double>(left_channel[i]);
    sum_sq += val * val;
    if (i > start && ((left_channel[i - 1] < 0 && left_channel[i] >= 0) ||
                      (left_channel[i - 1] >= 0 && left_channel[i] < 0))) {
      ++zero_crossings;
    }
  }
  const double rms = std::sqrt(sum_sq / static_cast<double>(end - start));
  const double est_hz =
      static_cast<double>(zero_crossings) * 48000.0 / (2.0 * static_cast<double>(end - start));
  EXPECT_GT(rms, 1000.0) << "Decoded PCM looks silent or near-zero";
  EXPECT_NEAR(est_hz, 440.0, 25.0) << "Decoded pitch drifted from 440Hz";
}

TEST(FFmpegAudioDecoderTest, ResamplesStereo44100And48000To48kHzStereo) {
  auto verify_stream = [](int rate, int channels) {
    auto packets = encodeAacSineWave(rate, channels, 250);
    ASSERT_FALSE(packets.empty());
    FFmpegAudioDecoder decoder("aac");
    size_t frame_count = 0;
    for (const auto& pkt : packets) {
      for (const auto& f : decoder.decode(pkt)) {
        EXPECT_EQ(f.sample_rate, 48000);
        EXPECT_EQ(f.channels, 2);
        EXPECT_EQ(f.audio_format, AudioFormat::PCM_S16_48KHZ);
        EXPECT_FALSE(f.data.empty());
        ++frame_count;
      }
    }
    for (const auto& f : decoder.flush()) {
      EXPECT_EQ(f.sample_rate, 48000);
      EXPECT_EQ(f.channels, 2);
      ++frame_count;
    }
    EXPECT_GT(frame_count, 0u);
  };

  verify_stream(44100, 2);
  verify_stream(48000, 2);
}

TEST(FFmpegAudioDecoderTest, ChaosMonkeyCorruptedAacPacketsNeverCrash) {
  auto valid = encodeAacSineWave(48000, 2, 100);
  ASSERT_FALSE(valid.empty());

  FFmpegAudioDecoder decoder("aac");
  std::mt19937 rng(0xA0D10);
  std::uniform_int_distribution<int> byte_dist(0, 255);
  std::uniform_int_distribution<size_t> len_dist(1, 512);

  for (int i = 0; i < 80; ++i) {
    std::vector<uint8_t> pkt;
    if (i % 3 == 0) {
      pkt = valid[i % valid.size()];
      if (!pkt.empty()) {
        pkt[rng() % pkt.size()] ^= 0xFF;
      }
    } else if (i % 3 == 1) {
      pkt = valid[i % valid.size()];
      pkt.resize(pkt.size() / 2);
    } else {
      pkt.resize(len_dist(rng));
      for (auto& b : pkt) {
        b = static_cast<uint8_t>(byte_dist(rng));
      }
    }
    try {
      (void)decoder.decode(pkt);
    } catch (const std::exception&) {
    }
  }
  SUCCEED();
}

TEST(FFmpegAudioDecoderTest, BenchmarkAacDecodeRealtimeFactorUnderBudget) {
  auto packets = encodeAacSineWave(48000, 2, 1000);
  ASSERT_FALSE(packets.empty());

  FFmpegAudioDecoder decoder("aac");
  auto start = std::chrono::steady_clock::now();
  size_t total_frames = 0;
  for (const auto& pkt : packets) {
    total_frames += decoder.decode(pkt).size();
  }
  total_frames += decoder.flush().size();
  auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
  EXPECT_GT(total_frames, 0u);
  EXPECT_LT(elapsed_ms, 200) << "1000ms AAC decode took " << elapsed_ms << " ms";
}

}  // namespace iptv::decoder::test
