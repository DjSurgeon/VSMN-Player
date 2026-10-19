#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <mutex>
#include <span>
#include <vector>

namespace iptv::renderer {

enum class OverflowPolicy {
  DropOldest,
  Block
};

struct ReadResult {
  size_t samples_read{0};
  size_t silence_samples{0};
};

template <typename T = uint8_t>
class AudioRingBuffer {
 public:
  explicit AudioRingBuffer(size_t capacity_elements,
                           size_t frame_alignment = 1,
                           OverflowPolicy policy = OverflowPolicy::DropOldest)
      : capacity_elements_(capacity_elements),
        buffer_(capacity_elements),
        frame_alignment_(frame_alignment > 0 ? frame_alignment : 1),
        overflow_policy_(policy) {}

  ~AudioRingBuffer() {
    abort();
  }

  AudioRingBuffer(const AudioRingBuffer&) = delete;
  AudioRingBuffer& operator=(const AudioRingBuffer&) = delete;
  AudioRingBuffer(AudioRingBuffer&&) = delete;
  AudioRingBuffer& operator=(AudioRingBuffer&&) = delete;

  size_t write(std::span<const T> data) {
    if (data.empty() || capacity_elements_ == 0) {
      return 0;
    }

    std::unique_lock<std::mutex> lock(mutex_);
    if (aborted_) {
      return 0;
    }

    if (overflow_policy_ == OverflowPolicy::DropOldest) {
      if (data.size() > capacity_elements_) {
        const size_t skip = data.size() - capacity_elements_;
        data = data.subspan(skip);
      }

      const size_t current_avail = size_;
      const size_t current_space = capacity_elements_ - current_avail;
      if (data.size() > current_space) {
        const size_t drop_needed = data.size() - current_space;
        const size_t drop = ((drop_needed + frame_alignment_ - 1) / frame_alignment_) * frame_alignment_;
        const size_t actual_drop = std::min(drop, current_avail);
        read_idx_ = (read_idx_ + actual_drop) % capacity_elements_;
        size_ -= actual_drop;
      }
    } else {
      if (data.size() > capacity_elements_) {
        return 0;
      }
      cv_space_.wait(lock, [this, data]() -> bool {
        return aborted_ || (capacity_elements_ - size_) >= data.size();
      });
      if (aborted_) {
        return 0;
      }
    }

    const size_t n = data.size();
    const size_t first_part = std::min(n, capacity_elements_ - write_idx_);
    std::copy(data.begin(), data.begin() + first_part, buffer_.begin() + write_idx_);
    if (first_part < n) {
      std::copy(data.begin() + first_part, data.end(), buffer_.begin());
    }

    write_idx_ = (write_idx_ + n) % capacity_elements_;
    size_ += n;

    lock.unlock();
    cv_data_.notify_all();
    return n;
  }

  ReadResult read(std::span<T> out_data, T silence_value = T{}) {
    if (out_data.empty()) {
      return ReadResult{0, 0};
    }

    std::unique_lock<std::mutex> lock(mutex_);
    if (aborted_) {
      std::fill(out_data.begin(), out_data.end(), silence_value);
      return ReadResult{0, out_data.size()};
    }
    if (capacity_elements_ == 0) {
      std::fill(out_data.begin(), out_data.end(), silence_value);
      return ReadResult{0, out_data.size()};
    }

    const size_t to_read = std::min(out_data.size(), size_);
    const size_t silence = out_data.size() - to_read;

    if (to_read > 0) {
      const size_t first_part = std::min(to_read, capacity_elements_ - read_idx_);
      std::copy(buffer_.begin() + read_idx_, buffer_.begin() + read_idx_ + first_part, out_data.begin());
      if (to_read > first_part) {
        std::copy(buffer_.begin(), buffer_.begin() + (to_read - first_part), out_data.begin() + first_part);
      }
      read_idx_ = (read_idx_ + to_read) % capacity_elements_;
      size_ -= to_read;
    }

    if (silence > 0) {
      std::fill(out_data.begin() + to_read, out_data.end(), silence_value);
    }

    lock.unlock();
    cv_space_.notify_all();
    return ReadResult{to_read, silence};
  }

  size_t available() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
  }

  size_t space() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return capacity_elements_ - size_;
  }

  size_t capacity() const noexcept {
    return capacity_elements_;
  }

  void clear() noexcept {
    std::unique_lock<std::mutex> lock(mutex_);
    read_idx_ = 0;
    write_idx_ = 0;
    size_ = 0;
    lock.unlock();
    cv_space_.notify_all();
  }

  void abort() noexcept {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      aborted_ = true;
    }
    cv_data_.notify_all();
    cv_space_.notify_all();
  }

  bool isAborted() const noexcept {
    return aborted_.load(std::memory_order_relaxed);
  }

 private:
  mutable std::mutex mutex_;
  std::condition_variable cv_data_;
  std::condition_variable cv_space_;
  size_t capacity_elements_{0};
  std::vector<T> buffer_;
  size_t frame_alignment_{1};
  OverflowPolicy overflow_policy_{OverflowPolicy::DropOldest};
  size_t read_idx_{0};
  size_t write_idx_{0};
  size_t size_{0};
  std::atomic<bool> aborted_{false};
};

}  // namespace iptv::renderer
