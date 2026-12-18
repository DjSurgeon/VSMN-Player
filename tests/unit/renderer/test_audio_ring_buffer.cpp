#include "iptv/renderer/audio_ring_buffer.hpp"
#include <gtest/gtest.h>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <span>
#include <algorithm>
#include <numeric>

using namespace iptv::renderer;

TEST(AudioRingBuffer, BasicConstruction) {
    AudioRingBuffer buf(1024);
    EXPECT_EQ(buf.capacity(), 1024);
    EXPECT_EQ(buf.size(), 0);
    EXPECT_TRUE(buf.empty());
    EXPECT_FALSE(buf.isAborted());
    EXPECT_EQ(buf.frameAlignment(), 1);
}

TEST(AudioRingBuffer, ConstructionWithFrameAlignment) {
    AudioRingBuffer buf(1000, 4); // 4-byte frame alignment
    EXPECT_EQ(buf.capacity(), 1000); // 1000 is multiple of 4
    EXPECT_EQ(buf.frameAlignment(), 4);
}

TEST(AudioRingBuffer, ConstructionAlignsCapacityDown) {
    AudioRingBuffer buf(1003, 4); // Should align down to 1000
    EXPECT_EQ(buf.capacity(), 1000);
}

TEST(AudioRingBuffer, ConstructionThrowsOnZeroCapacity) {
    EXPECT_THROW(AudioRingBuffer(0), std::invalid_argument);
}

TEST(AudioRingBuffer, ConstructionThrowsOnZeroFrameAlignment) {
    EXPECT_THROW(AudioRingBuffer(1024, 0), std::invalid_argument);
}

TEST(AudioRingBuffer, ConstructionThrowsWhenAlignedCapacityZero) {
    EXPECT_THROW(AudioRingBuffer(3, 4), std::invalid_argument);
}

TEST(AudioRingBuffer, WriteAndReadSimple) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> data = {1, 2, 3, 4, 5};
    EXPECT_EQ(buf.write(data), 5);

    std::vector<uint8_t> dest(5);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 5);
    EXPECT_FALSE(result.had_underrun);
    EXPECT_EQ(dest, data);
}

TEST(AudioRingBuffer, ReadPadsWithSilenceOnUnderrun) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> data = {1, 2, 3};
    buf.write(data);

    std::vector<uint8_t> dest(10);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 3);
    EXPECT_TRUE(result.had_underrun);
    EXPECT_EQ(dest[0], 1);
    EXPECT_EQ(dest[1], 2);
    EXPECT_EQ(dest[2], 3);
    for (size_t i = 3; i < 10; ++i) {
        EXPECT_EQ(dest[i], 0) << "Position " << i << " should be silence";
    }
}

TEST(AudioRingBuffer, ReadEmptyReturnsUnderrun) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> dest(10);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 0);
    EXPECT_TRUE(result.had_underrun);
    EXPECT_TRUE(std::all_of(dest.begin(), dest.end(), [](uint8_t v){ return v == 0; }));
}

TEST(AudioRingBuffer, WriteRespectsFrameAlignment) {
    AudioRingBuffer buf(1024, 4); // 4-byte frames
    std::vector<uint8_t> data = {1, 2, 3}; // 3 bytes, not aligned
    EXPECT_EQ(buf.write(data), 0); // Should write 0 bytes (aligned down to 0)
    EXPECT_TRUE(buf.empty());

    std::vector<uint8_t> data2 = {1, 2, 3, 4, 5, 6, 7}; // 7 bytes -> 4 aligned
    EXPECT_EQ(buf.write(data2), 4);
    EXPECT_EQ(buf.size(), 4);
}

