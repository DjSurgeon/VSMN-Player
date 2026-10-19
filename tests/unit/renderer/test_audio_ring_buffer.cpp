#include "iptv/renderer/audio_ring_buffer.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <numeric>
#include <span>
#include <thread>
#include <vector>

using namespace iptv::renderer;

TEST(AudioRingBufferTest, BasicFifoOrdering) {
  constexpr size_t kCapacity = 512;
  AudioRingBuffer<int16_t> buffer{kCapacity};

  std::vector<int16_t> write_data(kCapacity);
  std::iota(write_data.begin(), write_data.end(), 1);

  EXPECT_EQ(buffer.write(std::span<const int16_t>{write_data}), kCapacity);

  std::vector<int16_t> read_data(kCapacity, 0);
  auto result = buffer.read(std::span<int16_t>{read_data});

  EXPECT_EQ(result.samples_read, kCapacity);
  EXPECT_EQ(result.silence_samples, 0u);
  EXPECT_EQ(read_data, write_data);
}

TEST(AudioRingBufferTest, CircularWrapping) {
  constexpr size_t kCapacity = 128;
  AudioRingBuffer<int16_t> buffer{kCapacity};

  std::vector<int16_t> chunk1(80);
  std::iota(chunk1.begin(), chunk1.end(), 1);
  EXPECT_EQ(buffer.write(std::span<const int16_t>{chunk1}), 80u);

  std::vector<int16_t> read1(80);
  auto res1 = buffer.read(std::span<int16_t>{read1});
  EXPECT_EQ(res1.samples_read, 80u);
  EXPECT_EQ(read1, chunk1);

  // Buffer read_idx is now at 80. Writing 80 samples wraps across boundary
  std::vector<int16_t> chunk2(80);
  std::iota(chunk2.begin(), chunk2.end(), 100);
  EXPECT_EQ(buffer.write(std::span<const int16_t>{chunk2}), 80u);

  std::vector<int16_t> read2(80);
  auto res2 = buffer.read(std::span<int16_t>{read2});
  EXPECT_EQ(res2.samples_read, 80u);
  EXPECT_EQ(read2, chunk2);
}

TEST(AudioRingBufferTest, UnderflowSilencePadding) {
  constexpr size_t kCapacity = 64;
  AudioRingBuffer<int16_t> buffer{kCapacity};

  std::vector<int16_t> data{10, 20, 30};
  buffer.write(std::span<const int16_t>{data});

  std::vector<int16_t> out(8, 99);
  auto result = buffer.read(std::span<int16_t>{out}, int16_t{0});

  EXPECT_EQ(result.samples_read, 3u);
  EXPECT_EQ(result.silence_samples, 5u);
  EXPECT_EQ(out[0], 10);
  EXPECT_EQ(out[1], 20);
  EXPECT_EQ(out[2], 30);
  for (size_t i = 3; i < 8; ++i) {
    EXPECT_EQ(out[i], 0);
  }
}

TEST(AudioRingBufferTest, OverflowDropOldestFrameAlignment) {
  constexpr size_t kCapacity = 16;
  constexpr size_t kFrameAlignment = 4;
  AudioRingBuffer<int16_t> buffer{kCapacity, kFrameAlignment, OverflowPolicy::DropOldest};

  std::vector<int16_t> initial(16);
  std::iota(initial.begin(), initial.end(), 0);
  buffer.write(std::span<const int16_t>{initial});

  // Writing 2 samples requires dropping 2. Frame alignment 4 means dropping 4.
  std::vector<int16_t> incoming{100, 101};
  buffer.write(std::span<const int16_t>{incoming});

  // Available should now be 16 - 4 + 2 = 14
  EXPECT_EQ(buffer.available(), 14u);

  std::vector<int16_t> out(14);
  auto result = buffer.read(std::span<int16_t>{out});
  EXPECT_EQ(result.samples_read, 14u);
  // Oldest 4 samples (0, 1, 2, 3) were dropped. First read sample is 4.
  EXPECT_EQ(out[0], 4);
  EXPECT_EQ(out[11], 15);
  EXPECT_EQ(out[12], 100);
  EXPECT_EQ(out[13], 101);
}

TEST(AudioRingBufferTest, BlockPolicy) {
  constexpr size_t kCapacity = 10;
  AudioRingBuffer<int16_t> buffer{kCapacity, 1, OverflowPolicy::Block};

  std::vector<int16_t> full(10, 1);
  buffer.write(std::span<const int16_t>{full});

  std::atomic<bool> write_finished{false};
  std::thread writer([&]() {
    std::vector<int16_t> extra{2, 3};
    buffer.write(std::span<const int16_t>{extra});
    write_finished = true;
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT_FALSE(write_finished.load());

  std::vector<int16_t> drain(5);
  buffer.read(std::span<int16_t>{drain});

  writer.join();
  EXPECT_TRUE(write_finished.load());

  // Oversized write (larger than entire buffer capacity) returns 0 without deadlock
  std::vector<int16_t> oversized(15, 7);
  EXPECT_EQ(buffer.write(std::span<const int16_t>{oversized}), 0u);
}

TEST(AudioRingBufferTest, StressMultiThreaded) {
  constexpr size_t kCapacity = 1024;
  constexpr size_t kIterations = 500;
  constexpr size_t kChunkSize = 32;
  AudioRingBuffer<int16_t> buffer{kCapacity, 1, OverflowPolicy::DropOldest};

  std::atomic<bool> running{true};
  std::atomic<size_t> total_written{0};
  std::atomic<size_t> total_read{0};

  std::thread writer([&]() {
    std::vector<int16_t> chunk(kChunkSize, 42);
    for (size_t i = 0; i < kIterations; ++i) {
      total_written += buffer.write(std::span<const int16_t>{chunk});
      std::this_thread::yield();
    }
  });

  std::thread reader([&]() {
    std::vector<int16_t> chunk(kChunkSize);
    while (running.load() || buffer.available() > 0) {
      auto res = buffer.read(std::span<int16_t>{chunk});
      total_read += res.samples_read;
      std::this_thread::yield();
    }
  });

  writer.join();
  running = false;
  reader.join();

  EXPECT_GT(total_written.load(), 0u);
  EXPECT_GT(total_read.load(), 0u);
}

TEST(AudioRingBufferTest, AbortUnblocks) {
  constexpr size_t kCapacity = 8;
  AudioRingBuffer<int16_t> buffer{kCapacity, 1, OverflowPolicy::Block};

  std::vector<int16_t> full(8, 1);
  buffer.write(std::span<const int16_t>{full});

  std::atomic<bool> unblocked{false};
  std::thread blocked_writer([&]() {
    std::vector<int16_t> more{99};
    buffer.write(std::span<const int16_t>{more});
    unblocked = true;
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  EXPECT_FALSE(unblocked.load());

  buffer.abort();
  blocked_writer.join();

  EXPECT_TRUE(unblocked.load());
  EXPECT_TRUE(buffer.isAborted());
}
