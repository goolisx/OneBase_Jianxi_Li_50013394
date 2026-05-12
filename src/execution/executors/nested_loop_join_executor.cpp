#include "onebase/execution/executors/nested_loop_join_executor.h"
#include "onebase/common/exception.h"

namespace onebase {


NestedLoopJoinExecutor::NestedLoopJoinExecutor(ExecutorContext *exec_ctx,
                                                const NestedLoopJoinPlanNode *plan,
                                                std::unique_ptr<AbstractExecutor> left_executor,
                                                std::unique_ptr<AbstractExecutor> right_executor)
    : AbstractExecutor(exec_ctx), plan_(plan),
      left_executor_(std::move(left_executor)), right_executor_(std::move(right_executor)) {}

void NestedLoopJoinExecutor::Init() {
  // TODO(student): Initialize both child executors
  result_tuples_.clear();
  cursor_ = 0;
  left_executor_->Init();
  right_executor_->Init();

  std::vector<Tuple> rtups;
  Tuple tuple;
  Tuple ltup;
  RID rid;
  RID lrid;
  while(right_executor_->Next(&tuple, &rid)){rtups.push_back(tuple);}
  while(left_executor_->Next(&ltup, &lrid)){
    for (auto &rtup: rtups){
      if((plan_->GetPredicate() == nullptr)||
      (plan_->GetPredicate()->EvaluateJoin(&ltup, &left_executor_->GetOutputSchema(), &rtup, &right_executor_->GetOutputSchema()).GetAsBoolean()))
      {
      std::vector<Value> vals;
      vals.reserve(left_executor_->GetOutputSchema().GetColumnCount());
      uint32_t i = 0;
      while (i < left_executor_->GetOutputSchema().GetColumnCount()){
        vals.push_back(ltup.GetValue(&left_executor_->GetOutputSchema(), i));
        i += 1;
      }
      
      std::vector<Value> rvals;
      rvals.reserve(right_executor_->GetOutputSchema().GetColumnCount());
      uint32_t j = 0;
      while (j < right_executor_->GetOutputSchema().GetColumnCount()){
        rvals.push_back(rtup.GetValue(&right_executor_->GetOutputSchema(), j));
        j += 1;
      }
      vals.insert(vals.end(), rvals.begin(), rvals.end());
      result_tuples_.emplace_back(std::move(vals));
      } 
    
    }
  }

}

auto NestedLoopJoinExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Perform nested loop join
  // - For each left tuple, scan all right tuples
  // - Evaluate predicate on (left, right) pairs
  // - Output matching combined tuples
  if(cursor_>= result_tuples_.size()) return false;
  if(tuple != nullptr)*tuple= result_tuples_[cursor_];
  cursor_ += 1;
  return true;
}

}  // namespace onebase