TEST(AudioRingBuffer, ReadRespectsFrameAlignment) {
    AudioRingBuffer buf(1024, 4);
    std::vector<uint8_t> data = {1, 2, 3, 4, 5, 6, 7, 8}; // 8 bytes
    buf.write(data);

    std::vector<uint8_t> dest(6); // Request 6, aligned down to 4
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 4);
    EXPECT_TRUE(result.had_underrun); // Because we got 4 but requested 6
    EXPECT_EQ(dest[0], 1);
    EXPECT_EQ(dest[1], 2);
    EXPECT_EQ(dest[2], 3);
    EXPECT_EQ(dest[3], 4);
    EXPECT_EQ(dest[4], 0);
    EXPECT_EQ(dest[5], 0);
}

TEST(AudioRingBuffer, FifoOrder) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> data1 = {1, 2, 3};
    std::vector<uint8_t> data2 = {4, 5, 6};
    buf.write(data1);
    buf.write(data2);

    std::vector<uint8_t> dest(6);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 6);
    EXPECT_FALSE(result.had_underrun);
    EXPECT_EQ(dest[0], 1);
    EXPECT_EQ(dest[1], 2);
    EXPECT_EQ(dest[2], 3);
    EXPECT_EQ(dest[3], 4);
    EXPECT_EQ(dest[4], 5);
    EXPECT_EQ(dest[5], 6);
}

TEST(AudioRingBuffer, WrapAroundWrite) {
    AudioRingBuffer buf(16);
    // Fill buffer almost completely
    std::vector<uint8_t> data1(12, 0xAA);
    buf.write(data1);
    EXPECT_EQ(buf.size(), 12);
    EXPECT_EQ(buf.availableSpace(), 4);

    // Read some to create gap at beginning
    std::vector<uint8_t> temp(8);
    buf.read(temp);
    EXPECT_EQ(buf.size(), 4);
    EXPECT_EQ(buf.availableSpace(), 12);

    // Write more than the gap at end - should wrap around
    std::vector<uint8_t> data2(10, 0xBB);
    buf.write(data2);
    EXPECT_EQ(buf.size(), 14);
}

TEST(AudioRingBuffer, WrapAroundRead) {
    AudioRingBuffer buf(16);
    std::vector<uint8_t> data(14);
    std::iota(data.begin(), data.end(), 1);
    buf.write(data);

    // Read 10, leaving 4 at wrap boundary
    std::vector<uint8_t> dest1(10);
    buf.read(dest1);
    EXPECT_EQ(buf.size(), 4);

    // Read remaining 4 (wraps around)
    std::vector<uint8_t> dest2(4);
    auto result = buf.read(dest2);
    EXPECT_EQ(result.elements_read, 4);
    EXPECT_FALSE(result.had_underrun);
    for (size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(dest2[i], static_cast<uint8_t>(11 + i));
    }
}

TEST(AudioRingBuffer, DropOldestOnOverflow) {
    AudioRingBuffer buf(16, 1); // 1-byte alignment for simplicity
    std::vector<uint8_t> data1(16);
    std::iota(data1.begin(), data1.end(), 1);
    buf.write(data1);
    EXPECT_EQ(buf.size(), 16);
    EXPECT_TRUE(buf.empty() == false);

    // Write 8 more bytes - should drop oldest 8
    std::vector<uint8_t> data2(8, 0xFF);
    size_t written = buf.write(data2);
    EXPECT_EQ(written, 8);
    EXPECT_EQ(buf.size(), 16); // Still full

    // Read all - should get 8 old bytes (9-16) + 8 new bytes (0xFF)
    std::vector<uint8_t> dest(16);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 16);
    EXPECT_FALSE(result.had_underrun);

    // First 8 should be 9-16
    for (size_t i = 0; i < 8; ++i) {
        EXPECT_EQ(dest[i], static_cast<uint8_t>(9 + i));
    }
    // Last 8 should be 0xFF
    for (size_t i = 8; i < 16; ++i) {
        EXPECT_EQ(dest[i], 0xFF);
    }
}

