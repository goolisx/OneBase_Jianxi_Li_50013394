#include "onebase/execution/executors/seq_scan_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

SeqScanExecutor::SeqScanExecutor(ExecutorContext *exec_ctx, const SeqScanPlanNode *plan)
    : AbstractExecutor(exec_ctx), plan_(plan) {}

void SeqScanExecutor::Init() {
  // TODO(student): Initialize the sequential scan
  // - Get the table from catalog using plan_->GetTableOid()
  // - Set up iterator to table_heap->Begin()
  table_info_ = GetExecutorContext()->GetCatalog()->GetTable(plan_->GetTableOid());
  iter_ = table_info_->table_->Begin();
  end_ = table_info_->table_->End();
}

auto SeqScanExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Return the next tuple from the table
  // - Advance iterator, skip tuples that don't match predicate
  // - Return false when no more tuples
  while (iter_ != end_){
    Tuple cur = *iter_;
    ++iter_ ;
    if((plan_->GetPredicate()!= nullptr)&&(!plan_->GetPredicate()->Evaluate(&cur, &table_info_->schema_).GetAsBoolean())){continue;}
    if (tuple != nullptr){
      std::vector<Value> vals;
      vals.reserve(table_info_->schema_.GetColumnCount());
      uint32_t i = 0;
      while(i < table_info_->schema_.GetColumnCount()){
        vals.push_back(cur.GetValue(&table_info_->schema_, i));
        i += 1;
      }
      *tuple = Tuple(std::move(vals));
      tuple->SetRID(cur.GetRID());
    }
    if (rid != nullptr){ *rid = cur.GetRID();}
    return true;
    
  }
  
  return false;
  
}

}  // namespace onebase
