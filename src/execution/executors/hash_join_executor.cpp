#include "onebase/execution/executors/hash_join_executor.h"
#include "onebase/common/exception.h"

namespace onebase {

HashJoinExecutor::HashJoinExecutor(ExecutorContext *exec_ctx, const HashJoinPlanNode *plan,
                                    std::unique_ptr<AbstractExecutor> left_executor,
                                    std::unique_ptr<AbstractExecutor> right_executor)
    : AbstractExecutor(exec_ctx), plan_(plan),
      left_executor_(std::move(left_executor)), right_executor_(std::move(right_executor)) {}

void HashJoinExecutor::Init() {
  // TODO(student): Build hash table from left child, initialize right child
  hash_table_.clear();
  result_tuples_.clear();
  cursor_ = 0;
  left_executor_->Init();
  right_executor_->Init();
  Tuple tuple;
  RID rid;
  while(left_executor_->Next(&tuple, &rid)){
    auto key = plan_->GetLeftKeyExpression()->Evaluate(&tuple, &left_executor_->GetOutputSchema()).ToString();
    hash_table_[key].push_back(tuple);
  }
  while(right_executor_->Next(&tuple, &rid)){
    auto key = plan_->GetRightKeyExpression()->Evaluate(&tuple, &right_executor_->GetOutputSchema()).ToString();
    auto it = hash_table_.find(key);
    if(it== hash_table_.end()) continue;
    for(auto ltup: it->second){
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
        rvals.push_back(tuple.GetValue(&right_executor_->GetOutputSchema(), j));
        j += 1;
      }
      vals.insert(vals.end(), rvals.begin(), rvals.end());
      result_tuples_.emplace_back(std::move(vals));
    }
  }
  
}

auto HashJoinExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Probe hash table with right child tuples
  // - Phase 1 (in Init): Build hash table from left child on left_key_expr
  // - Phase 2 (in Next): For each right tuple, probe hash table using right_key_expr
  if(cursor_>= result_tuples_.size()) return false;
  if(tuple != nullptr)*tuple= result_tuples_[cursor_];
  cursor_ += 1;
  return true;
}

}  // namespace onebase
