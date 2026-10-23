/**
 * @file pts_frame_buffer.hpp
 * @brief Header for the PTS-ordered frame buffer used in the IPTV renderer module.
 *        Provides a thread-safe bounded-capacity queue for decoded frames ordered
 *        by presentation timestamp (PTS) with 33-bit wrap-around handling and
 *        FIFO tie-breaking via sequence numbers.
 */
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"

namespace iptv::renderer {

/**
 * @brief A queued frame item with its timestamp and sequence number.
 *
 * Holds a decoded frame and its associated sequence number for priority
 * queue ordering based on PTS with FIFO tie-breaking.
 *
 * @details This struct pairs a decoded frame with its sequence number,
 *          enabling the PtComparator to order frames by presentation timestamp
 *          while ensuring FIFO stability for identical PTS values through
 *          sequential ordering.
 */
struct QueueItem {
  iptv::decoder::DecodedFrame frame;
  uint64_t seq_num;
};

/**
 * * @brief Min-heap comparator for PTS-ordered frame scheduling.
 *
 * Handles 33-bit PTS wrap-around using a threshold. For identical PTS values,
 * sequence numbers ensure FIFO stability. Used as the priority queue comparator
 * for PtsFrameBuffer.
 *
 * @details The comparator implements a min-heap ordering based on presentation
 *          timestamps. It accounts for 33-bit PTS wrap-around by using a wrap
 *          threshold. When PTS values are within the threshold of each other,
 *          the comparator falls back to sequence number comparison to maintain
 *          FIFO ordering for frames with the same PTS.
 *
 * @note The wrap threshold @c kWrapThreshold is set to (1LL << 32) * 100 / 9
 *       microseconds, which corresponds to half the range of a 33-bit PTS at
 *       90kHz sampling, preventing false wrap-around detection.
 */
struct PtsComparator {
  // Wrap threshold for 33-bit PTS in microseconds.
  // Max 33-bit PTS at 90kHz is (1LL << 33) = 8589934592 ticks.
  // In microseconds: 8589934592 * 100 / 9 = 95443717688 us.
  // Half is approx 47721858844 us. We use (1LL << 32) * 100 / 9 exactly.
  static constexpr int64_t kWrapThreshold = (1LL << 32) * 100 / 9;

  bool operator()(const QueueItem& lhs, const QueueItem& rhs) const {
    int64_t ptsA = lhs.frame.pts;
    int64_t ptsB = rhs.frame.pts;
    int64_t diff = ptsA - ptsB;

    if (std::abs(diff) > kWrapThreshold) {
      // The smaller PTS is the wrapped-around later time.
      return ptsA < ptsB;
    }

    if (ptsA != ptsB) {
      return ptsA > ptsB;  // min-heap: return true if lhs > rhs
    }

    // Sequence number ensures FIFO stability for identical PTS values
    return lhs.seq_num > rhs.seq_num;
  }
};

/**
 * @brief Pure virtual interface for a PTS-ordered frame buffer.
 *
 * Thread-safe bounded-capacity queue that stores decoded frames ordered by
 * presentation timestamp (PTS). Uses a min-heap priority queue with 33-bit
 * PTS wrap-around handling and FIFO tie-breaking via sequence numbers.
 *
 * @note This class is non-copyable and non-movable. All operations are
 *       thread-safe and will block until capacity is available or the buffer
 *       is aborted.
 */
class PtsFrameBuffer {
 public:
  /**
   * @brief Constructs a PtsFrameBuffer with the specified maximum capacity.
   * @param [in] max_capacity Maximum number of frames the buffer can hold.
   * @throws Nothing.
   * @note The buffer is initially empty and not aborted.
   */
  explicit PtsFrameBuffer(std::size_t max_capacity);

  /**
   * @brief Deleted copy constructor to prevent copying of the buffer.
   */
  PtsFrameBuffer(const PtsFrameBuffer&) = delete;
  /**
   * @brief Deleted copy assignment operator to prevent copying of the buffer.
   * @return Reference to this, deleted.
   */
  PtsFrameBuffer& operator=(const PtsFrameBuffer&) = delete;
  /**
   * @brief Deleted move constructor to prevent moving of the buffer.
   */
  PtsFrameBuffer(PtsFrameBuffer&&) = delete;
  /**
   * @brief Deleted move assignment operator to prevent moving of the buffer.
   * @return Reference to this, deleted.
   */
  PtsFrameBuffer& operator=(PtsFrameBuffer&&) = delete;
  /**
   * @brief Destructs the PtsFrameBuffer.
   * @note Any remaining frames in the buffer are lost.
   */
  ~PtsFrameBuffer() = default;

  /**
   * @brief Blocks if full until space is available or aborted.
   * @param [in] frame The decoded frame to push into the buffer.
   * @return true if the frame was successfully pushed, false if the buffer was aborted.
   * @return false if the buffer was aborted and the frame was not pushed.
   * @throws Nothing.
   * @note The calling thread blocks on the cv_full condition variable.
   */
  bool push(iptv::decoder::DecodedFrame frame);

  /**
   * @brief Blocks if empty until frame is available or aborted.
   * @return The decoded frame if available, or std::nullopt if the buffer was aborted.
   * @return std::nullopt if the buffer is aborted or empty aborted state.
   * @throws Nothing.
   * @note The calling thread blocks on the cv_empty condition variable.
   */
  std::optional<iptv::decoder::DecodedFrame> pop();
  std::optional<iptv::decoder::DecodedFrame> pop_for(std::chrono::milliseconds timeout);
  std::size_t size() const noexcept;
  bool isAborted() const noexcept;

  /**
   * @brief Wakes all blocked threads and sets abort flag.
   * All pending operations will complete with std::nullopt or aborted state.
   * @throws Nothing.
   * @note After this call, push() will return false and pop() will return std::nullopt.
   */
  void abort();

 private:
  /**
   * @brief Maximum capacity of the frame buffer.
   */
  std::size_t max_capacity_;

  /**
   * @brief Next sequence number to assign to incoming frames.
   */
  uint64_t next_seq_num_{0};

  /**
   * @brief Flag indicating whether the buffer has been aborted.
   */
  bool aborted_{false};

  /**
   * @brief Internal queue storing framed items ordered by PTS.
   */
  std::vector<QueueItem> queue_;

  /**
   * @brief Mutex for synchronizing access to the buffer.
   */
  mutable std::mutex mutex_;

  /**
   * @brief Condition variable notified when the buffer is not full.
   */
  std::condition_variable cv_empty_;

  /**
   * @brief Condition variable notified when the buffer has space available.
   */
  std::condition_variable cv_full_;
};

}  // namespace iptv::renderer
