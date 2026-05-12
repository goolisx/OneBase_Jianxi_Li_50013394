#include "onebase/execution/executors/update_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

UpdateExecutor::UpdateExecutor(ExecutorContext *exec_ctx, const UpdatePlanNode *plan,
                               std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void UpdateExecutor::Init() {
  // TODO(student): Initialize child executor
  has_updated_ = false;
  child_executor_->Init();
}

auto UpdateExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Update tuples using update expressions
  // - Get tuples from child, evaluate update expressions, update table_heap
  // - Return count of updated rows
  if(has_updated_){return false;}
  int count = 0;
  auto *tinfo = GetExecutorContext()->GetCatalog()->GetTable(plan_->GetTableOid());
  Tuple ctup;
  RID crid;
  while(child_executor_->Next(&ctup, &crid)){
    std::vector<Value> vals;
    vals.reserve(plan_->GetUpdateExpressions().size());
    for(auto &expr : plan_->GetUpdateExpressions()){
      vals.push_back(expr->Evaluate(&ctup, &child_executor_->GetOutputSchema()));
    }
    Tuple ntup(vals);
    RID old_rid = ctup.GetRID();
    if(tinfo->table_->UpdateTuple(old_rid, ntup)){
      ntup.SetRID(old_rid);
      for(auto *idx : GetExecutorContext()->GetCatalog()->GetTableIndexes(tinfo->name_)){
        if(idx->SupportsPointLookup()){
          int32_t old_key = ctup.GetValue(&tinfo->schema_, idx->GetLookupAttr()).GetAsInteger();
          int32_t new_key = ntup.GetValue(&tinfo->schema_, idx->GetLookupAttr()).GetAsInteger();
          idx->RemoveEntry(old_key, old_rid);
          idx->InsertEntry(new_key, old_rid);
        }
      }
      count += 1;
    }
  }
  if(tuple != nullptr){*tuple = Tuple({Value(TypeId::INTEGER, count)});}
  has_updated_ = true;
  return true;
}

}  // namespace onebase
