#include "onebase/execution/executors/sort_executor.h"
#include <algorithm>
#include "onebase/common/exception.h"

namespace onebase {

SortExecutor::SortExecutor(ExecutorContext *exec_ctx, const SortPlanNode *plan,
                            std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void SortExecutor::Init() {
  // TODO(student): Materialize all tuples from child, then sort
  // - Scan all child tuples into sorted_tuples_
  // - Sort using order_by expressions and directions
  // - Reset cursor_ to 0
  sorted_tuples_.clear();
  cursor_ = 0;
  child_executor_->Init();
  Tuple tuple;
  RID rid;
  while( child_executor_->Next(&tuple, &rid)){ sorted_tuples_.push_back(tuple);}
  auto &sch = child_executor_->GetOutputSchema();
  int n = static_cast<int>(sorted_tuples_.size());
  int i = 0;
  while (i < n) {
    int j = i + 1;
    while (j < n) {
      bool swp = false;
      bool set = false;

      for (const auto &[asc, exp] : plan_->GetOrderBys()) {
        const auto av = exp->Evaluate(&sorted_tuples_[i], &sch);
        const auto bv = exp->Evaluate(&sorted_tuples_[j], &sch);
        if (av.CompareEquals(bv).GetAsBoolean()) { continue; }
        if (asc) {swp = av.CompareGreaterThan(bv).GetAsBoolean(); }
        else {swp = av.CompareLessThan(bv).GetAsBoolean(); }
        set = true;
        break;
      }
      if (set && swp){std::swap(sorted_tuples_[i], sorted_tuples_[j]); }
      j += 1;
    }
    i += 1;
  }
}

auto SortExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Return next sorted tuple
  if(cursor_>= sorted_tuples_.size()) return false;
  if(tuple != nullptr)*tuple= sorted_tuples_[cursor_];
  
  if(rid != nullptr) *rid = sorted_tuples_[cursor_].GetRID();
  cursor_ += 1;
  return true;
}

}  // namespace onebase