TEST(AudioRingBuffer, DropOldestRespectsFrameAlignment) {
    AudioRingBuffer buf(32, 4); // 4-byte frames
    // Fill with 8 frames (32 bytes)
    std::vector<uint8_t> data(32);
    std::iota(data.begin(), data.end(), 1);
    buf.write(data);
    EXPECT_EQ(buf.size(), 32);

    // Write 2 frames (8 bytes) - should drop 2 oldest frames (8 bytes)
    std::vector<uint8_t> new_data(8, 0xFF);
    buf.write(new_data);

    // Read all - first 6 frames should be original frames 3-8, last 2 frames 0xFF
    std::vector<uint8_t> dest(32);
    buf.read(dest);

    // Check first frame (should be original frame 3: bytes 9,10,11,12)
    EXPECT_EQ(dest[0], 9);
    EXPECT_EQ(dest[1], 10);
    EXPECT_EQ(dest[2], 11);
    EXPECT_EQ(dest[3], 12);

    // Check last frame (should be 0xFF)
    for (size_t i = 28; i < 32; ++i) {
        EXPECT_EQ(dest[i], 0xFF);
    }
}

TEST(AudioRingBuffer, ClearResetsBuffer) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> data(100, 0xAA);
    buf.write(data);
    EXPECT_EQ(buf.size(), 100);

    buf.clear();
    EXPECT_EQ(buf.size(), 0);
    EXPECT_TRUE(buf.empty());

    // Should be able to write again
    std::vector<uint8_t> data2(50, 0xBB);
    buf.write(data2);
    EXPECT_EQ(buf.size(), 50);
}

TEST(AudioRingBuffer, AbortPreventsFurtherOperations) {
    AudioRingBuffer buf(1024);
    buf.abort();
    EXPECT_TRUE(buf.isAborted());

    std::vector<uint8_t> data(10, 0xAA);
    EXPECT_EQ(buf.write(data), 0);

    std::vector<uint8_t> dest(10);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 0);
    EXPECT_FALSE(result.had_underrun); // No underrun, just aborted
}

TEST(AudioRingBuffer, DestructorCallsAbort) {
    // Can't easily test destructor behavior, but ensure it compiles and runs
    {
        AudioRingBuffer buf(1024);
        std::vector<uint8_t> data(10, 0xAA);
        buf.write(data);
    } // Destructor called here
    SUCCEED();
}

TEST(AudioRingBuffer, AvailableSpace) {
    AudioRingBuffer buf(100, 1);
    EXPECT_EQ(buf.availableSpace(), 100);

    std::vector<uint8_t> data(30, 0xAA);
    buf.write(data);
    EXPECT_EQ(buf.availableSpace(), 70);

    std::vector<uint8_t> dest(20);
    buf.read(dest);
    EXPECT_EQ(buf.availableSpace(), 90);
}

TEST(AudioRingBuffer, AvailableAliasForSize) {
    AudioRingBuffer buf(100);
    EXPECT_EQ(buf.available(), buf.size());

    std::vector<uint8_t> data(25, 0xAA);
    buf.write(data);
    EXPECT_EQ(buf.available(), buf.size());
    EXPECT_EQ(buf.available(), 25);
}

