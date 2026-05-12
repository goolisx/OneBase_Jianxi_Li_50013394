#include "onebase/concurrency/lock_manager.h"
#include "onebase/common/exception.h"

namespace onebase {

auto LockManager::LockShared(Transaction *txn, const RID &rid) -> bool {
  // TODO(student): Implement shared lock acquisition using 2PL
  // - Check transaction state (must be GROWING)
  // - Add lock request to queue
  // - Wait until granted (no exclusive locks held by others)
  // - Add to txn's shared lock set
  std::unique_lock lock(latch_);
  if(txn->GetState() != TransactionState::GROWING){
    txn->SetState(TransactionState::ABORTED);
    return false;
  }

  if(txn->IsSharedLocked(rid)|| txn->IsExclusiveLocked(rid)) return true;
  auto &que = lock_table_[rid];
  que.request_queue_.emplace_back(txn->GetTransactionId(), LockMode::SHARED);
  auto iter = std::prev(que.request_queue_.end());
  auto ok = true;
  while (true) {
  ok = true;
  for (const auto &req : que.request_queue_) {
    if (req.txn_id_ != txn->GetTransactionId() && req.granted_ && req.lock_mode_ == LockMode::EXCLUSIVE) {
      ok = false;
      break;
    }
    if (req.txn_id_ != txn->GetTransactionId() && !req.granted_ && req.lock_mode_ == LockMode::EXCLUSIVE) {
      ok = false;
      break;
    }
  }
  if (ok) break; 
  que.cv_.wait(lock);
}
  iter->granted_=true;
  
  
  txn->GetSharedLockSet()->insert(rid);
  return true;


}

auto LockManager::LockExclusive(Transaction *txn, const RID &rid) -> bool {
  // TODO(student): Implement exclusive lock acquisition using 2PL
  // - Check transaction state (must be GROWING)
  // - Add lock request to queue
  // - Wait until granted (no other locks held)
  // - Add to txn's exclusive lock set
  std::unique_lock lock(latch_);
  if(txn->GetState() != TransactionState::GROWING){
    txn->SetState(TransactionState::ABORTED);
    return false;
  }
  if(txn->IsExclusiveLocked(rid)) return true;
  auto &que = lock_table_[rid];
  que.request_queue_.emplace_back(txn->GetTransactionId(), LockMode::EXCLUSIVE);
  auto iter = std::prev(que.request_queue_.end());
  auto ok = true;
  while (true) {

    ok = true;

    for (const auto &req : que.request_queue_) {
      if (req.txn_id_ != txn->GetTransactionId() && req.granted_) {
        ok = false;
        break;
      }
      
    }
    if (ok) { break; }
    
    que.cv_.wait(lock);
  }

  iter->granted_=true;
  txn->GetExclusiveLockSet()->insert(rid);
  return true;
}

auto LockManager::LockUpgrade(Transaction *txn, const RID &rid) -> bool {
  // TODO(student): Upgrade shared lock to exclusive
  // - Only one upgrade at a time per queue
  // - Wait until all other shared locks released
  std::unique_lock lock(latch_);
  if(txn->GetState() != TransactionState::GROWING||!txn->IsSharedLocked(rid)){
    txn->SetState(TransactionState::ABORTED);
    return false;
  }

  auto &que = lock_table_[rid];
  if(que.upgrading_){
    txn->SetState(TransactionState::ABORTED);
    return false;
  }
  que.upgrading_ = true;
  auto iter = que.request_queue_.begin();
  while (iter != que.request_queue_.end()) {
    if (iter->txn_id_ == txn->GetTransactionId() && iter->granted_ && iter->lock_mode_ == LockMode::SHARED) { break; }
    iter = std::next(iter);
  }
  iter->lock_mode_ = LockMode::EXCLUSIVE;
  iter->granted_ = false;
  txn->GetSharedLockSet()->erase(rid);

  bool ok = false;
  while (!ok) {
    ok = true;
    for (const auto &req : que.request_queue_) {
      if (req.txn_id_ != txn->GetTransactionId() && req.granted_) {
        ok = false;
        break;
      }
    }
    if (ok) ok = !que.request_queue_.empty() && que.request_queue_.front().txn_id_ == txn->GetTransactionId(); 
    if (!ok) que.cv_.wait(lock); 
  }
  
  
  iter->granted_ = true;
  que.upgrading_ = false;
  txn->GetExclusiveLockSet()->insert(rid);
  que.cv_.notify_all();
  
  return true;

}

auto LockManager::Unlock(Transaction *txn, const RID &rid) -> bool {
  // TODO(student): Release a lock
  // - Transition txn to SHRINKING state (2PL)
  // - Remove from request queue
  // - Notify waiting transactions
  std::unique_lock lock(latch_);
  auto tab_it = lock_table_.find(rid);
  
  
  if(tab_it == lock_table_.end()) return false;
  auto &que = tab_it->second;
  auto iter = que.request_queue_.begin();
  
  while (iter != que.request_queue_.end()) {
  if (iter->txn_id_ == txn->GetTransactionId()) break; 
  iter = std::next(iter);
}

  if (iter == que.request_queue_.end()) return false;
  if (iter->lock_mode_ == LockMode::SHARED) {txn->GetSharedLockSet()->erase(rid);}
  else{txn->GetExclusiveLockSet()->erase(rid);}
  
  que.request_queue_.erase(iter);
  if(txn->GetState() == TransactionState::GROWING) txn->SetState(TransactionState::SHRINKING);
  tab_it->second.cv_.notify_all();
  return true;
}

}  // namespace onebase
