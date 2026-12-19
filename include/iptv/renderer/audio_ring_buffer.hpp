#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <stdexcept>
#include <vector>

namespace iptv::renderer {

// ponytail: concrete uint8_t DropOldest ring buffer (no template/Block). ceiling: single SDL2
// byte-stream consumer. upgrade: re-add Block or template if a second audio backend or offline sink
// needs backpressure.

/** @brief Outcome of an AudioRingBuffer::read() call. */
struct AudioReadResult {
  size_t elements_read{0};   ///< Number of bytes read.
  bool had_underrun{false};  ///< True if silence padding was needed.
};

/** @brief Thread-safe, frame-aligned byte ring buffer using non-blocking DropOldest policy. */
class AudioRingBuffer {
 public:
  /** @brief Constructs a ring buffer with aligned byte capacity. @throws std::invalid_argument on
   * zero args. */
  explicit AudioRingBuffer(size_t capacity_bytes, size_t frame_alignment = 1)
      : frame_alignment_(frame_alignment), write_pos_(0), read_pos_(0), size_(0), aborted_(false) {
    if (capacity_bytes == 0) {
      throw std::invalid_argument("capacity_bytes must be > 0");
    }
    if (frame_alignment == 0) {
      throw std::invalid_argument("frame_alignment must be > 0");
    }
    const size_t aligned_cap = alignDown(capacity_bytes, frame_alignment);
    if (aligned_cap == 0) {
      throw std::invalid_argument("aligned capacity became 0");
    }
    buffer_.resize(aligned_cap);
  }

  AudioRingBuffer(const AudioRingBuffer&) = delete;
  AudioRingBuffer& operator=(const AudioRingBuffer&) = delete;
  AudioRingBuffer(AudioRingBuffer&&) = delete;
  AudioRingBuffer& operator=(AudioRingBuffer&&) = delete;

  /** @brief Aborts pending operations and destroys the buffer. */
  ~AudioRingBuffer() { abort(); }

  /** @brief Writes frame-aligned bytes, dropping oldest frames on overflow. @return Bytes written.
   */
  size_t write(std::span<const uint8_t> data) {
    if (data.empty())
      return 0;

    std::lock_guard<std::mutex> lock(mutex_);
    if (aborted_)
      return 0;

    const size_t aligned_bytes = alignDown(data.size(), frame_alignment_);
    if (aligned_bytes == 0)
      return 0;

    const size_t bytes_to_write = std::min(aligned_bytes, buffer_.size());
    const uint8_t* src = data.data() + (aligned_bytes - bytes_to_write);

    if (size_ + bytes_to_write > buffer_.size()) {
      const size_t overflow = size_ + bytes_to_write - buffer_.size();
      const size_t aligned_overflow = alignUp(overflow, frame_alignment_);
      dropOldest(aligned_overflow);
    }

    const size_t first_chunk = std::min(bytes_to_write, buffer_.size() - write_pos_);
    std::copy_n(src, first_chunk, buffer_.data() + write_pos_);

    if (first_chunk < bytes_to_write) {
      std::copy_n(src + first_chunk, bytes_to_write - first_chunk, buffer_.data());
    }

    write_pos_ = (write_pos_ + bytes_to_write) % buffer_.size();
    size_ += bytes_to_write;

    return bytes_to_write;
  }

  /** @brief Reads frame-aligned bytes into dest, zero-filling any underrun tail. */
  AudioReadResult read(std::span<uint8_t> dest) {
    AudioReadResult result;

    if (dest.empty())
      return result;

    std::lock_guard<std::mutex> lock(mutex_);
    if (aborted_)
      return result;

    const size_t aligned_request = alignDown(dest.size(), frame_alignment_);
    if (aligned_request == 0)
      return result;

    const size_t available_bytes = size_;
    const size_t bytes_to_read = std::min(aligned_request, available_bytes);

    if (bytes_to_read == 0) {
      std::fill(dest.begin(), dest.end(), uint8_t{0});
      result.had_underrun = true;
      result.elements_read = 0;
      return result;
    }

    const size_t first_chunk = std::min(bytes_to_read, buffer_.size() - read_pos_);
    std::copy_n(buffer_.data() + read_pos_, first_chunk, dest.data());

    if (first_chunk < bytes_to_read) {
      std::copy_n(buffer_.data(), bytes_to_read - first_chunk, dest.data() + first_chunk);
    }

    if (bytes_to_read < dest.size()) {
      std::fill(dest.begin() + bytes_to_read, dest.end(), uint8_t{0});
      result.had_underrun = true;
    }

    read_pos_ = (read_pos_ + bytes_to_read) % buffer_.size();
    size_ -= bytes_to_read;
    result.elements_read = bytes_to_read;

    return result;
  }

  /** @brief Resets buffer contents and dropped-byte counter. */
  void clear() noexcept {
    dropped_bytes_.store(0, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(mutex_);
    read_pos_ = 0;
    write_pos_ = 0;
    size_ = 0;
  }

  /** @brief Marks the buffer as aborted so subsequent reads/writes return immediately. */
  void abort() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    aborted_ = true;
  }

  /** @brief Returns true if abort() has been called. */
  bool isAborted() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return aborted_;
  }

  /** @brief Returns the number of readable bytes currently buffered. */
  size_t size() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
  }

  /** @brief Returns the total aligned byte capacity of the buffer. */
  size_t capacity() const noexcept { return buffer_.size(); }

  /** @brief Returns true if no bytes are currently buffered. */
  bool empty() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_ == 0;
  }

  /** @brief Returns the configured frame alignment in bytes. */
  size_t frameAlignment() const noexcept { return frame_alignment_; }

  /** @brief Returns free writable space in bytes. */
  size_t availableSpace() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return buffer_.size() - size_;
  }

  /** @brief Returns cumulative bytes dropped due to DropOldest overflow. */
  uint64_t droppedBytes() const noexcept { return dropped_bytes_.load(std::memory_order_relaxed); }

 private:
  static size_t alignDown(size_t value, size_t alignment) noexcept {
    return value - (value % alignment);
  }

  static size_t alignUp(size_t value, size_t alignment) noexcept {
    if (alignment == 0)
      return value;
    const size_t remainder = value % alignment;
    return remainder == 0 ? value : value + (alignment - remainder);
  }

  void dropOldest(size_t bytes) {
    if (bytes >= size_) {
      dropped_bytes_.fetch_add(size_, std::memory_order_relaxed);
      read_pos_ = write_pos_;
      size_ = 0;
      return;
    }

    const size_t aligned_bytes = alignDown(bytes, frame_alignment_);
    dropped_bytes_.fetch_add(aligned_bytes, std::memory_order_relaxed);
    read_pos_ = (read_pos_ + aligned_bytes) % buffer_.size();
    size_ -= aligned_bytes;
  }

  std::vector<uint8_t> buffer_;
  const size_t frame_alignment_;
  size_t write_pos_;
  size_t read_pos_;
  size_t size_;
  mutable std::mutex mutex_;
  std::atomic<bool> aborted_;
  std::atomic<uint64_t> dropped_bytes_{0};
};

}  // namespace iptv::renderer
