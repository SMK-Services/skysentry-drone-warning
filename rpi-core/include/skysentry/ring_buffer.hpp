#pragma once
// skysentry/ring_buffer.hpp - fixed-capacity sliding window of samples.
// Used by the fusion engine to smooth noisy telemetry and to implement the
// novelty window (2-sensor agreement within a time span).
#include <cstddef>
#include <deque>

namespace sky {

template <typename T> class RingBuffer {
public:
  explicit RingBuffer(size_t capacity) : cap_(capacity) {}
  void push(const T &v) {
    if (buf_.size() >= cap_ && cap_ > 0)
      buf_.pop_front();
    buf_.push_back(v);
  }
  void clear() { buf_.clear(); }
  size_t size() const { return buf_.size(); }
  size_t capacity() const { return cap_; }
  bool empty() const { return buf_.empty(); }
  T back() const { return buf_.back(); }
  const std::deque<T> &data() const { return buf_; }

private:
  std::deque<T> buf_;
  size_t cap_;
};

} // namespace sky
