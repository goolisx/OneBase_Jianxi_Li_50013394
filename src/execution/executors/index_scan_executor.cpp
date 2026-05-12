#include "onebase/execution/executors/index_scan_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

IndexScanExecutor::IndexScanExecutor(ExecutorContext *exec_ctx, const IndexScanPlanNode *plan)
    : AbstractExecutor(exec_ctx), plan_(plan) {}

void IndexScanExecutor::Init() {
  // TODO(student): Initialize index scan using the B+ tree index
  table_info_ = GetExecutorContext()->GetCatalog()->GetTable(plan_->GetTableOid());
  index_info_ = GetExecutorContext()->GetCatalog()->GetIndex(plan_->GetIndexOid());
  matching_rids_.clear();
  cursor_ = 0;
  if (table_info_ == nullptr ||
      index_info_ == nullptr ||
      !index_info_->SupportsPointLookup()) return;
  int32_t key = plan_->GetLookupKey()->Evaluate(nullptr, &table_info_->schema_).GetAsInteger();
  auto *rids = index_info_->LookupInteger(key);
  if(rids != nullptr) matching_rids_ = *rids;
}

auto IndexScanExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Return next tuple from index scan
  while (cursor_ < matching_rids_.size()){
    RID cur_rid = matching_rids_[cursor_];
    cursor_ += 1;
    Tuple cur = table_info_->table_->GetTuple(cur_rid);
    if( plan_->GetPredicate()!= nullptr&&
        !plan_->GetPredicate()->Evaluate(&cur, &table_info_->schema_).GetAsBoolean()) continue;
    if(tuple != nullptr) {
      std::vector<Value> vals;
      vals.reserve(table_info_->schema_.GetColumnCount());
      uint32_t i = 0;
      while(i < table_info_->schema_.GetColumnCount()){
        vals.push_back(cur.GetValue(&table_info_->schema_, i));
        i += 1;
      }
      *tuple = Tuple(std::move(vals));
      tuple->SetRID(cur_rid);
    }
    if(rid != nullptr) *rid = cur_rid; 
    return true;
  }


  
  return false;
}

}  // namespace onebase
