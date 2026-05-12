#include "onebase/execution/executors/insert_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

InsertExecutor::InsertExecutor(ExecutorContext *exec_ctx, const InsertPlanNode *plan,
                               std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void InsertExecutor::Init() {
  // TODO(student): Initialize child executor
  has_inserted_ = false;
  child_executor_->Init();
}

auto InsertExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Insert tuples from child into the table
  // - Get tuples from child, insert into table_heap
  // - Update any indexes
  // - Return count of inserted rows as a single integer tuple
  if(has_inserted_){return false;}
  int count = 0;
  auto *tinfo = GetExecutorContext()->GetCatalog()->GetTable(plan_->GetTableOid());
  Tuple ctup;
  RID crid;
  while(child_executor_->Next(&ctup, &crid)){
    auto nrid = tinfo->table_->InsertTuple(ctup);
    if(!nrid.has_value()){continue;}
    for(auto *idx : GetExecutorContext()->GetCatalog()->GetTableIndexes(tinfo->name_)){
      if(idx->SupportsPointLookup()){
        int32_t key = ctup.GetValue(&tinfo->schema_, idx->GetLookupAttr()).GetAsInteger();
        idx->InsertEntry(key, nrid.value());
      }
    }
    count += 1;
  }
  if(tuple != nullptr){*tuple = Tuple({Value(TypeId::INTEGER, count)});}
  has_inserted_ = true;
  return true;
}

}  // namespace onebase
