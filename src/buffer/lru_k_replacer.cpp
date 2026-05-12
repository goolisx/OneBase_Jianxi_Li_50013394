#include "onebase/buffer/lru_k_replacer.h"
#include "onebase/common/exception.h"

namespace onebase {

LRUKReplacer::LRUKReplacer(size_t num_frames, size_t k)
    : max_frames_(num_frames), k_(k) {}

auto LRUKReplacer::Evict(frame_id_t *frame_id) -> bool {
  // TODO(student): Implement LRU-K eviction policy
  // - Find the frame with the largest backward k-distance
  // - Among frames with fewer than k accesses, evict the one with earliest first access
  // - Only consider evictable frames
  std::scoped_lock lock(latch_);
  // Best victim
  frame_id_t vic = INVALID_FRAME_ID;
  bool inf_vic = false;
  size_t vic_com = 0;
  bool found = false;
  // Scan frames
  for (const auto &[candidate, entry] : entries_) {
    if (!entry.is_evictable_) continue;
    bool inf = entry.history_.size() < k_;
    size_t com = 0;
    if (inf == true) {com = entry.history_.front();} 
    else {com = current_timestamp_ - entry.history_.front();}
    if (!found||
        (!inf_vic && inf)||
        ((inf && inf_vic) && (com < vic_com))||
        ((!inf && !inf_vic) && (com > vic_com))
      ){

      found = true;
      vic = candidate;
      inf_vic = inf;
      vic_com = com;
    }
  }
  // No victim
  if(!found) {return false;}
  // Remove victim
  entries_.erase(vic);
  *frame_id  = vic;
  curr_size_ -= 1;
  return true;
}

void LRUKReplacer::RecordAccess(frame_id_t frame_id) {
  // TODO(student): Record a new access for frame_id at current timestamp
  // - If frame_id is new, create an entry
  // - Add current_timestamp_ to the frame's history
  // - Increment current_timestamp_
  std::scoped_lock lock(latch_);
  // Check range
  if (frame_id < 0 || static_cast<size_t>(frame_id) >= max_frames_) {
  throw OneBaseException("frame id out of range", ExceptionType::OUT_OF_RANGE);
}
  // Add access
  auto &entry = entries_[frame_id];
  entry.history_.push_back(current_timestamp_);
  current_timestamp_ += 1;
  // Trim history
  while(entry.history_.size()>k_){
    entry.history_.pop_front();
  }
  
}

void LRUKReplacer::SetEvictable(frame_id_t frame_id, bool set_evictable) {
  // TODO(student): Set whether a frame is evictable
  // - Update curr_size_ accordingly
  std::scoped_lock lock(latch_);
  // Find frame
  auto can_frame = entries_.find(frame_id);
  if (can_frame == entries_.end()){return;}
  // Update size
  if (can_frame->second.is_evictable_ != set_evictable){
    if(set_evictable){curr_size_ += 1;}
    else{curr_size_ -=1;}
    can_frame->second.is_evictable_ = set_evictable;
  }
}

void LRUKReplacer::Remove(frame_id_t frame_id) {
  // TODO(student): Remove a frame from the replacer
  // - The frame must be evictable; throw if not
  std::scoped_lock lock(latch_);
  // Find frame
  auto can_frame = entries_.find(frame_id);
  if (can_frame == entries_.end()){return;}
  // Check frame
  if(!can_frame->second.is_evictable_){throw OneBaseException("CANNOT REMOVE NON-EVICTABLE FRAME", ExceptionType::BUFFER_FULL);}
  else{
    entries_.erase(can_frame);
    curr_size_ -= 1;
  }
}

auto LRUKReplacer::Size() const -> size_t {
  // TODO(student): Return the number of evictable frames
  return curr_size_;
}

}  // namespace onebase
