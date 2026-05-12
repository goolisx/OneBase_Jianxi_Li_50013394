#include "onebase/buffer/buffer_pool_manager.h"
#include "onebase/common/exception.h"
#include "onebase/common/logger.h"

namespace onebase {

BufferPoolManager::BufferPoolManager(size_t pool_size, DiskManager *disk_manager, size_t replacer_k)
    : pool_size_(pool_size), disk_manager_(disk_manager) {
  pages_ = new Page[pool_size_];
  replacer_ = std::make_unique<LRUKReplacer>(pool_size, replacer_k);
  for (size_t i = 0; i < pool_size_; ++i) {
    free_list_.emplace_back(static_cast<frame_id_t>(i));
  }
}

BufferPoolManager::~BufferPoolManager() { delete[] pages_; }

auto BufferPoolManager::NewPage(page_id_t *page_id) -> Page * {
  // TODO(student): Allocate a new page in the buffer pool
  // 1. Pick a victim frame from free list or replacer
  // 2. If victim is dirty, write it back to disk
  // 3. Allocate a new page_id via disk_manager_
  // 4. Update page_table_ and page metadata
  std::scoped_lock lock(latch_);
  
  // pick frame
  frame_id_t frame_id = INVALID_FRAME_ID;
  if(!free_list_.empty()){
    frame_id = free_list_.front();
    free_list_.pop_front();
  }
  else{
    if(!replacer_->Evict(&frame_id)){return nullptr;}
  }
  auto &page = pages_[frame_id];
  
  // Flush old
  if(page.GetPageId()!=INVALID_PAGE_ID){
    if(page.IsDirty()){disk_manager_->WritePage(page.GetPageId(), page.GetData());}
    page_table_.erase(page.GetPageId());
  }
  // Init page
  page.ResetMemory();
  *page_id = disk_manager_->AllocatePage();
  page.page_id_ = *page_id;
  page.is_dirty_ = false;
  page.pin_count_ = 1;
  page_table_[*page_id] = frame_id;
  //Track access
  replacer_->RecordAccess(frame_id);
  replacer_->SetEvictable(frame_id, false);
  return &page;
}

auto BufferPoolManager::FetchPage(page_id_t page_id) -> Page * {
  // TODO(student): Fetch a page from the buffer pool
  // 1. Search page_table_ for existing mapping
  // 2. If not found, pick a victim frame
  // 3. Read page from disk into the frame
  std::scoped_lock lock(latch_);
  
  // Check cache
  auto can_frame = page_table_.find(page_id);
  if(can_frame != page_table_.end()){
    auto &page = pages_[can_frame->second];
    page.pin_count_ += 1;
    replacer_->RecordAccess(can_frame->second);
    replacer_->SetEvictable(can_frame->second, false);
    return &page;
  }
  
  // Pick frame
  frame_id_t frame_id = INVALID_FRAME_ID;
  if(!free_list_.empty()){
    frame_id = free_list_.front();
    free_list_.pop_front();
  }
  else{
    if(!replacer_->Evict(&frame_id)){return nullptr;}
  }
  auto &page = pages_[frame_id];
  // Flush old
  
  if(page.GetPageId() != INVALID_PAGE_ID){
    if(page.IsDirty()){disk_manager_->WritePage(page.GetPageId(), page.GetData());}
    page_table_.erase(page.GetPageId());
  }
  
  // Read page
  page.ResetMemory();
  disk_manager_->ReadPage(page_id, page.GetData());
  page.page_id_ = page_id;
  page.is_dirty_ = false;
  page.pin_count_ = 1;
  page_table_[page_id] = frame_id;
  
  // Track access
  replacer_->RecordAccess(frame_id);
  replacer_->SetEvictable(frame_id, false);
  return &page;
}

auto BufferPoolManager::UnpinPage(page_id_t page_id, bool is_dirty) -> bool {
  // TODO(student): Unpin a page, decrementing pin count
  // - If pin_count reaches 0, set evictable in replacer
  std::scoped_lock lock(latch_);
  // Find page
  auto can_frame = page_table_.find(page_id);
  if(can_frame == page_table_.end()){
    return false;
  }
  auto &page = pages_[can_frame->second];
  
  // Check pin
  if (page.pin_count_ <=0){return false;}
  page.pin_count_ -= 1;
  
  // Set dirty
  if(!page.is_dirty_ && is_dirty){page.is_dirty_ = true;}
  
  // Set evictable
  if (page.pin_count_ == 0){replacer_->SetEvictable(can_frame->second, true);}
  return true;
}

auto BufferPoolManager::DeletePage(page_id_t page_id) -> bool {
  // TODO(student): Delete a page from the buffer pool
  // - Page must have pin_count == 0
  // - Remove from page_table_, reset memory, add frame to free_list_
  
  std::scoped_lock lock(latch_);
  
  // Find page
  auto can_frame = page_table_.find(page_id);
  if (can_frame != page_table_.end()){
    auto frame_id = can_frame->second;
    auto &page = pages_[frame_id];
  
  // Check pin
  if(page.pin_count_ > 0){return false;}
  // Recycle frame
  replacer_->Remove(frame_id);
  page_table_.erase(can_frame);
  page.ResetMemory();
  page.page_id_ = INVALID_PAGE_ID;
  page.pin_count_ = 0;
  page.is_dirty_ = false;
  free_list_.push_back(frame_id);
  
}
  // Deallocate
  
  
  disk_manager_->DeallocatePage(page_id);
  return true;
}


auto BufferPoolManager::FlushPage(page_id_t page_id) -> bool {
  // TODO(student): Force flush a page to disk regardless of dirty flag
  std::scoped_lock lock(latch_);
  // Find page
  
  auto can_frame = page_table_.find(page_id);
  if (can_frame == page_table_.end()){return false;}
  auto frame_id = can_frame->second;
  auto &page = pages_[frame_id];
  
  // Write page
  disk_manager_->WritePage(page_id, page.GetData());
  page.is_dirty_ = false;
  return true;
}

void BufferPoolManager::FlushAllPages() {
  // TODO(student): Flush all pages in the buffer pool to disk
  std::scoped_lock lock(latch_);
  
  
  // Write all
  
  for(auto &[page_id, frame_id]: page_table_){
    
    disk_manager_->WritePage(page_id, pages_[frame_id].GetData());
    pages_[frame_id].is_dirty_ = false;
  }
}

}  // namespace onebase