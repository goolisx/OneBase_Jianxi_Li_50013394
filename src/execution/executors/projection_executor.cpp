#include "onebase/execution/executors/projection_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

ProjectionExecutor::ProjectionExecutor(ExecutorContext *exec_ctx, const ProjectionPlanNode *plan,
                                        std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void ProjectionExecutor::Init() {
  // TODO(student): Initialize child executor
  child_executor_->Init();
}

auto ProjectionExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Get next tuple from child, evaluate each expression in
  // plan_->GetExpressions() against it, and build output tuple from the results.
  Tuple ctup;
  RID crid;
  if(!child_executor_->Next(&ctup, &crid)){return false;}

  std::vector<Value> vals;
  vals.reserve(plan_->GetExpressions().size());
  for (auto &expr : plan_->GetExpressions()){
    vals.push_back(expr->Evaluate(&ctup, &child_executor_->GetOutputSchema()));
  }
  if(tuple != nullptr){*tuple = Tuple(std::move(vals));}
  if(rid != nullptr){*rid = crid;}
  return true;
}

}  // namespace onebase