TEST(AudioRingBuffer, ConcurrencyStressTest) {
    AudioRingBuffer buf(4096);
    std::atomic<bool> stop{false};
    std::atomic<size_t> total_written{0};
    std::atomic<size_t> total_read{0};
    std::atomic<size_t> underruns{0};

    auto writer = [&]() {
        std::vector<uint8_t> data(64);
        std::iota(data.begin(), data.end(), 1);
        while (!stop.load()) {
            size_t written = buf.write(data);
            total_written += written;
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    };

    auto reader = [&]() {
        std::vector<uint8_t> dest(128);
        while (!stop.load()) {
            auto result = buf.read(dest);
            total_read += result.elements_read;
            if (result.had_underrun) underruns++;
            std::this_thread::sleep_for(std::chrono::microseconds(150));
        }
    };

    std::thread w1(writer);
    std::thread w2(writer);
    std::thread r1(reader);
    std::thread r2(reader);

    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    stop = true;

    w1.join();
    w2.join();
    r1.join();
    r2.join();

    // Just verify no crashes and basic invariants
    EXPECT_GE(total_written.load(), total_read.load());
    EXPECT_LE(buf.size(), buf.capacity());
}

TEST(AudioRingBuffer, ConcurrencyWithAbort) {
    AudioRingBuffer buf(4096);
    std::atomic<bool> stop{false};

    auto writer = [&]() {
        std::vector<uint8_t> data(32, 0xAA);
        while (!stop.load()) {
            buf.write(data);
        }
    };

    auto reader = [&]() {
        std::vector<uint8_t> dest(64);
        while (!stop.load()) {
            buf.read(dest);
        }
    };

    std::thread w(writer);
    std::thread r(reader);

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    buf.abort();
    stop = true;

    w.join();
    r.join();

    EXPECT_TRUE(buf.isAborted());
}

TEST(AudioRingBuffer, LargeWriteExceedingCapacity) {
    AudioRingBuffer buf(64);
    std::vector<uint8_t> data(100, 0xAA); // Larger than buffer
    size_t written = buf.write(data);
    EXPECT_EQ(written, 64); // Should write up to capacity
    EXPECT_EQ(buf.size(), 64);
    EXPECT_TRUE(buf.empty() == false);
}

TEST(AudioRingBuffer, ReadAfterLargeWrite) {
    AudioRingBuffer buf(64);
    std::vector<uint8_t> data(100);
    std::iota(data.begin(), data.end(), 1);
    buf.write(data);

    std::vector<uint8_t> dest(64);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 64);
    EXPECT_FALSE(result.had_underrun);
    // Should contain the last 64 bytes written (37-100)
    for (size_t i = 0; i < 64; ++i) {
        EXPECT_EQ(dest[i], static_cast<uint8_t>(37 + i));
    }
}

TEST(AudioRingBuffer, NonCopyableNonMovable) {
    AudioRingBuffer buf1(1024);
    // These should not compile if uncommented:
    // AudioRingBuffer buf2 = buf1; // copy
    // AudioRingBuffer buf3 = std::move(buf1); // move
    // buf1 = buf1; // copy assign
    // buf1 = std::move(buf1); // move assign
    SUCCEED();
}

TEST(AudioRingBuffer, ZeroByteWrite) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> empty;
    EXPECT_EQ(buf.write(empty), 0);
    EXPECT_EQ(buf.size(), 0);
}

TEST(AudioRingBuffer, ZeroByteRead) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> dest;
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 0);
    EXPECT_FALSE(result.had_underrun);
}

TEST(AudioRingBuffer, PartialRead) {
    AudioRingBuffer buf(1024);
    std::vector<uint8_t> data(100, 0xAA);
    buf.write(data);

    std::vector<uint8_t> dest(50);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 50);
    EXPECT_FALSE(result.had_underrun);
    EXPECT_EQ(buf.size(), 50);

    // Read remaining
    std::vector<uint8_t> dest2(50);
    result = buf.read(dest2);
    EXPECT_EQ(result.elements_read, 50);
    EXPECT_FALSE(result.had_underrun);
    EXPECT_EQ(buf.size(), 0);
}

TEST(AudioRingBuffer, FrameAlignmentOneBehavesAsByteBuffer) {
    AudioRingBuffer buf(100, 1);
    std::vector<uint8_t> data(37); // Prime number, not aligned to anything > 1
    std::iota(data.begin(), data.end(), 1);
    EXPECT_EQ(buf.write(data), 37);

    std::vector<uint8_t> dest(37);
    auto result = buf.read(dest);
    EXPECT_EQ(result.elements_read, 37);
    EXPECT_FALSE(result.had_underrun);
    EXPECT_EQ(dest, data);
}
