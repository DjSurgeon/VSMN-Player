/**
 * @file audio_ring_buffer.hpp
 * @brief Thread-safe ring buffer for audio sample data with configurable overflow policy.
 * @ingroup iptv_renderer
 */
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

/**
 * @enum OverflowPolicy
 * @brief Policy for handling buffer overflow when writing data.
 * @details Specifies the behavior of the ring buffer when a write operation would exceed its capacity.
 */
enum class OverflowPolicy {
    /** @brief Drop oldest samples to make room for new data. */
    DropOldest,
    /** @brief Block until space is available. */
    Block
};

/**
 * @struct ReadResult
 * @brief Result structure returned by AudioRingBuffer::read().
 * @details Contains the number of samples successfully read and the number of silence samples filled due to insufficient data.
 */
struct ReadResult {
    size_t samples_read{0};  /**< @brief Number of samples read. */
    size_t silence_samples{0}; /**< @brief Number of silence samples filled. */
};

/**
 * @class AudioRingBuffer
 * @brief Thread-safe ring buffer for audio sample processing.
 * @tparam T Element type stored in the buffer, defaulting to uint8_t.
 * @details Provides a fixed-capacity ring buffer with configurable overflow policy,
 *          frame alignment, and thread-safe read/write operations using condition variables.
 * @ingroup iptv_renderer
 */
template <typename T = uint8_t>
class AudioRingBuffer {
 public:
    /**
     * @brief Constructs an AudioRingBuffer with the given capacity and configuration.
     * @param capacity_elements Maximum number of elements the buffer can hold.
     * @param frame_alignment Alignment requirement for frames in elements. Must be > 0.
     * @param policy Overflow policy to use when the buffer is full.
     * @throws None (no-throw guarantee)
     */
    explicit AudioRingBuffer(size_t capacity_elements,
                             size_t frame_alignment = 1,
                             OverflowPolicy policy = OverflowPolicy::DropOldest)
        : capacity_elements_(capacity_elements),
          buffer_(capacity_elements),
          frame_alignment_(frame_alignment > 0 ? frame_alignment : 1),
          overflow_policy_(policy) {}

    /**
     * @brief Destructs the AudioRingBuffer and aborts any pending operations.
     * @note Safely clears the buffer and notifies waiting threads.
     */
    ~AudioRingBuffer() {
        abort();
    }

    /**
     * @brief Copy constructor is deleted.
     * @note Copying is not supported to prevent resource management issues.
     */
    AudioRingBuffer(const AudioRingBuffer&) = delete;
    /**
     * @brief Copy assignment operator is deleted.
     * @note Copying is not supported.
     */
    AudioRingBuffer& operator=(const AudioRingBuffer&) = delete;
    /**
     * @brief Move constructor is deleted.
     * @note Moving is not supported.
     */
    AudioRingBuffer(AudioRingBuffer&&) = delete;
    /**
     * @brief Move assignment operator is deleted.
     * @note Moving is not supported.
     */
    AudioRingBuffer& operator=(AudioRingBuffer&&) = delete;

    /**
     * @brief Writes data into the ring buffer.
     * @param[in] data Span of data to write. Elements must match the buffer's template type T.
     * @return Number of samples actually written. May be less than data.size() if buffer space is limited and policy is DropOldest.
     * @throws None (no-throw guarantee).
     * @note If overflow_policy is DropOldest, oldest samples may be dropped to accommodate new data.
     *       If overflow_policy is Block, the call will wait until sufficient space is available.
     */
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

    /**
     * @brief Reads data from the ring buffer.
     * @param[out] out_data Span where read data will be placed. Must match the buffer's template type T.
     * @param[in] silence_value Value used to fill output samples when the buffer has fewer elements than requested.
     * @return A ReadResult containing the number of samples read and the number of silence samples filled.
     * @throws None.
     * @note If the buffer is empty, all output samples will be filled with silence_value.
     *       The number of actual samples read is min(out_data.size(), available()).
     */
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

    /**
     * @brief Returns the number of samples currently available in the buffer.
     * @return Number of samples available for reading.
     * @note Thread-safe.
     */
    size_t available() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return size_;
    }

    /**
     * @brief Returns the number of free spaces remaining in the buffer.
     * @return Number of free slots available for writing.
     * @note Thread-safe.
     */
    size_t space() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return capacity_elements_ - size_;
    }

    /**
     * @brief Returns the total capacity of the buffer.
     * @return Total number of elements the buffer can hold.
     */
    size_t capacity() const noexcept {
        return capacity_elements_;
    }

    /**
     * @brief Clears the buffer, resetting read and write indices and sample count.
     * @note Thread-safe. Notifies all waiting condition variables.
     */
    void clear() noexcept {
        std::unique_lock<std::mutex> lock(mutex_);
        read_idx_ = 0;
        write_idx_ = 0;
        size_ = 0;
        lock.unlock();
        cv_space_.notify_all();
    }

    /**
     * @brief Aborts all pending read/write operations.
     * @note Sets the aborted flag and notifies both data and space condition variables.
     *       After calling this, any blocked wait operations will return immediately.
     */
    void abort() noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            aborted_ = true;
        }
        cv_data_.notify_all();
        cv_space_.notify_all();
    }

    /**
     * @brief Checks if the buffer has been aborted.
     * @return True if the buffer is in aborted state, false otherwise.
     * @note Uses relaxed memory ordering for atomic load.
     */
    bool isAborted() const noexcept {
        return aborted_.load(std::memory_order_relaxed);
    }

 private:
    /**
     * @brief Mutex protecting buffer state.
     */
    mutable std::mutex mutex_;
    /**
     * @brief Condition variable notified when data is available for reading.
     */
    std::condition_variable cv_data_;
    /**
     * @brief Condition variable notified when space is available for writing.
     */
    std::condition_variable cv_space_;
    /**
     * @brief Maximum number of elements the buffer can hold.
     */
    size_t capacity_elements_{0};
    /**
     * @brief Internal storage for buffer elements.
     */
    std::vector<T> buffer_;
    /**
     * @brief Frame alignment requirement in elements.
     */
    size_t frame_alignment_{1};
    /**
     * @brief Overflow policy for handling buffer full conditions.
     */
    OverflowPolicy overflow_policy_{OverflowPolicy::DropOldest};
    /**
     * @brief Index of the next element to read.
     */
    size_t read_idx_{0};
    /**
     * @brief Index of the next element to write.
     */
    size_t write_idx_{0};
    /**
     * @brief Current number of valid samples in the buffer.
     */
    size_t size_{0};
    /**
     * @brief Flag indicating the buffer has been aborted.
     */
    std::atomic<bool> aborted_{false};
};

}  // namespace iptv::renderer
