#include "onebase/execution/executors/delete_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

DeleteExecutor::DeleteExecutor(ExecutorContext *exec_ctx, const DeletePlanNode *plan,
                               std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void DeleteExecutor::Init() {
has_deleted_ = false;
child_executor_->Init();
}

auto DeleteExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Delete tuples identified by child executor
  // - Get tuples from child, delete from table_heap
  // - Update any indexes
  // - Return count of deleted rows

  if(has_deleted_){return false;}
  int count = 0;
  auto tinfo = GetExecutorContext()->GetCatalog()->GetTable(plan_->GetTableOid());
  Tuple ctup;
  RID crid;
  while(child_executor_->Next(&ctup, &crid)){
    RID old_rid = ctup.GetRID();
    for(auto *idx : GetExecutorContext()->GetCatalog()->GetTableIndexes(tinfo->name_)){
      if(idx->SupportsPointLookup()){
        int32_t key = ctup.GetValue(&tinfo->schema_, idx->GetLookupAttr()).GetAsInteger();
        idx->RemoveEntry(key, old_rid);
      }
    }
    tinfo->table_->DeleteTuple(old_rid);
    count += 1;}

  if(tuple != nullptr){*tuple= Tuple({Value(TypeId::INTEGER, count)}); }
  has_deleted_ = true;
  return has_deleted_;
}

}  // namespace onebase
